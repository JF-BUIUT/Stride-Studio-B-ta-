"""Build hands.bin from library/ of github.com/kevintngo/handcraft: python -I build_hands.py library out.bin
Reads hands.glb and catalog.json only, runs none of its code. Needs numpy. Motions: Handcraft, MIT License, (c) kevintngo.
Per frame at 30 fps, int16: the directions of the 15 finger segments in the frame of the hand (along the middle finger, toward the index, out of the palm), then the turn of the wrist there as a quaternion.
Left and right are mirror images of each other, so one side is enough."""
import sys,json,struct
import numpy as np
lib,out=sys.argv[1:3];b=open(lib+'/hands.glb','rb').read();n=struct.unpack('<I',b[12:16])[0];g=json.loads(b[20:20+n]);data=b[n+28:]
def values(i):
    a=g['accessors'][i];v=g['bufferViews'][a['bufferView']];w={'SCALAR':1,'VEC3':3,'VEC4':4}[a['type']];t={5126:'<f4',5122:'<i2'}[a['componentType']]
    x=np.frombuffer(data,t,a['count']*w,v.get('byteOffset',0)+a.get('byteOffset',0)).reshape(-1,w).astype(float);return x if t=='<f4' else x/32767
def rot(q,v):u=q[...,:3];return v+2*np.cross(u,np.cross(u,v)+q[...,3:]*v)
def mul(a,b):return np.concatenate([a[...,3:]*b[...,:3]+b[...,3:]*a[...,:3]+np.cross(a[...,:3],b[...,:3]),a[...,3:]*b[...,3:]-(a[...,:3]*b[...,:3]).sum(-1,keepdims=True)],-1)
unit=lambda v:v/np.linalg.norm(v,axis=-1,keepdims=True)
nodes=g['nodes'];index={x['name']:i for i,x in enumerate(nodes)};moves={a['name']:a for a in g['animations']}
def turns(name):
    return {nodes[c['target']['node']]['name']:values(a['samplers'][c['sampler']]['output']) for a in [moves[name]] for c in a['channels'] if c['target']['path']=='rotation'}
clips=[];raw=b''
for take in json.load(open(lib+'/catalog.json',encoding='utf8'))['takes']:
    q=turns(take['handClips']['r']);wrist=turns(take['wristClips']['r']);count=take['frames'];assert all(len(x) in(1,count) for x in list(q.values())+list(wrist.values()))
    place={};world={}
    for f in('index','middle','ring','pinky','thumb'):
        p=np.zeros((count,3));w=np.tile([0,0,0,1.],(count,1))
        for j in(1,2,3):
            node=nodes[index[f'{f}_0{j}_r']];p=p+rot(w,np.array(node['translation'],float));w=mul(w,np.broadcast_to(q.get(node['name'],[node.get('rotation',[0,0,0,1])]),(count,4)));place[f,j]=p;world[f,j]=w
    along=unit(place['middle',1][0]);across=place['index',1][0]-place['pinky',1][0];across=unit(across-across@along*along);frame=np.stack([along,across,-np.cross(along,across)])
    way=[]
    for f in('index','middle','ring','pinky','thumb'):
        tip=np.sign(nodes[index[f+'_03_r']]['translation'][0])*np.array([1.,0,0]) # The bones of the bank run along X; the last one has nothing beyond it.
        way+=[unit(place[f,2]-place[f,1])@frame.T,unit(place[f,3]-place[f,2])@frame.T,rot(world[f,3],tip)@frame.T]
    w=np.broadcast_to(wrist.get('hand_r',[[0,0,0,1.]]),(count,4));w=np.concatenate([-w[:,:3]@frame.T,w[:,3:]],1) # The frame is a mirror image: the axis changes sign.
    x=np.concatenate(way+[w],1)[::2];clips.append(dict(name=take['id'],what=take['description'],group=take['group'],loop=take['loop'],frames=len(x),at=len(raw)//98));raw+=np.round(x*32767).astype('<i2').tobytes()
text=json.dumps(dict(source='Handcraft, (c) kevintngo, MIT License, github.com/kevintngo/handcraft',clips=clips)).encode()
open(out,'wb').write(b'HAN1'+struct.pack('<I',len(text))+text+raw);print(len(clips),'clips',len(raw)//98,'frames')
