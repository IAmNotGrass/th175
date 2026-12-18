"""Neural-only V3. Grow the two GRUs independently, preserving all six Q values."""
import torch
import numpy as np
from torch import nn
from wide_net import Network, sha, save, BASE, EXTRA, ACTIONS, SCHEMA
from wide_graph import Actor

SIZE = 288
VERSION = 'duel-156-288x2-v3'


class Dueling(Network):
    def __init__(self):
        nn.Module.__init__(self)
        self.project = nn.Linear(BASE+EXTRA, SIZE)
        self.gru = nn.GRU(SIZE, SIZE, batch_first=True)
        self.second = nn.GRU(SIZE, SIZE, batch_first=True)
        self.head = nn.Linear(SIZE, ACTIONS)
        self.value = nn.Linear(SIZE, 1)

    def forward(self, x, h=None):
        y, g = self.gru(self.project(x).relu(), None if h is None else h[:1])
        z, k = self.second(y, None if h is None else h[1:])
        a = self.head(y+z)
        return self.value(y+z)+(a-a.mean(-1, keepdim=True)), torch.cat((g,k))


@torch.no_grad()
def expand(src):
    net = Dueling()
    w = len(src['project.bias'])
    for name, dst in net.named_parameters():
        if name.startswith('project.'):
            dst[:w].copy_(src[name])
        elif name.startswith(('gru.', 'second.')):
            for gate in range(3):
                row = dst[gate*SIZE:gate*SIZE+w]
                orig = src[name][gate*w:gate*w+w]
                if row.ndim == 2:
                    row.zero_()
                    row[:, :w].copy_(orig)
                else:
                    row.copy_(orig)
        else:
            orig = src[name.replace('value.', 'head.')]
            if name.startswith('value.'):
                orig = orig.mean(0, keepdim=True)
            dst.zero_()
            dst[..., :orig.shape[-1]].copy_(orig)
    return net


def migrate(folder, role, identity):
    source = folder/'v2.pt'
    old = torch.load(source, map_location='cpu', weights_only=True)
    assert (old['schema'],old['role'],old['identity']) == (SCHEMA,role,identity)
    torch.manual_seed(old['updates'])
    teacher = Network()
    teacher.load_state_dict(old['online'])
    assert sha(teacher)==old['sha256']
    net = expand(old['online'])
    target = expand(old['target'])
    with torch.no_grad():
        x = torch.randn(8,80,BASE+EXTRA)
        diff = (teacher(x)[0]-net(x)[0]).abs().max().item()
        assert diff < 1e-4, diff
    opt = torch.optim.AdamW(net.parameters(),lr=2e-5,weight_decay=1e-4)
    save(folder/'train.pt',dict(role=role, identity=identity, schema=VERSION,
         optimizer=opt.state_dict(), online=net.state_dict(), target=target.state_dict(),
         sha256=sha(net), oldHash=old['sha256'], updates=old['updates'], initial=old['updates']))
    return diff, sum(p.numel() for p in net.parameters())


def restore(path, role, identity):
    info = torch.load(path,map_location='cpu',weights_only=True)
    assert (info['schema'],info['role'],info['identity']) == (VERSION,role,identity)
    net = Dueling()
    net.load_state_dict(info['online'])
    assert sha(net)==info['sha256']
    return net.cuda(),info


class Pair:
    """Route each slot to its own frozen or learning recurrent state."""
    def __init__(self,width):
        self.old = Actor(width)
        self.new = Actor(width, Dueling)
        self.width = width

    def configure(self, reference, primary):
        self.mask = np.array([i in (2,4) or (not primary and i not in (3,5))
                              for i in range(self.width)])
        self.old.begin(reference)

    def begin(self, net):
        self.new.begin(net)

    def infer(self, x, keep, loc):
        mask = self.mask[loc]
        vals = np.empty((len(loc), ACTIONS), np.float32)
        for group,actor in ((mask,self.old),(~mask,self.new)):
            if group.any():
                vals[group] = actor.infer(x,keep,loc[group])
        return vals


def controller(folder, role, identity):
    from wide_net import restore as previous
    import json
    teacher, old = previous(folder/'v2.pt',role,identity)
    model, info = restore(folder/'train.pt',role,identity)
    assert old['sha256']==info['oldHash']
    primary = json.loads((folder/'league.json').read_text())['wide']
    return dict(model=model, teacher=teacher, oldHash=info['oldHash'], primary=primary,
                updates=info['updates'], sha256=info['sha256'])
