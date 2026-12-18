"""Record-phase bookkeeping per role, from the paused progress files.

usage (from work/autoplay-models): python3 -I -B diagnose/attempts.py
"""
import json
from pathlib import Path

H = Path(__file__).resolve().parents[1] / 'share/hard-handoff-20261216'
first = json.loads((H / 'duel-story/progress.json').read_text())
rec = json.loads((H / 'hard-records/progress.json').read_text())
rows = {}
for role, s in rec.items():
    f = first[role]
    turns = s['turn'] - f['turn']
    base = json.loads((H / f'hard-records/{role}/first.json').read_text())
    league = json.loads((H / f'hard-records/candidates/{role}/league.json').read_text())
    rows[role] = dict(first_clear_turns=f['turn'], first_clear_episodes=f['samples'],
                      record_turns=turns, attempts=s['attempt'], turns_per_attempt=round(turns / s['attempt'], 1),
                      improvements=s['improvements'], any_attempt_finished=bool(s.get('lastResult')),
                      now=f"stage {s['stage']}/{s['target']} batch {s['trials']} lane {s.get('lane')}",
                      first=[base['winFrame'], base['damage']], record=[s['record']['winFrame'], s['record']['damage']],
                      chapter_damage=[c['damage'] for c in base['chapters']], primary=s['primary'],
                      v3_primary=league['wide'])
    r = rows[role]
    print(f"{role:12s} 首通 {r['first_clear_turns']:>6} 批 | 刷纪录 {r['record_turns']:>5} 批 / {r['attempts']:>2} 次"
          f" = {r['turns_per_attempt']:>5} 批/次 | 刷新 {r['improvements']} | 有完成过的尝试 {r['any_attempt_finished']}"
          f" | 现在 {r['now']} | 纪录 {r['first']} -> {r['record']} | 各关受伤 {r['chapter_damage']} | 主采样 {r['primary']}")
(H.parents[1] / 'diagnose/attempts.json').write_text(json.dumps(rows, indent=1, ensure_ascii=False))
