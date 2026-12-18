"""Keep validated stage starts hot while exploring mid-stage branches."""
from pathlib import Path
import json
import os


def key(role, state, width):
    return (role, state['stage'], width, state['sha'], state['cut'],
            json.dumps(state.get('cp'), sort_keys=True))


def lane(state):
    if state.get('lane') == 'record':
        return 'record'      # a start on the record's route (hard_records.offer): kept idle
    if state['cp'] is None and state['input'] == state['stageBase']:
        return 'start'
    if state['input'].startswith('reserve-'):
        return 'reserve'
    if state['input'].startswith('late-'):
        return 'late'
    return 'mid'


class Pool:
    """One active host per role. Only a start and a late point can be idle."""
    def __init__(self, db, width, factory=None, graphs=None):
        self.db = Path(db)
        self.width = width
        self.idle = {}
        self.graphs = {} if graphs is None else graphs
        self.factory = factory
        self.hits = self.misses = self.skipped = 0

    def take(self, role, state):
        from hashlib import sha256
        path = self.db / role / state['input']
        if sha256(path.read_bytes()).hexdigest() != state['sha']:
            raise ValueError('prefix digest changed')
        slot = lane(state)
        h = self.idle.pop((role, slot), None)
        token = key(role, state, self.width)
        if h:
            if h.token == token and h.p.poll() is None and h.q.empty() and not h.server.error:
                self.hits += 1
                self.skipped += h.cut
                print('PREFIX_HIT', role, slot, h.cut, self.hits, self.skipped, flush=True)
                return h
            h.close()
        self.misses += 1
        factory = self.factory
        if factory is None:
            from wide_host import Host
            from wide_graph import Actor
            if role not in self.graphs and os.environ.get('AE_GRAPH', '1') == '1':
                self.graphs[role] = Actor(self.width)
            factory = Host
        h = factory(role, state, self.db, self.width, slot=slot, actor=self.graphs.get(role))
        h.slot = slot
        h.token = token
        return h

    def park(self, role, h, state):
        # state is the NEXT branch. The identity of the old process is immutable.
        if (h.slot == 'mid' or h.stage != state['stage'] or not h.ready
                or h.server.error or h.p.poll() is not None or state.get('pending')):
            h.close()
            return
        prior = self.idle.pop((role, h.slot), None)
        if prior:
            prior.close()
        h.records = []
        h.server.log = []
        self.idle[role, h.slot] = h

    def discard(self, role):
        for k in list(self.idle):
            if k[0] == role:
                self.idle.pop(k).close()

    def close(self):
        for role, _ in list(self.idle):
            self.discard(role)
