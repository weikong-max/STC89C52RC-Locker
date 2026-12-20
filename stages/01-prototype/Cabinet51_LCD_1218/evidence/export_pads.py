"""Re-export the two specific projects without modifying either database.
Requires Python 3.9+ and cryptography. Usage: python export_pads.py [input_folder]
File-format reference:
https://github.com/dao-genesis/Dao-PCB-Design-Agent/blob/main/lceda_bridge/cdp_studio/eprj2_codec.py
"""
import base64, collections, csv, gzip, hashlib, json, math, sqlite3, sys
from pathlib import Path
from cryptography.hazmat.primitives.ciphers.aead import AESGCM

dl = Path(sys.argv[1]).resolve() if len(sys.argv)>1 else Path.home()/'Downloads'
out = Path(__file__).resolve().parent
names = ['电子密码锁_2026-12-01_22-51-37 (3).eprj2','矩阵键盘_2026-12-08_19-55-14.eprj2',
         '单片机电子密码锁项目功能说明 (1).doc','单片机电子密码锁项目功能说明2 (1).doc']
manifest = []
for name in names:
    manifest.append(hashlib.sha256((dl/name).read_bytes()).hexdigest()+'  '+name)
(out/'inputs.sha256').write_text('\n'.join(manifest)+'\n',encoding='utf-8')

def read_main(path):
    db=sqlite3.connect(path.as_uri()+'?mode=ro&immutable=1',uri=True)
    q=db.execute
    head,branch=q("select history_uuid,uuid from branches where name='main'").fetchone()
    assert len(branch)==32 and int(branch,16)
    cur=head
    chain=[]
    while cur:
        parent,k=q('select parent,key from project_history_'+branch+' where uuid=?',(cur,)).fetchone()
        chain.append((cur,k))
        cur=parent
    docs=collections.defaultdict(lambda:collections.defaultdict(dict))
    chunks=0
    for uid,k in reversed(chain):
        for data, in q('select dataStr from history_data where history_uuid=? order by id',(uid,)):
            chunks+=1
            plain=AESGCM(bytes.fromhex(k)).decrypt(bytes.fromhex(uid),base64.b64decode(data),None)
            for line in gzip.decompress(plain).decode().splitlines():
                if not line.strip(): continue
                hd,sep,raw=line.partition('||')
                assert sep
                raw=raw.removesuffix('|')
                h=json.loads(hd)
                v=json.loads(raw) if raw else None
                t=h['type']
                if t=='DOCHEAD':
                    doc=docs[(v['docType'],v['uuid'])]
                elif t!='EDIT_HEAD':
                    ident=h.get('id','')
                    if v is None: doc[t].pop(ident,None)
                    else: doc[t][ident]=v
    db.close()
    print(path.name,'main',head,len(chain),'revisions',chunks,'chunks')
    return docs

for i,name in enumerate(names[:2]):
    docs=read_main(dl/name)
    pcb=next(d for (t,u),d in docs.items() if t=='PCB')
    sch=next(d for (t,u),d in docs.items() if t=='SCH_PAGE')
    parts={}
    for a,b in pcb['COMPONENT'].items():
        attrs={v['key']:v['value'] for v in pcb['ATTR'].values() if v.get('parentId')==a}
        name=attrs.get('Designator',a)
        pads={json.loads(k)[2]:v['padNet'] for k,v in pcb['PAD_NET'].items() if json.loads(k)[1]==a}
        part=json.loads(b['attrs']['DeviceName'])['name']
        parts[name]=(a,part,b,attrs,pads)
    label=['main','keypad'][i]
    rows=[]
    for nam,(a,part,b,attrs,pads) in sorted(parts.items()):
        fp=docs['FOOTPRINT',attrs['Footprint']]
        for k,v in pcb['PAD_NET'].items():
            _,ref,num,ident=json.loads(k)
            if ref!=a:continue
            pad=fp['PAD'][ident]
            assert pad['num']==num
            ang=math.radians(b['angle'])
            x,y=pad['centerX'],pad['centerY']
            px,py=b['x']+x*math.cos(ang)-y*math.sin(ang), b['y']+x*math.sin(ang)+y*math.cos(ang)
            net=v['padNet']
            lines=[l for l in pcb['LINE'].values() if l.get('netName')==net]
            distance=min([math.hypot(l[f'{p}X']-px,l[f'{p}Y']-py) for l in lines for p in ['start','end']]+[100000])
            if distance>0.1 and net not in ('GND','VCC',''):print('Check nearest endpoint',nam,num,net,round(distance,2))
            rows.append([nam,part,int(num),net,round(px,4),round(py,4),round(distance,4) if lines and net else '',a,ident])
    with (out/(label+'_pads.csv')).open('w',newline='',encoding='utf-8-sig') as fp:
        w=csv.writer(fp)
        w.writerow(['Designator','Part','Pin','PCB_PAD_NET','X_mil','Y_mil','Nearest_same_net_LINE_endpoint_mil','Component_ID','Pad_ID'])
        w.writerows(sorted(rows,key=lambda row:(row[0],row[2])))
    print(label,len(rows))
    details=[]
    for a,b in sch['COMPONENT'].items():
        attrs={v['key']:v['value'] for v in sch['ATTR'].values() if v.get('parentId')==a}
        if not attrs.get('Designator') or not attrs.get('Device'):continue
        dev=docs['DEVICE',attrs['Device']]['META']['META']['attributes']
        symbol=docs['SYMBOL',attrs['Symbol']]
        mapping=[]
        for pin in symbol['PIN']:
            pv={d['key']:d.get('value') for d in symbol['ATTR'].values() if d.get('parentId')==pin}
            mapping.append(str(pv.get('Pin Number'))+'='+str(pv.get('Pin Name')))
        details.append([attrs['Designator'],dev.get('Manufacturer Part'),dev.get('Value'),' '.join(mapping),attrs['Symbol']])
    with (out/(label+'_symbols.csv')).open('w',newline='',encoding='utf-8-sig') as fp:
        w=csv.writer(fp)
        w.writerow(['Designator','Part','Value','Pin_Number=Pin_Name','Symbol_ID'])
        w.writerows(sorted(details))
