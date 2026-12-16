"""Load a seven-character Hard snapshot on CPU with PyTorch."""
from pathlib import Path

import torch
from torch import nn


class Policy(nn.Module):
    def __init__(self, variant):
        super().__init__()
        width = {"v2": 128, "v3": 288}[variant]
        self.project = nn.Linear(156, width)
        self.gru = nn.GRU(width, width, batch_first=True)
        self.second = nn.GRU(width, width, batch_first=True)
        self.head = nn.Linear(width, 6)
        self.value = nn.Linear(width, 1) if variant == "v3" else None

    def forward(self, features, hidden=None):
        first, h1 = self.gru(self.project(features).relu(), None if hidden is None else hidden[:1])
        second, h2 = self.second(first, None if hidden is None else hidden[1:])
        x = first + second
        q = self.head(x)
        if self.value is not None:
            q = self.value(x) + (q - q.mean(-1, keepdim=True))
        return q, torch.cat((h1, h2), dim=0)


def load(role, variant="v3"):
    model = Policy(variant)
    path = Path(__file__).parent / "models" / role / (variant + ".pt")
    model.load_state_dict(torch.load(path, map_location="cpu", weights_only=True))
    return model.eval()
