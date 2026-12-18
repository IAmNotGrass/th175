#!/bin/bash
# On the rental: unpack upload/ into /root/autodl-tmp/th175/{work,fast,train}.
set -euo pipefail
T=/root/autodl-tmp/th175
cd "$T"
test ! -e train/hard-records/progress.json || { echo "train/ already set up"; exit 1; }
mkdir -p work fast train
tar -xf upload/game.tar -C work
cp -a upload/fast/. fast/
tar -xf upload/train.tar -C train
cp upload/mounts train/mounts
mkdir -p train/fast
ln -sfn ../../fast/sampler train/fast/sampler
ln -sfn ../../fast/wide train/fast/wide
echo setup-ok
