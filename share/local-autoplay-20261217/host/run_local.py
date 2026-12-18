"""Run the handoff's record trainer (v3/hard_records.py) on the CPU, for short local checks.

usage (cwd = a training root): AE_SLOTS=16 N=8 <venv>/bin/python -B -E -s ../host/run_local.py
Stop it by creating hard-records/pause (the trainer finishes its running batches first).

Only CUDA is replaced: CUDA Graph inference by the CPU actor of smoke_sample.py, .cuda() by
the identity. Everything else, the sampler hosts included, is the trainer's own code path.
Use a scratch copy of the training root: the run updates its checkpoints, experience
databases and progress.
"""
import sys
from pathlib import Path

import torch

sys.path[:0] = [str(Path.cwd()), str(Path.cwd() / 'v3'), str(Path(__file__).resolve().parent)]
torch.cuda.is_available = lambda: True
torch.cuda.current_stream = lambda: type('S', (), {'synchronize': lambda self: None})()
torch.Tensor.cuda = lambda self, *a, **k: self
torch.nn.Module.cuda = lambda self, *a, **k: self

import duel_net  # noqa: E402
from smoke_sample import CPUPair  # noqa: E402

duel_net.Pair = CPUPair
import hard_records  # noqa: E402

hard_records.main()
