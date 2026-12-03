#!/usr/bin/env python3
"""stall.py [report] - name the offsets in famousbiker2_stall-<pid>.txt through the link map.

  py -3 tools/debug/stall.py famousbiker2_stall-<pid>.txt

The report holds each thread's stack as image offsets (+RVA), scanned rather
than unwound, so old return addresses appear too: read the guest functions
(sub_XXXXXXXX) nearest the top of each thread."""
import bisect, re, sys
MAP = "build/Release/famous_biker_2.map"
rx = re.compile(r'^\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\S+)\s+([0-9a-fA-F]{8,16})\s+(?:f\s+)?(?:i\s+)?(\S+)\s*$')
pref, syms = None, []
for ln in open(MAP, errors="replace"):
    if pref is None:
        if "Preferred load address is" in ln:
            pref = int(ln.split()[-1], 16)
        continue
    m = rx.match(ln)
    if m and int(m.group(2), 16) >= pref:
        syms.append((int(m.group(2), 16) - pref, m.group(1)))
syms.sort()
rvas = [r for r, _ in syms]
def name(rva):
    i = bisect.bisect_right(rvas, rva) - 1
    return syms[i][1] if i >= 0 else "?"
for ln in open(sys.argv[1] if len(sys.argv) > 1 else "famousbiker2_stall-<pid>.txt", errors="replace"):
    print(re.sub(r'\+([0-9A-F]+)', lambda m: name(int(m.group(1), 16)), ln.rstrip()))
