"""Read the CMU/cgspeed BVH hierarchy, evaluate FK, measure in limb lengths."""
from pathlib import Path
import math as m,json,statistics as st,sys
def sub(a,b):return tuple(x-y for x,y in zip(a,b))
def add(a,b):return tuple(x+y for x,y in zip(a,b))
def scale(a,k):return tuple(x*k for x in a)
def length(a):return m.hypot(*a)
def unit(a):return scale(a,1/max(length(a),1e-8))
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def mat(a,v):return tuple(dot(row,v) for row in a)
def turn(q,i,a):
    c,s=m.cos(m.radians(a)),m.sin(m.radians(a))
    j,k=(i+1)%3,(i+2)%3
    for r in q:r[j],r[k]=c*r[j]+s*r[k],-s*r[j]+c*r[k]
def read(path,stride=1):
    stack=[];tree={};n=0;offset={};channels={};name=''
    with open(path) as file:
        for line in file:
            p=line.split()
            if not p:continue
            if p[0] in ('ROOT','JOINT','End'):name=p[1] if p[0]!='End' else stack[-1]+'Tip'
            elif p[0]=='{':
                tree[name]=stack[-1] if stack else '';stack.append(name);channels[name]=[]
            elif p[0]=='}':stack.pop()
            elif p[0]=='OFFSET':offset[name]=tuple(map(float,p[1:]))
            elif p[0]=='CHANNELS':
                for label in p[2:]:
                    channels[name].append((n,'XYZ'.index(label[0]),label[1:]));n+=1
            elif p[0]=='Frames:':count=int(p[1])
            elif p[0]=='Frame':dt=float(p[-1]);break
        assert abs(dt-1/120)<1e-6 and not stack
        for index,line in enumerate(file):
            if stride>1 and (index==0 or (index-1)%stride):continue
            if not line.strip():continue
            row=list(map(float,line.split()));assert len(row)==n
            rot={'':[[1.,0,0],[0,1.,0],[0,0,1.]]};pos={'':(0,0,0)}
            for name,par in tree.items():
                q=[v[:] for v in rot[par]];d=list(offset[name])
                for j,i,k in channels[name]:
                    if k=='position':d[i]+=row[j]
                    else:turn(q,i,row[j])
                rot[name]=q;pos[name]=add(pos[par],mat(rot[par],d))
            yield pos
def measure(path):
    raw=list(read(path))[1:];ref=raw[0] # omit the converter rest frame
    def segment(a,b):return m.dist(ref[a],ref[b])
    arm=segment('RightArm','RightForeArm')+segment('RightForeArm','RightHand')
    leg=segment('LeftUpLeg','LeftLeg')+segment('LeftLeg','LeftFoot')
    floor=min(p[s+'ToeBaseTip'][1] for p in raw for s in ['Left','Right'])
    X=unit(sub(ref['LeftUpLeg'],ref['RightUpLeg']));Y=(0,1,0);Z=unit(cross(X,Y));M=[cross(Y,Z),Y,Z]
    out=[]
    for p in raw:
        d={'hip':(p['Hips'][1]-floor)/leg}
        for s in ['Left','Right']:
            k=s[0];a=p[s+'Arm'];e=p[s+'ForeArm'];w=p[s+'Hand']
            d[k]=scale(mat(M,sub(w,a)),1/arm)
            d[k+'pos']=scale(mat(M,sub(w,ref['Hips'])),1/arm)
            d[k+'e']=scale(mat(M,sub(e,a)),1/arm)
            d[k+'foot']=min(p[s+'ToeBaseTip'][1]-floor,p[s+'Foot'][1]-floor-leg*.07)/leg
            u,v=sub(p[s+'Leg'],p[s+'UpLeg']),sub(p[s+'Foot'],p[s+'Leg'])
            d[k+'knee']=m.degrees(m.acos(max(-1,min(1,dot(unit(u),unit(v))))))
        out.append(d)
    return out
# Sample a trajectory in its own chord frame. Residual height is
# perpendicular to the chord. The original skeleton and pose are not replayed.
def trace(data,key,start,end):
    pts=[d[key+'pos'] for d in data[start:end+1]]
    delta=sub(pts[-1],pts[0]);f=unit(delta);n=length(delta)
    y=(0,1,0);up=unit(sub(y,scale(f,dot(f,y))))
    def at(j):
        a=j*(len(pts)-1)/16;t=int(a);w=a-t
        d=sub(add(scale(pts[t],1-w),scale(pts[min(t+1,len(pts)-1)],w)),pts[0])
        return (dot(d,f)/n,dot(d,up)/n)
    return list(zip(*(at(j) for j in range(17))))
def arr(a):return '{'+','.join(f'{x:.5f}f' for x in a)+'}'
def build(path):
    def take(name):return measure(path/(name+'.bvh'))
    out=['// Generated from CMU Graphics Lab trials by research/profiles.py. See research/README.md.','#pragma once','namespace motiondata {','struct Curve {const char* trial;float frames,along[17],up[17];};']
    for style,trial,k,a,b in [('jab','13_17','L',341,365),('strike','02_05','R',265,343),('lift','02_06','R',141,275)]:
        x,y=trace(take(trial),k,a,b)
        out.append('inline constexpr Curve '+style+'={"'+trial+'",'+str((b-a)/4)+'f,'+arr(x)+','+arr(y)+'};')
    out.append('struct Cycle {const char* trial;float cadence,peak;};')
    for key,name in [('walking','02_01'),('brisk','02_02'),('jogging','02_03')]:
        d=take(name);periods=[];knees=[]
        for k in ('Lknee','Rknee'):
            peak=[i for i in range(7,len(d)-7) if d[i][k]==max(p[k] for p in d[i-7:i+8]) and d[i][k]>50]
            periods.extend(b-a for a,b in zip(peak,peak[1:]))
            knees.extend(d[i][k] for i in peak)
        out.append('inline constexpr Cycle '+key+'={"'+name+'",%.3ff,%.3ff};'%(14400/st.median(periods),st.median(knees)))
    d=take('02_04');height=[r['hip'] for r in d]
    out.append('inline constexpr float jumpExcursion=%.4ff; // 02_04, leg lengths'%(max(height)-min(height)))
    out.append('}')
    return '\n'.join(out)+'\n'
if __name__=='__main__':
    Path(sys.argv[2]).write_text(build(Path(sys.argv[1])),encoding='utf-8')
