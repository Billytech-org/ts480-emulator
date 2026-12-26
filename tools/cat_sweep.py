#!/usr/bin/env python3
"""Send every two-letter CAT read command 'XX;' and list the answers (not '?;').   usage: tools/cat_sweep.py IMAGE [-hx]"""
import os, string, subprocess, sys
eng = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'engine', 'ts480emu')
cmds = [a + b for a in string.ascii_uppercase for b in string.ascii_uppercase]
sc = 'run 1.2\ntrace sci 2\n' + ''.join(f'echo @{c}\ntx 1 {c};\nrun 0.06\n' for c in cmds)
o = subprocess.run(['nice', '-n', '5', eng] + sys.argv[1:], input=sc, capture_output=True, text=True, timeout=600).stdout
cur = None; ans = {}
for l in o.splitlines():
    if l.startswith('@'): cur = l[1:]
    elif 'SCI1>' in l and cur: ans[cur] = ans.get(cur, '') + l.split('|')[1]
ok = {c: a for c, a in ans.items() if a not in ('?;', '')}
for c in cmds:
    if c in ok: print(c, ok[c])
print(len(ok), 'commands answer;', sum(1 for a in ans.values() if a == '?;'), "answer '?;';", len(cmds) - len(ans), 'silent', file=sys.stderr)
