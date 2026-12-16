"""Fixed-shape, per-character CUDA inference. No shared recurrent state."""
import torch
from wide_net import Network, BASE, EXTRA, WIDTH


class Actor:
    @torch.no_grad()
    def __init__(self, width, factory=Network):
        self.stream = torch.cuda.Stream()
        self.net = factory().cuda().eval().requires_grad_(False)
        self.hidden = torch.zeros((2, width, self.net.gru.hidden_size), device='cuda')
        self.packet = torch.zeros((width, BASE + EXTRA + 2), device='cuda')
        self.host = torch.empty_like(self.packet, device='cpu', pin_memory=True)
        self.buf = self.host.numpy()
        self.out = torch.empty((width, 6), device='cpu', pin_memory=True)
        self.stream.wait_stream(torch.cuda.current_stream())
        with torch.cuda.stream(self.stream):
            for _ in range(4):
                self.step()
        self.stream.synchronize()
        self.graph = torch.cuda.CUDAGraph()
        # Capture only at scheduler startup, before sampling threads start.
        with torch.cuda.graph(self.graph, stream=self.stream):
            self.step()
        self.stream.synchronize()

    def step(self):
        packet = self.packet
        x = packet[:, :-2].contiguous().unsqueeze(1)
        keep = packet[:, -2].view(1, -1, 1)
        live = packet[:, -1].bool().view(1, -1, 1)
        scores, nxt = self.net(x, self.hidden * keep)
        self.hidden.copy_(torch.where(live, nxt, self.hidden))
        self.scores = scores[:, 0]

    @torch.no_grad()
    def begin(self, net):
        # The source was loaded in the controller thread.
        with torch.cuda.stream(self.stream):
            self.net.load_state_dict(net.state_dict())
            self.hidden.zero_()
        self.stream.synchronize()

    def infer(self, x, keep, loc):
        self.buf[:, :-2] = x
        self.buf[:, -2] = keep
        self.buf[:, -1] = 0
        self.buf[loc, -1] = 1
        with torch.cuda.stream(self.stream):
            self.packet.copy_(self.host, non_blocking=True)
            self.graph.replay()
            self.out.copy_(self.scores, non_blocking=True)
        self.stream.synchronize()
        return self.out.numpy()[loc]
