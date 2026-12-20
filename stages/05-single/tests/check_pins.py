"""Validate the two boards separately. An external cable isn't part of either CAD file."""
from pathlib import Path
import csv, hashlib, sys
root=Path(__file__).resolve().parents[1]
def check(test,label):
    if not test: raise ValueError(label)
def rows(file):
    with (root/'evidence'/file).open(encoding='utf-8-sig',newline='') as f:
        return list(csv.reader(f))[1:]
def index(name):
    return {(r[0].split('-')[0],int(r[1])):r for r in rows(name)}
def verify(board):
    p=index(board+'_pcb.csv')
    sch=index(board+'_crosscheck.csv')
    tr={r[0]:r[2] for r in rows(board+'_traces.csv')}
    def join(net,*pins):
        check(all(p[k][2]==sch[k][2]==net for k in pins),(board,net,pins))
        check(len({sch[k][3] for k in pins})==1, ('schematic',board,pins))
        if net!='GND':check(tr[net]=='1',(board,'trace',net))
    return p,join
def sha(f):
    return hashlib.sha256(f.read_bytes()).hexdigest()
report=[]
if len(sys.argv)>1:
    for line in (root/'evidence/inputs.sha256').read_text(encoding='utf8').splitlines():
        h,name=line.split('  ',1)
        check(sha(Path(sys.argv[1])/name)==h,name)
        report.append('PASS source SHA256 '+name)
for line in (root/'evidence/exports.sha256').read_text().splitlines():
    h,name=line.split('  ',1)
    check(sha(root/name)==h.lower(),name)
report.append('PASS export digests')
m,main=verify('main')
k,keys=verify('keys')
names={int(r[3]):r[4] for r in rows('main_symbols.csv') if r[1].startswith('LCD 1602')}
check([names[i] for i in range(1,17)]=='VSS VDD VO RS R/W E DB0 DB1 DB2 DB3 DB4 DB5 DB6 DB7 BLA BLK'.split(),'LCD pin names')
main('VCC',('U1',2),('U1',15),('SK1',40),('RN1',1),('H5',1),('H2',1))
main('GND',('U1',1),('U1',16),('SK1',20),('H5',3))
main('$1N135',('H5',2),('U2',19))
main('$1N110',('U1',3),('R8',2))
for lcd,sk,net in [(4,10,'P30'),(5,11,'P31'),(6,1,'P10')]:
    main(net,('U1',lcd),('SK1',sk))
for i in range(8):
    main('P0'+str(i),('U1',7+i),('SK1',39-i),('U2',2+i),('RN1',2+i))
    main('P2'+str(i) if i<4 else '$1N'+str(40-i),('H2',20-i),('SK1',21+i))
report.append('PASS main U1 LCD1602 control, data, power, R8, RN1, H5 and SK1.21..28 -> H2.20..13')
main('P14', ('LED0',2), ('SK1',5), ('H1',16))
main('$1N159',('LED0',1), ('R2',2))
main('VCC',('R2',1),('SK1',40))
report.append('PASS LED0.2 = P1.4 = SK1.5 and LED0.1 -> R2 -> VCC. Verify orientation and current limiting in hardware.')
keys('VCC',('H1',1),*((f'R{i}',2) for i in range(1,5)))
check(k['H1',10][2]=='','keypad H1.10 NC')
for i in range(4):
    keys('ROW'+str(i+1),('H1',9-i),*((f'SW{4*i+j+1}',1) for j in range(4)))
    keys('COL'+str(i+1),('H1',5-i),(f'R{i+1}',1),*((f'SW{4*j+i+1}',4) for j in range(4)))
    for j in range(3):
        check(float(k[f'SW{4*i+j+1}',1][5])<float(k[f'SW{4*i+j+2}',1][5]),'X')
        check(float(k[f'SW{4*j+i+1}',1][6])>float(k[f'SW{4*j+i+5}',1][6]),'Y')
report.append('PASS keypad H1.9..6=ROW1..4 H1.5..2=COL1..4 H1.1=VCC H1.10=NC, all 16 switches')
report.append('These exports cannot establish physical cross-board continuity.')
s='\n'.join(report)+'\n'
print(s,end='')
(root/'logs/pins.txt').write_text(s,encoding='utf8')
