#!/bin/bash
# On the rental: start the record trainer in the background (the handoff README's steps,
# minus verify_snapshot --hosts: these hosts are rebuilt, their hashes differ on purpose).
set -euo pipefail
cd /root/autodl-tmp/th175/train
export PATH="/root/miniconda3/bin:$PATH"
export PYTHONPATH="$PWD/v3:$PWD"
# 25-core rental: branches wait ~40% of their time for inference, so slots exceed cores;
# 12 branches per batch keep the cores busy while other roles replay a prefix (one core each).
# Measured 2026-12-17: 20/8 -> 15 cores, 44/8 -> 19, 44/12 -> 23 of 25.
export AE_SLOTS=${AE_SLOTS:-44} N=${N:-12} AE_GRAPH=1 AE_DUEL=1
test -x fast/wide && test -x fast/sampler && test -f mounts
test ! -e duel-story/pause
python -B -c 'import torch; assert torch.cuda.is_available()'
if [ -e hard-records/pause ]; then mv hard-records/pause "hard-records/paused-$(date +%s)"; fi
nohup python -Bu v3/hard_records.py >>hard-records.log 2>&1 </dev/null &
echo "started pid $!"
