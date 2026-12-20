"""Offline consistency checks for the exported pads and trace endpoints."""
import csv
from pathlib import Path
base = Path(__file__).resolve().parents[1]
def rows(name):
    with (base / 'evidence' / name).open(encoding='utf-8-sig', newline='') as src:
        return list(csv.reader(src))[1:]
def check(rule, name):
    if not rule:
        raise ValueError(name)
def ref(name):
    return name.split('-')[0]
pads = rows('main_pcb.csv')
net = {(ref(r[0]), int(r[1])): r[2] for r in pads}
group_count = {r[0]:r[2] for r in rows('main_traces.csv')}
def chain(name, *pins):
    check(all(net[p] == name for p in pins), (name,pins))
    if name not in ('VCC','GND'):
        check(group_count[name]=='1', (name, 'trace endpoint groups'))
for i, (s,p) in enumerate(zip(('A','B','C','D','E','F','G','DP'),(11,7,4,2,1,10,5,3))):
    chain('P0'+str(i), ('SK1',39-i), ('U2',i+2), ('RN1',i+2), ('U1',7+i))
    chain(s, ('U2',18-i), ('LED11',p), ('LED00',p))
    check(list(net.values()).count(s)==3, (s, 'unexpected additional pad'))
for i, pin in enumerate((7,9,10,11,12,13,14,15)):
    chain('G'+str(1+i%4)+str(int(i<4)), ('U3',pin),
          ('LED11' if i<4 else 'LED00',(12,9,8,6)[i%4]))
for i in range(1,4):
    chain('P1'+str(i), ('U3',i), ('SK1',i+1))
chain('P10', ('SK1',1), ('U1',6))
chain('VCC', ('H5',1), ('U2',1), ('U2',20), ('RN1',1), ('U3',6), ('U3',16), ('SK1',40))
chain('GND', ('H5',3), ('U2',10), ('U3',4), ('U3',5), ('U3',8), ('SK1',20))
chain(net['H5',2], ('H5',2), ('U2',19))
check(net['H5',2] not in ('VCC','GND',''), 'OE')
check(any(r[0]=='X1' and r[2]=='11.0592MHz' for r in rows('main_symbols.csv')), 'clock')
for display in ('LED11','LED00'):
    check(any(r[0]==display and r[1]=='FJ3461AH' for r in rows('main_symbols.csv')), display)
check(max(float(r[5]) for r in pads if r[0]=='LED11') < min(float(r[5]) for r in pads if r[0]=='LED00'), 'left/right')
result = """PASS PCB export: LED11 left, LED00 right, both FJ3461AH, X1 11.0592 MHz
PASS U2 P0.0..7 to a..dp, U3 P1.1..3 to Y7..Y0 in display order
PASS H5 1=VCC 2=U2.19 3=GND; RN1 on input side; LCD E on P1.0
WARNING Each segment net joins the U2 pin and both displays directly. No series resistors in PCB export.
Offline pad and trace checks only. Verify actual chips and current limiting before enabling U2.
"""
print(result,end='')
(base / 'logs' / 'pcb_check.txt').write_text(result, encoding='utf-8')

