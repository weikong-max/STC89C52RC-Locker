"""Check mainboard pads, trace endpoints, symbol names and physical X order."""
from pathlib import Path
import csv
root = Path(__file__).resolve().parents[1]
def rows(name):
    with (root / 'evidence' / ('main_' + name + '.csv')).open(encoding='utf-8-sig', newline='') as f:
        return list(csv.reader(f))[1:]
def check(cond, msg):
    if not cond:
        raise ValueError(msg)
def indexed(name, idx):
    return {(r[0].split('-')[0], int(r[idx])):r for r in rows(name)}
pads = indexed('pcb', 1)
sym = indexed('symbols', 3)
traces = {r[0]:r[2] for r in rows('traces')}
leds = sorted(range(4),key=lambda i:float(pads['LED'+str(i),1][5]))
check(leds == [3,2,1,0], 'left-to-right position')
report = []
for i in leds:
    led, r = 'LED'+str(i), 'R'+str(i+2)
    net = 'P1'+str(i+4)
    v = pads[led,1][2]
    check(pads[r,1][2]=='VCC' and pads[r,2][2]==v and traces[v]=='1',r)
    check(sym[r,1][2]=='220Ω', r)
    check(sym[led,1][4]=='K' and sym[led,2][4]=='A',led)
    check(pads[led,2][2]==pads['SK1',i+5][2]==pads['H1',16-i][2]==net and traces[net]=='1',net)
    report.append(f'PASS VCC -> {r} (220 ohm) -> {led}.1 / {led}.2 -> {net}, SK1.{i+5}, H1.{16-i}')
check(pads['H5',1][2]=='VCC' and pads['H5',2][2]==pads['U2',19][2] and pads['H5',3][2]=='GND','H5')
check(sym['X1',1][2]=='11.0592MHz','X1')
report.append('PASS H5.1=VCC, H5.2=U2 /OE, H5.3=GND; X1=11.0592MHz')
report.append('WARNING LED symbol pin 1=K, pin 2=A conflicts with required anode to resistor. Verify actual LEDs and fitted resistors before use.')
result='\n'.join(report)+'\n'
print(result,end='')
(root/'logs'/'pcb_check.txt').write_text(result,encoding='utf-8')

