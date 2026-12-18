"""Keep occasional low-HP boss practice separate from healthy campaign starts."""
FOCUS = {'toutetu': (3, 2), 'reimu': (4, 3), 'yorigami_js': (2, 4)}


def focus(role, stage):
    return role in FOCUS and FOCUS[role][0] == stage


def rank(cp):
    if not cp:
        return (-1, 0)
    return cp['phase'], .005 * cp['hp'] - cp['ehp'] / cp['emax']


def checkpoint(row):
    fields = dict(stage=3, phase=4, ehp=5, emax=6, hp=7, water=9,
                  energy=12, continues=15, frame=23)
    return {k: int(float(row[i])) for k, i in fields.items()}


def pick(live, cut, role, stage):
    eligible = [a for a in live if a[13] == '1' and int(a[-1]) % 60 == 0
                and int(a[-1]) > cut + 240 and not int(float(a[15]))]
    def strongest(rows):
        return max(map(checkpoint, rows), key=rank, default=None)
    healthy = strongest(a for a in eligible if float(a[7]) >= 35)
    late = None
    if focus(role, stage):
        # Prefer time for multiple decisions, retaining the first playable
        # frame of a short phase when the recorded route dies almost at once.
        pool = [a for a in eligible if int(a[4]) >= FOCUS[role][1]]
        if pool:
            phase = max(int(a[4]) for a in pool)
            same = [a for a in pool if int(a[4]) == phase]
            late = strongest([a for a in same if int(a[-1]) <= int(live[-1][-1]) - 120] or same[:1])
    return healthy, late


def rotate(folder, state, samples, compose, digest):
    parent = folder / state['input']
    saved = state.get('late')
    candidate = max((r for _, r in samples), key=lambda r: rank(r['late']))
    cp = candidate['late']
    if cp and rank(cp) > rank(saved and saved['cp']):
        used = {parent.name, saved and saved['input']}
        dest = next(folder / f'late-{i}.rpy' for i in range(3) if f'late-{i}.rpy' not in used)
        tmp = dest.with_suffix('.tmp')
        compose(parent, state['cut'], candidate['pad'], cp['frame'] - 1, tmp)
        tmp.replace(dest)
        saved = state['late'] = dict(input=dest.name, cp=cp, sha=digest(dest), cut=cp['frame'])
    if state.get('lateLeft', 0):
        state['lateLeft'] -= 1
        return 'hold' if state['lateLeft'] else 'reset'
    if saved and state['trials'] % 30 == 0:
        state.update(saved, lateLeft=20)
        return 'switch'
    return 'normal'


def adapt(src, role, stage, home):
    if role=='flandre' and stage==6:
        from blood_policy import blood_policy
        return blood_policy(src,role,stage,home)
    # Paired pilots favored earlier reconsideration only on these two bars.
    # Keep charge startup and the original emergency interrupt intact.
    if role not in ('reimu', 'toutetu') or not focus(role, stage):
        return src
    helper = (home / 'late_danger.nut').read_text()
    choice = 'attacking' if role == 'toutetu' else '!long_charge'
    anchor = 'local function decision('
    trigger = 'local interrupted=pending'
    if src.count(anchor) != 1 or src.count(trigger) != 1:
        raise ValueError('unexpected campaign decision template')
    return src.replace(anchor, helper + '\n' + anchor).replace(
        trigger, f'local interrupted=pending && active && n-since>=8 && {choice} && late_danger(p,e) || pending')
