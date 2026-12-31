"""Build sports.bin from a checkout of github.com/marcohildebrandmh-ops/booca-all-sports: python -I build_sports.py checkout out.bin
Reads its data files only, runs none of its code. Needs numpy.
Motions: Booca All Sports, booca.org, CC BY 4.0, turned into 30 fps bone directions. Recordings in them: mocap.cs.cmu.edu, NSF EIA-0196217."""
import sys,json,struct,re,os
import numpy as np
root,out=sys.argv[1:3];read=lambda f:json.load(open(root+'/app/a/'+f,encoding='utf8'))
# Same key as t() in app/js/sprache.js.
def key(s):
    h,g=0x811c9dc5,0x1000193
    b=s.encode('utf-16-le')
    for c in struct.unpack('<%dH'%(len(b)//2),b):h=((h^c)*16777619)&0xffffffff;g=((g^c)*2246822519)&0xffffffff
    def base(n):
        r=''
        while n:n,d=divmod(n,36);r='0123456789abcdefghijklmnopqrstuvwxyz'[d]+r
        return r or '0'
    return base(h)+base(g)
words=read('en.json')
def english(s,sport=''):
    s=re.sub(r'\s+',' ',(s or '').replace('\u00ad','')).strip()
    if s in('links','rechts'):return {'links':'left','rechts':'right'}[s]
    if (e:=words.get(key(sport+'|'+s),words.get(key(s)))) is not None:return e
    m=re.fullmatch(r'(.+?)(,?) (links|rechts)',s)
    return english(m[1],sport)+m[2]+(' left' if m[3]=='links' else ' right') if m else s
b=open(root+'/app/a/muskel/muskel.glb','rb').read();size=struct.unpack('<I',b[12:16])[0];nodes=json.loads(b[20:20+size])['nodes'][:66]
names=[n['name'][2:] for n in nodes];up=[-1]*66
for i,n in enumerate(nodes):
    for c in n.get('children',[]):up[c]=i
order=[]
while len(order)<66:order+=[i for i in range(66) if i not in order and (up[i]<0 or up[i] in order)]
rest=np.zeros((66,3))
for i in order:rest[i]=np.array(nodes[i]['translation'])+(rest[up[i]] if up[i]>=0 else 0)
joints=['Hips','Spine','Spine1','Spine2','Neck','Head']+[a+b for a in('Left','Right') for b in('Shoulder','Arm','ForeArm','Hand','UpLeg','Leg','Foot','ToeBase')]
turned=[names.index(n+'Tw' if n in('LeftArm','RightArm') else n) for n in joints] # The twist bone carries the true turn of the upper arm.
def mul(a,b):
    v=np.cross(a[:,:3],b[:,:3])+a[:,3:]*b[:,:3]+b[:,3:]*a[:,:3];return np.concatenate([v,a[:,3:]*b[:,3:]-(a[:,:3]*b[:,:3]).sum(1,keepdims=True)],1)
flags=dict(re.findall(r'^- \[ \] .*?\(`(\w+)`\): (.+)$',open(root+'/FLAGGED.md',encoding='utf8').read(),re.M))
index=read('pakete/index.json');packs={};clips=[];data=bytearray()
def add(clip,entry,phases,partner=''):
    if clip not in index:return False
    pack,at,length=index[clip]
    if pack not in packs:
        f=root+'/app/a/pakete/'+pack+'.bin';packs[pack]=open(f,'rb').read() if os.path.exists(f) else None
    if packs[pack] is None:return False
    b=packs[pack][at:at+length];size=int.from_bytes(b[:4],'little');h=json.loads(b[4:4+size]);o=4+size;n=h['n'];q=np.zeros((n,66,4));q[...,3]=1
    k=len(h['frei']);q[:,h['frei']]=np.frombuffer(b,'<i2',n*k*4,o).reshape(n,k,4)/32767;o+=n*k*8
    m=len(h['fest']);q[:,h['fest']]=np.frombuffer(b,'<i2',m*4,o).reshape(1,m,4)/32767;o+=m*8;o+=-(o-4-size)%4
    hips=np.frombuffer(b,'<f4',n*3,o).reshape(n,3)*100
    if h['fps']!=60 or n<8 or not np.isfinite(hips).all() or abs(hips).max()>3200:return False
    q/=np.maximum(np.linalg.norm(q,axis=2,keepdims=True),1e-9);world=[None]*66
    for i in order:world[i]=q[:,i] if up[i]<0 else mul(world[up[i]],q[:,i])
    pose=np.stack([world[i] for i in turned],1)[::2];t=len(pose)
    hands=[]
    for s in('Left','Right'): # Mean fold of the last four fingers' joints, in degrees.
        f=[names.index(s+'Hand'+x+y) for x in('Index','Middle','Ring','Pinky') for y in '123'];fold=float(np.degrees(2*np.arccos(np.clip(abs(np.median(q[:,f,3],0)),0,1))).mean())
        hands.append('fist' if fold>58 else 'grip' if fold>30 else 'open' if fold<8 else 'relaxed')
    sport=entry['sport'];c=dict(key=clip,sport=english(sport),name=english(entry['bewegung'],sport),made={'aufnahme':'captured','gemischt':'mixed'}.get(entry['art'],'handmade'),frames=t,at=len(data),hands=hands,phases=[[english(phases.get(p,{}).get('name',p),sport),round(a*30)] for p,a,_ in h['phasen']])
    if entry.get('gruppe'):c['group']=english(entry['gruppe'],sport)
    if h.get('kontakt') is not None:c['contact']=[round(x*30) for x in np.ravel(h['kontakt']).tolist() if isinstance(x,(int,float))]
    if h.get('kreis'):
        c['loop']=True
        if isinstance(h.get('versatz'),list):c['step']=[round(float(h['versatz'][0])*100,1),round(float(h['versatz'][-1])*100,1)]
    if h['ding']:c['props']=len(h['ding'])
    if partner:c['partner']=partner
    if clip in flags:c['flag']=flags[clip]
    clips.append(c);data.extend(np.concatenate([np.round(hips[::2]*10).reshape(t,3),np.round(pose*32767).reshape(t,88)],1).astype('<i2').tobytes());return True
lost=0;done=set()
for e in read('daten.json'):
    roles=e.get('rollen') or [];others=[r['clip'] for r in roles if r['clip']!=e['key'] and r['clip'] in index]
    for clip,phases,partner in [(e['key'],e['phasen'],others[0] if others else '')]+[(r['clip'],r.get('phasen') or {},'') for r in roles if r['clip'] in others]:
        if clip in done:continue
        done.add(clip);lost+=not add(clip,e,phases,partner)
head=json.dumps(dict(source='Booca All Sports, booca.org, CC BY 4.0. Recordings: mocap.cs.cmu.edu, NSF EIA-0196217',rest=[[round(float(x)*100,3) for x in rest[names.index(n)]] for n in joints],clips=clips),ensure_ascii=False,separators=(',',':')).encode()
open(out,'wb').write(b'SPO1'+struct.pack('<I',len(head))+head+bytes(data));print(len(clips),'motions,',lost,'left out,',round(len(data)/1e6,1),'MB of poses,',round(len(head)/1e3),'KB of names')
