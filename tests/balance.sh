# five campaigns at once: how many tries each mission took.   bash tests/balance.sh
ZIG="${SDK:-../../..}/.sdk-tools/zigenv/Scripts/python.exe -m ziglang"; $ZIG c++ -std=c++17 -O2 -Wall -Wextra tests/play.cpp -o build/balance.exe || exit 1
for s in 1 2 3 4 5; do timeout 100 build/balance.exe $s > build/play$s.txt & done; wait
python - <<'P'
import re
R=[open('build/play%d.txt'%s).read().splitlines() for s in range(1,6)]
for m in range(20):
    L=[next((x for x in r if re.match(r'\d:\s*%d '%(m+1),x)),'') for r in R]; g=lambda k:[re.search(k+r'\s+(\d+)',x).group(1) if x else '-' for x in L]
    print('%-26s tries %-14s rounds %-14s health %-20s up %s'%(L[0][2:24],' '.join(g('tries')),' '.join(g('rounds')),' '.join(g('health')),' '.join(g('upgrades'))))
for r in R: print(r[-1] if r else 'nothing'); [print(x) for x in r if 'FAIL' in x][:3]
P
