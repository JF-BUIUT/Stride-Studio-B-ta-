"""Build with python research/build_library.py path/to/flat/cmu-bvh-directory"""
from profiles import *
import struct,re,collections
Y=(0,1,0)
def flat(x):return x[0],0,x[2]
def encode(path,kind):
    frames=list(read(path,4))
    a=frames[0]
    def span(x,y,z):return m.dist(a[x],a[y])+m.dist(a[y],a[z])
    leg=span('LeftUpLeg','LeftLeg','LeftFoot')
    arm=span('LeftArm','LeftForeArm','LeftHand')
    Z=unit(cross(sub(a['LeftUpLeg'],a['RightUpLeg']),Y))
    travel=flat(sub(frames[-1]['Hips'],a['Hips']))
    if kind<2 and length(travel)>leg:Z=unit(travel)
    M=[cross(Y,Z),Y,Z]
    floor=st.quantiles([p[s+'Foot'][1] for p in frames for s in ('Left','Right')],n=50)[0]
    def axis(p,x):return mat(M,sub(p['Left'+x],p['Right'+x]))
    def yaw(x):return m.atan2(-x[2],x[0])
    data=[]
    for p in frames:
        h=p['Hips'];d=mat(M,sub(p['Neck'],h))
        row=[*scale(mat(M,sub(h,a['Hips'])),1/leg),(h[1]-floor)/leg,m.atan2(d[2],d[1]),yaw(axis(p,'Arm')),-m.atan2(d[0],d[1]),yaw(axis(p,'UpLeg'))]
        for s in ('Left','Right'):
            def delta(x,y):return mat(M,sub(p[s+x],p[s+y]))
            toe=delta('ToeBase','Foot')
            row.extend([*scale(delta('Foot','UpLeg'),1/leg),*unit(delta('Leg','UpLeg')),*scale(delta('Hand','Arm'),1/arm),*unit(delta('ForeArm','Arm')),max(0,(p[s+'Foot'][1]-floor)/leg-.015),m.atan2(-toe[1],length(flat(toe)))])
        assert all(map(m.isfinite,row))
        data.append(struct.pack('<36f',*row))
    return struct.pack('<5sBI',path.stem.encode(),kind,len(data))+b''.join(data)
if __name__=='__main__':
    base=Path(sys.argv[1]);clips=[];stats=collections.Counter()
    for line in (base/'cmu-mocap-index-text.txt').read_text(encoding='latin1').splitlines():
        match=re.fullmatch(r'(\d\d_\d\d)\s+(walk|run|run/jog|boxing|punch/strike|kick)',line)
        if not match:continue
        id,label=match.groups();path=base/(id+'.bvh')
        if not path.exists():continue
        kind={'walk':0,'run':1,'run/jog':1,'boxing':2,'punch/strike':2,'kick':3}[label]
        clips.append(encode(path,kind));stats[label]+=1
    print(stats,len(clips),sum((len(c)-10)//144 for c in clips))
    Path('motions.bin').write_bytes(struct.pack('<4sI',b'SMM1',len(clips))+b''.join(clips))
