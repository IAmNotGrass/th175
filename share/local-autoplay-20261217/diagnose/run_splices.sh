#!/bin/bash
# Original th175 plays the spliced replays (diagnose/splice.py), traced like the record checks,
# then the story events are read from each trace.
cd /home/grass1337/Projects/th175-re
D=work/autoplay-models/diagnose
for role in marisa reimu; do
  name=splice-$role
  while pgrep -x game.exe >/dev/null; do sleep 30; done
  start=$(date +%s)
  python3 -I tools/run_recorder.py $name --trace --play $D/$name.rpy --no-record --liquid-frame-sync \
    --liquid-diagnostic-from 1 --vspace-log --speed 8 --timeout 28800 > $D/$name.log 2>&1
  code=$?
  save=work/oracle/game/replays/playback/save.dat
  if [ -f $save ] && [ $(stat -c %Y $save) -ge $start ]; then cp $save $D/$name-save.dat; else echo "$name: no new save.dat"; fi
  echo "$name exit $code $(date +%T) $(grep -E 'finish: playback' work/oracle/runs/$name/recorder.log | tr '\n' ' ')"
  nice -n 10 python3 -I -B work/autoplay-models/verify-original/trace_events.py work/oracle/runs/$name/trace.bin $D/$name-events.json &
done
wait
echo splices-done
