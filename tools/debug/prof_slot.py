"""prof_slot.py - one thread of a RECOMP_PROF=1 run in detail.

  py -3 tools/debug/prof_slot.py prof-<pid>.txt <slot> [map]

Top functions in the exe and the modules outside it, for the one thread
(prof_report.py's "slot" numbers).
"""
import re, sys, bisect, collections
pf, slot = sys.argv[1], int(sys.argv[2])
mp = sys.argv[3] if len(sys.argv) > 3 else 'build/Release/famous_biker_2.map'
pref = None; syms = []
rx = re.compile(r'^\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\S+)\s+([0-9a-fA-F]{8,16})\s+(?:f\s+)?(?:i\s+)?(\S+)\s*$')
for ln in open(mp, errors='replace'):
    if pref is None:
        if 'Preferred load address is' in ln: pref = int(ln.split()[-1], 16)
        continue
    m = rx.match(ln)
    if m:
        va = int(m.group(2), 16)
        if va >= pref: syms.append((va - pref, m.group(1)))
syms.sort(); keys = [s[0] for s in syms]
fn = collections.Counter(); mods = collections.Counter(); nts = collections.Counter(); ticks = 0
for ln in open(pf):
    p = ln.split()
    if not p: continue
    if p[0] == '#':
        ticks = int(re.search(r'ticks=(\d+)', ln).group(1)); continue
    if p[0] == 'T': continue
    if p[0] == 'N':
        if int(p[2]) == slot: nts[p[3]] += int(p[1])
        continue
    if p[0] == 'M':
        if int(p[2]) == slot: mods[' '.join(p[3:])] += int(p[1])
        continue
    if int(p[2]) != slot: continue
    i = bisect.bisect_right(keys, int(p[0], 16)) - 1
    fn[syms[i][1] if i >= 0 else '?'] += int(p[1])
T = max(ticks, 1)
print(f'slot {slot}: {sum(fn.values())} in exe, {sum(mods.values())} outside, of {ticks} ticks')
for m, c in mods.most_common(6): print(f'  {100*c/T:5.1f}% {m}')
for m, c in nts.most_common(8): print(f'      {100*c/T:5.1f}% ntdll!{m}')
for n, c in fn.most_common(25): print(f'  {100*c/T:5.1f}% {n}')
