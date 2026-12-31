"""Blender background task. Upright body, arms in a T-pose or lowered in an A-pose, Z up, facing -Y after import."""
import sys
from pathlib import Path
import bpy
import numpy as np
from mathutils import Matrix

args=sys.argv[sys.argv.index("--")+1:]
src,dst=map(Path,args[:2])
if dst.exists() or dst.suffix.lower()!=".fbx":
    raise ValueError("Choose a new FBX output file")
bpy.ops.wm.read_factory_settings(use_empty=True)
ext=src.suffix.lower()
if ext==".fbx": bpy.ops.import_scene.fbx(filepath=str(src),use_anim=False)
elif ext==".obj": bpy.ops.wm.obj_import(filepath=str(src))
elif ext==".glb": bpy.ops.import_scene.gltf(filepath=str(src))
else: raise ValueError("Expected FBX, OBJ or GLB")
objects=list(bpy.context.scene.objects)
meshes=[o for o in objects if o.type=="MESH" and len(o.data.vertices)]
if not meshes or any(o.type=="ARMATURE" for o in objects):
    raise ValueError("Select an unrigged mesh")
for o in meshes:
    mat=o.matrix_world.copy()
    o.parent=None
    o.data=o.data.copy()
    o.data.transform(mat,shape_keys=True)
    o.matrix_world=Matrix.Identity(4)
    o.vertex_groups.clear()
    for m in o.data.materials:
        if m and m.node_tree:
            shader=m.node_tree.nodes.get("Principled BSDF")
            if shader: m.diffuse_color=shader.inputs["Base Color"].default_value
def coords(o):
    a=np.empty(3*len(o.data.vertices),dtype=np.float32)
    o.data.vertices.foreach_get("co",a)
    return a.reshape(-1,3)
# The body as a solid made of small cells: joints, limbs and weights are read inside it, never guessed from the pose.
CELLS=160 # Over the height of the body.
def unit(a): return a/max(1e-9,np.linalg.norm(a))
def grow(m,corners):
    # One cell further, through faces or through corners too: alternating both keeps distances nearly round.
    out=m.copy()
    for axis in range(3):
        a=out.copy() if corners else m
        out|=np.roll(a,1,axis)|np.roll(a,-1,axis)
    return out
def fill(tri):
    # Split the triangles until none is larger than a cell, mark the cells they touch, then fill the inside.
    small=[]
    while len(tri):
        big=np.linalg.norm(tri-np.roll(tri,1,1),axis=2).max(1)>.8/CELLS
        small.append(tri[~big].reshape(-1,3))
        t=tri[big];m=(t+np.roll(t,-1,1))/2
        tri=np.concatenate([np.stack([t[:,i],m[:,i],m[:,i-1]],1) for i in range(3)]+[m])
    p=np.concatenate(small);lo=p.min(0)-8/CELLS
    c=((p-lo)*CELLS).astype(int)
    shell=np.zeros(c.max(0)+9,bool);shell[tuple(c.T)]=True
    # Clothes leave gaps over missing skin: close them a little more until the trunk is full.
    middle=int(-lo[0]*CELLS);a,b=(int((k-lo[2])*CELLS) for k in (.55,.75))
    span=np.mean([np.ptp(np.flatnonzero(s))+1 for s in shell[middle,:,a:b].T if s.any()] or [1])
    for r in range(1,6):
        wall=shell
        for k in range(r): wall=grow(wall,k%2==1)
        out=np.zeros_like(wall);out[0]=True;count=0
        while count!=(count:=out.sum()): out=grow(out,False)&~wall;out[0]=True
        inside=~out
        for k in range(r): inside=~grow(~inside,k%2==1)
        inside|=shell
        if inside[middle,:,a:b].sum(0).mean()>.9*span: break
    return inside,lo
def travel(seed,inside,steps):
    # Cells to cross from the seed to every other one without leaving the body.
    d=np.full(inside.shape,-1,np.int16);now=seed&inside;d[now]=0
    for k in range(1,steps):
        nxt=grow(now,k%2==0)&inside;d[nxt&~now]=k;now=nxt
    return d

def find_fingers(Q,edges,wrist,ahead):
    # Walk back from the ends of the hand along the skin: a finger lives from its tip to the web where it meets another.
    import heapq
    rel=Q-wrist;near=(np.linalg.norm(rel,axis=1)<.17)&(rel@ahead>-.012);links={}
    for a,b in edges[near[edges].all(1)].tolist():
        links.setdefault(a,{})[b]=links.setdefault(b,{})[a]=float(np.linalg.norm(Q[a]-Q[b]))
    d={i:0. for i in links if np.linalg.norm(rel[i])<.03};heap=[(0.,i) for i in d]
    while heap:
        k,i=heapq.heappop(heap)
        if k>d[i]: continue
        for j,l in links[i].items():
            if k+l<d.get(j,9): d[j]=k+l;heapq.heappush(heap,(k+l,j))
    root={};group={};found=[]
    def find(i):
        while root[i]!=i: root[i]=root[root[i]];i=root[i]
        return i
    for i in sorted(d,key=lambda i:-d[i]):
        root[i]=i;group[i]=[i]
        for j in links[i]:
            if j not in root: continue
            a,b=find(i),find(j)
            if a==b: continue
            if d[a]<d[b]: a,b=b,a
            if d[b]-d[i]>.012: found.append((d[b]-d[i],b,group[b][:],d[i]))
            root[b]=a;group[a]+=group.pop(b)
    # The longest one has met every other: it ends at the highest web.
    taken={i for f in found for i in f[2]}
    for a in {find(i) for i in root}:
        web=max([w for _,b,_,w in found if b in group[a]],default=0)
        found.append((d[a]-web,a,[i for i in group[a] if d[i]>=web and i not in taken],web))
    return sorted((f for f in found if f[0]>.012),key=lambda f:-f[0])[:5],d
def phalanges(Q,found,d):
    # Thumb first, then from the index to the little finger: knuckle, two joints and the tip, with the skin of each.
    rows=[]
    for life,tip,g,web in found:
        g=np.array(g);t=np.array([d[i] for i in g]);p=Q[g]
        base,end=p[t<web+.25*life].mean(0),p[t>web+.8*life].mean(0)
        rows.append((unit(end-base),base,g,life,tip))
    mean=unit(sum(r[0] for r in rows))
    thumb=min(range(len(rows)),key=lambda i:d[rows[i][4]]+.02*(rows[i][0]@mean));first=rows.pop(thumb)
    rows.sort(key=lambda r:np.linalg.norm(r[1]-first[1]));out=[];at=np.linspace(.12,.88,6)
    for i,(way,_,g,life,tip) in enumerate([first]+rows):
        p,tip=Q[g],Q[tip];along=(tip-p)@way;c=[]
        for u in at*life:
            m=abs(along-u)<.12*life;c.append(p[m].mean(0) if m.any() else tip-way*u)
        c=np.array(c);back=unit(c[0]*.3+c[2]*.7-c[-1])
        point=lambda u:np.array([np.interp(u,at,c[:,k]) for k in range(3)])-max(0,u-.88)*life*back
        out.append(([point(u) for u in ((1.95,1.3,.6) if i==0 else (1.18,.75,.38))]+[tip],p))
    return out

def measure(P,F,inside,lo):
    """Joints of a soft body, in heights. Proportions were fitted on ten bodies whose real joints are known."""
    J={};hands={}
    cells=np.argwhere(inside);X=(cells+.5)/CELLS+lo;mid=int(round(-lo[0]*CELLS))
    _,ids,back=np.unique(np.round(P,5),axis=0,return_index=True,return_inverse=True)
    Q=P[ids];f=back.ravel()[F];edges=np.concatenate([f[:,[0,1]],f[:,[1,2]],f[:,[2,0]]])
    front=inside.any(1);xs,zs=((np.arange(front.shape[i])+.5)/CELLS+lo[2*i] for i in (0,1))
    trunk=inside.copy();n=110
    for s,k in ((1,'_l'),(-1,'_r')):
        # Sections of the arm at equal distance from its end: their centres run through the joints in any pose.
        seed=np.zeros_like(inside);seed[tuple(cells[np.argmax(s*X[:,0]-10*(X[:,2]<.25))])]=True
        d=travel(seed,inside,n)[tuple(cells.T)];ok=d>=0
        area=np.bincount(d[ok],minlength=n).astype(float)
        C=np.stack([np.bincount(d[ok],weights=X[ok,j],minlength=n)/np.maximum(1,area) for j in range(3)],1)
        smooth=lambda a:np.convolve(np.pad(a,1,'edge'),np.ones(3)/3,'valid')
        area=smooth(area);C=np.stack([smooth(C[:,j]) for j in range(3)],1)
        w=8+int(np.argmin(area[8:26]*(1+((np.arange(8,26)-16)/14)**2)))
        end=next((j for j in range(w+10,n) if area[j]>.125*area.max()),0)
        if not .12<np.linalg.norm(C[w]-C[end])<.5 or s*C[w][0]<.12:
            raise ValueError("Arms not found: spread them in a T-pose or lower them in an A-pose, away from the body")
        trunk[tuple(cells[ok&(d<end-3)].T)]=False
        a,b=C[w+int(.58*(end-w))],C[w+int(.82*(end-w))];way=unit((b-a)*[1,0,1])
        thick=np.sqrt(np.median(area[w+(end-w)//2:end-3])/np.pi)/CELLS
        # The armpit: the highest empty place under the arm, seen from the front.
        U,Z=np.meshgrid(s*xs,zs,indexing='ij');line=b[2]+(U-s*b[0])*way[2]/min(-.05,s*way[0]);goal=b+.05*way
        gap=np.hypot(U-s*goal[0],Z-goal[2]);gap[front|(U<.03)|(U>s*a[0])|(Z>line)]=9
        pit=U[np.unravel_index(np.argmin(gap),gap.shape)]
        # The shoulder: up the line of the arm, as deep under the skin as the arm is thick.
        best=9
        for t in np.arange(0,.3,.002):
            p=b+way*t;i,j=((p[:2]-lo[:2])*CELLS).astype(int);column=np.flatnonzero(inside[i,j])
            if s*p[0]<.04 or not len(column): break
            deep=(column.max()+1)/CELLS+lo[2]-p[2]
            e=(s*p[0]-np.clip(.94*pit,.118*p[2],.14*p[2]))**2+(deep-1.12*thick)**2
            if e<best: best=e;J['upperarm'+k]=p
        found,far=find_fingers(Q,edges,C[w],unit(C[2]-C[w]))
        if len(found)>=4: # The palm goes with the length of the fingers: gloves and cuffs hide the narrowest place.
            three=found[:3];web=np.mean([Q[g][np.array([far[i] for i in g])<v+.008].mean(0) for _,_,g,v in three],0)
            w=min(range(6,30),key=lambda j:abs(np.linalg.norm(C[j]-web)-1.6*np.mean([x[0] for x in three]))+.25*abs(j-w)/CELLS)
            hands[k]=phalanges(Q,found,far)
        J['hand'+k]=C[w]
        size=lambda j,b:np.linalg.norm(C[j]-b)
        J['lowerarm'+k]=C[min(range(w,end+1),key=lambda j:abs(size(j,C[w])/max(1e-6,size(j,J['upperarm'+k]))-.94))]
    for name in ('hand','lowerarm','upperarm'): # Bodies are built alike on both sides.
        a,b=J[name+'_l'],J[name+'_r']*[-1,1,1]
        if np.linalg.norm(a-b)<.03: J[name+'_l']=(a+b)/2;J[name+'_r']=(a+b)/2*[-1,1,1]
    top,cy=((J['upperarm_l']+J['upperarm_r'])/2)[[2,1]]
    def leg(s,z):
        z=int((z-lo[2])*CELLS);a=trunk[:,:,z-1:z+2].any(2);i,j=np.nonzero(a[mid:] if s>0 else a[:mid])
        if not len(i): raise ValueError("Legs not found")
        return np.array([(i.mean()+.5+(mid if s>0 else 0))/CELLS+lo[0],(j.mean()+.5)/CELLS+lo[1]])
    for s,k in ((1,'_l'),(-1,'_r')):
        hip,shin=leg(s,.58*top),leg(s,.127*top)
        J['thigh'+k]=np.array([(hip[0]+s*.075*top)/2,hip[1]+.017,.657*top]);J['calf'+k]=np.r_[leg(s,.363*top),.363*top]
        J['foot'+k]=np.r_[shin[0],shin[1]-.002,.062*top]
        sole=P[(s*P[:,0]>0)&(P[:,2]<.03)];heel,toe=sole[:,1].max(),sole[:,1].min();fore=np.median(sole[sole[:,1]<heel-.6*(heel-toe),0])
        J['ball'+k]=np.array([fore,heel-.71*(heel-toe),.018]);J['toe'+k]=np.array([fore,toe,.015]);J['heel'+k]=np.array([shin[0],heel,.02])
        J['clavicle'+k]=np.array([s*.018,cy,top+.012])
    hip=(J['thigh_l']+J['thigh_r'])/2
    # A nearly straight limb must still fold the right way: elbows lean back, knees forward.
    for a,b,c,back in (('upperarm','lowerarm','hand',1.),('thigh','calf','foot',-1.)):
        for k in ('_l','_r'):
            d=unit(J[c+k]-J[a+k]);off=J[b+k]-J[a+k];on=d*(off@d);off=off-on;y=np.array([0,back,0]);y=unit(y-d*(y@d))
            lean=max(off@y,.006);side=off-y*(off@y);J[b+k]=J[a+k]+on+y*lean+side*min(1,.5*lean/max(1e-9,np.linalg.norm(side)))
    J['pelvis']=np.array([0,hip[1],hip[2]+.01]);J['neck_01']=np.array([0,cy+.008,1.068*top]);J['head']=np.array([0,cy-.014,1.143*top])
    for i,t in enumerate((.2,.42,.68)): J['spine_0%d'%(i+1)]=J['pelvis']*(1-t)+J['neck_01']*t
    return J,hands

cloud=np.vstack([coords(o) for o in meshes])
lo,hi=cloud.min(0),cloud.max(0)
h=hi[2]-lo[2]
if h<1e-6 or not .3<(hi[0]-lo[0])/h<1.38 or (hi[1]-lo[1])>.55*h:
    raise ValueError("Expected an upright body with its arms in a T-pose or an A-pose along X")
origin=(lo+hi)/2
origin[2]=lo[2]
body=(cloud-origin)/h
x,y,z=body.T
band=(abs(x)>.235)&(z>.57)
straight=np.any(band) and .66<np.median(z[band])<.9 and np.std(z[band])<.07
shoulder=float(np.median(z[band])) if straight else .78
cy=float(np.median(y[band])) if straight else 0.

# Estimate separate mechanical parts. Never split a connected skin at a joint.
def islands(o):
    parent=list(range(len(o.data.vertices)))
    def root(i):
        while parent[i]!=i:
            parent[i]=parent[parent[i]]
            i=parent[i]
        return i
    for edge in o.data.edges:
        i,j=edge.vertices
        parent[root(i)]=root(j)
    parts={}
    for i in range(len(parent)):
        parts.setdefault(root(i),[]).append(i)
    pts=(coords(o)-origin)/h
    for ids in parts.values():
        q=pts[ids]
        low,high=q.min(0),q.max(0)
        size=high-low
        midpoint=(high+low)/2
        # A collection of closed ellipsoidal shells is a strong robot cue.
        radius=np.linalg.norm(2*(q-midpoint)/np.maximum(size,1e-6),axis=1)
        yield ids,midpoint,size,len(ids)>=24 and np.mean(abs(radius-1))<.055

parts={o:list(islands(o)) for o in meshes}
pieces=[part for group in parts.values() for part in group]
spheres=[p for ids,p,size,round_part in pieces if round_part and min(size)>.032 and min(size)>.72*max(size)]
def joint(sign,u):
    target=np.array([sign*u,cy,shoulder])
    return min(spheres,key=lambda p:np.linalg.norm(p-target),default=target)
anchors={(s,u):joint(s,u) for s in (-1,1) for u in (.11,.26,.4)}
automatic=(straight and len(spheres)>=6 and all(abs(p[0]-s*u)<.035 and abs(p[2]-shoulder)<.04
             for (s,u),p in anchors.items()) and all(ok for _,_,_,ok in pieces))
rigid="--rigid" in args or (automatic and "--soft" not in args)
if rigid and (not straight or len(pieces)<6 or any(max(sz)>.45 for _,_,sz,_ in pieces)):
    raise ValueError("Rigid binding requires separate body parts in a T-pose. Use soft binding for a continuous mesh.")
print("Binding", "rigid" if rigid else "soft",len(pieces),"components")
if rigid:
    # A segmented robot: joints at its spheres, or at the usual proportions.
    J={"pelvis":(0,cy,.52),"spine_01":(0,cy,.59),"spine_02":(0,cy,.65),"spine_03":(0,cy,(.65+shoulder)/2),
       "neck_01":(0,cy,shoulder),"head":(0,cy,shoulder+.045)}
    hands={}
    for sign,side in [(1,"_l"),(-1,"_r")]:
        leg=(sign*x>0)&(z>.14)&(z<.42)
        hip=float(np.clip(np.median(abs(x[leg])),.037,.11)) if leg.any() else .055
        ly=float(np.median(y[leg])) if leg.any() else cy
        reach=float((sign*x[band]).max())
        if reach<.34: raise ValueError("Both arms must be extended")
        at=lambda u,v=0,w=shoulder:(sign*u,cy+v,w)
        arm=[anchors[sign,u] for u in (.11,.26,.4)] if automatic else [at(.215*reach),at(.515*reach,.008),at(.815*reach)]
        for name,p in zip(["upperarm","lowerarm","hand","clavicle","thigh","calf","foot","ball","toe"],
            [*arm,at(.025*reach),(sign*hip,ly,.515),(sign*hip,ly-.012,.287),(sign*hip,ly,.053),(sign*hip,ly-.075,.022),(sign*hip,ly-.113,.02)]):
            J[name+side]=p
        hands[side]=[([at(reach*u,(i-2)*.010*(1+(.75*j/3 if i==0 else .12)),shoulder-(.009 if not i else 0))
                       for j,u in enumerate(np.linspace(.842 if not i else .898,end,4))],None) for i,end in enumerate([.949,.989,1,.982,.965])]
    J={k:np.array(v,dtype=float) for k,v in J.items()}
else:
    faces=[];shift=0
    for o in meshes:
        o.data.calc_loop_triangles()
        t=np.empty(3*len(o.data.loop_triangles),np.int32)
        o.data.loop_triangles.foreach_get("vertices",t)
        faces.append(t.reshape(-1,3)+shift);shift+=len(o.data.vertices)
    faces=np.concatenate(faces)
    inside,corner=fill(body[faces])
    J,hands=measure(body,faces,inside,corner)
top=float(J["upperarm_l"][2]+J["upperarm_r"][2])/2
shoulder=top
# Split clothing before binding. Preserve UVs, face materials and custom data.
# Never infer a cut across welded polygons without a named material boundary.
def garment_label(name):
    name=name.lower()
    for label,words in [
        ("Jacket",("coat","jacket","manteau","veste")),
        ("Vest",("vest","hoodie","pullover","gilet","sweater")),
        ("Pants",("pants","jeans","trouser","shorts","pantalon","skirt")),
        ("Shirt",("shirt","blouse","chemise","tunic","dress","suit","cloth","outfit"))]:
        if any(word in name for word in words):return label
    return ""

def classify_faces(o):
    from mathutils.bvhtree import BVHTree
    data=o.data
    slots=[garment_label(m.name) if m else "" for m in data.materials]
    base=garment_label(o.name)
    named={k for k in slots if k}
    if not named and not base:return {}
    labels=[slots[f.material_index] if f.material_index<len(slots) else "" for f in data.polygons]
    groups={}
    # Keep unnamed trims attached to the main garment. Avoid treating
    # a skin material as clothing if the object is a whole character.
    fallback=base or ("Body" if o.name.lower() in ("skin","body") else "Original")
    if len(named)>=2 or (named and fallback not in named):
        for i,k in enumerate(labels):
            groups.setdefault(k or fallback,[]).append(i)
        if len(groups)>1:return groups
    if not base:return {}
    pts=(coords(o)-origin)/h
    mapping=np.empty(len(pts),dtype=int)
    upper=[]
    for i,(ids,p,size,_) in enumerate(parts[o]):
        mapping[ids]=i
        if len(ids)>60 and abs(p[0])<.06 and size[0]>.105 and p[2]+size[2]*.5>shoulder-.105 and size[2]>.09:
            upper.append(i)
    by_part={}
    for f in data.polygons:by_part.setdefault(mapping[f.vertices[0]],[]).append(f.index)
    labels={}
    # A cropped outer panel lies just outside the larger shirt surface.
    # Require both coverage and positive offset to reject nearby sleeves.
    if 1<len(upper)<=12:
        for i in upper:
            ids,p,size,_=parts[o][i]
            for j in upper:
                if i==j or parts[o][j][2][0]<size[0]*1.05:continue
                faces=[tuple(data.polygons[k].vertices) for k in by_part.get(j,[])]
                if not faces:continue
                tree=BVHTree.FromPolygons(pts.tolist(),faces)
                samples=ids[::max(1,len(ids)//256)]
                outside=0
                for v in samples:
                    q,n,_,dist=tree.find_nearest(pts[v])
                    if q is not None and dist<.018 and n.dot(pts[v]-np.array(q))>.00012:outside+=1
                if outside>.6*len(samples):
                    labels[i]="Vest"
                    break
    for i,faces in by_part.items():
        ids,p,size,_=parts[o][i]
        label=labels.get(i,base)
        if len(ids)>60 and size[2]>.17 and p[2]+size[2]*.5<.645 and p[2]<.43:
            label="Pants"
        groups.setdefault(label,[]).extend(faces)
    return groups

def separate(o):
    import bmesh
    groups=classify_faces(o)
    if len(groups)<2:return [o]
    pieces=[]
    original=o.name
    for label,faces in groups.items():
        piece=o.copy()
        piece.data=o.data.copy()
        piece.name=original if label=="Original" else label
        bpy.context.collection.objects.link(piece)
        # Edit mode propagates deletions to every shape key, including Basis.
        bpy.ops.object.select_all(action="DESELECT")
        piece.select_set(True)
        bpy.context.view_layer.objects.active=piece
        bpy.ops.object.mode_set(mode="EDIT")
        bm=bmesh.from_edit_mesh(piece.data)
        bm.faces.index_update()
        keep=set(faces)
        bmesh.ops.delete(bm,geom=[f for f in bm.faces if f.index not in keep],context="FACES")
        bmesh.update_edit_mesh(piece.data,destructive=True)
        bpy.ops.object.mode_set(mode="OBJECT")
        assert len(piece.data.polygons)==len(faces)
        pieces.append(piece)
    print("Stride split",original,"=>",", ".join(p.name for p in pieces))
    bpy.data.objects.remove(o,do_unlink=True)
    return pieces

if not rigid and "--keep-merged" not in args:
    meshes=[part for o in meshes for part in separate(o)]
    parts={o:list(islands(o)) for o in meshes}

bpy.ops.object.select_all(action="DESELECT")
rig=bpy.data.armatures.new("Stride")
obj=bpy.data.objects.new("StrideRig",rig)
if not rigid: obj["flesh_weights"]=1 # Stride then skips the shoulder smoothing that older rigs need.
bpy.context.collection.objects.link(obj)
obj.select_set(True)
bpy.context.view_layer.objects.active=obj
bpy.ops.object.mode_set(mode="EDIT")
segments=[]
def bone(name,parent,a,b):
    ed=rig.edit_bones.new(name)
    ed.head=origin+h*np.array(a)
    ed.tail=origin+h*np.array(b)
    if parent: ed.parent=rig.edit_bones[parent]
    ed.use_deform=bool(parent)
    if parent: segments.append((name,np.array(a),np.array(b)))
bone("root",None,(0,J["pelvis"][1],0),(0,J["pelvis"][1],.06))
def limb(names,parent,points):
    for name,a,b in zip(names,points,points[1:]):
        bone(name,parent,a,b);parent=name
chain=["pelvis","spine_01","spine_02","spine_03","neck_01","head"]
limb(chain,"root",[J[n] for n in chain]+[J["head"]*[0,1,0]+[0,0,.995]])
for side in ("_l","_r"):
    names=[n+side for n in ("thigh","calf","foot","ball")]
    limb(names,"pelvis",[J[n] for n in names]+[J["toe"+side]])
    names=[n+side for n in ("clavicle","upperarm","lowerarm","hand")]
    digits=hands.get(side,[])
    palm=digits[len(digits)//2][0][0] if digits else J[names[3]]*1.4-J[names[2]]*.4
    limb(names,"spine_03",[J[n] for n in names]+[palm])
    if "--simple" not in args:
        for name,(points,_) in zip(["thumb","index","middle","ring"][:max(0,len(digits)-1)]+["pinky"],digits):
            limb([name+"_0"+str(k)+side for k in (1,2,3)],names[3],points)
face_shapes={"Face_blink_l","Face_blink_r","Face_smile","Face_brows","Face_press"}
controls=set()
eye_parts={}
if not rigid:
    for o in meshes:
        if o.data.shape_keys:
            controls.update(face_shapes.intersection(o.data.shape_keys.key_blocks.keys()))
        if o.name.lower().split(".")[0] in ("high-poly","eyes","eyeballs"):
            p=(coords(o)-origin)/h
            if p[:,2].min()>top+.04 and np.max(abs(p[:,0]))<.075:
                for sign,k in [(1,"_l"),(-1,"_r")]:
                    mask=p[:,0]*sign>0
                    if mask.any():eye_parts[o,k]=(mask,p[mask].mean(0))
    for i,name in enumerate(sorted(controls)):
        b=rig.edit_bones.new(name);b.parent=rig.edit_bones["head"]
        b.head=origin+h*np.array([0,cy,top+.076+.002*i])
        b.tail=b.head.copy();b.tail.z+=.003*h
    for (_,suffix),(_,loc) in eye_parts.items():
        name="eye"+suffix
        if name in rig.edit_bones:continue
        b=rig.edit_bones.new(name);b.parent=rig.edit_bones["head"]
        b.head=origin+h*loc;b.tail=b.head.copy();b.tail.y-=.012*h
bpy.ops.object.mode_set(mode="OBJECT")
# Four normalized weights per vertex.
A=np.stack([a for _,a,b in segments])
D=np.stack([b-a for _,a,b in segments])
names={n:i for i,(n,_,_) in enumerate(segments)}
fingers=[n for n in names if n.split("_")[0] in ("thumb","index","middle","ring","pinky")]
HEAT=2. # How firmly flesh holds to the nearest bone against the ones around it.

def ramp(d,w):
    t=np.clip(.5+.5*d/w,0,1)
    return t*t*(3-2*t)

def body_weights(inside,lo,bars):
    """Weights in every cell. Heat flows from the bones through the flesh only, so an arm never pulls the ribs
    beside it, and skin and clothes that share a place always move together."""
    cells=np.argwhere(inside);n=len(cells);index=np.full(inside.shape,n);index[tuple(cells.T)]=np.arange(n);X=(cells+.5)/CELLS+lo
    near=np.full(n+1,1e9);owner=np.zeros(n+1,int)
    for j,a,b in bars:
        p=a+np.linspace(0,1,2+int(np.linalg.norm(b-a)*CELLS*2))[:,None]*(b-a);c=np.floor((p-lo)*CELLS).astype(int)
        c=c[((c>=0)&(c<inside.shape)).all(1)];i=index[tuple(c.T)];i=i[i<n]
        dist=np.linalg.norm(X[i]-p[:1],axis=1)*0;near[i]=dist;owner[i]=j
    steps=[(np.array(s),np.linalg.norm(s)) for s in np.ndindex(3,3,3) if s!=(1,1,1)]
    steps=[(s-1,np.linalg.norm(s-1)) for s,_ in steps]
    links=[(index[tuple((cells+s).T)],l) for s,l in steps]
    while True:
        moved=False
        for i,l in links:
            d=near[i]+l;better=d<near[:n]-1e-6
            if better.any(): near[:n][better]=d[better];owner[:n][better]=owner[i][better];moved=True
        if not moved: break
    faces=[i for i,l in links if l==1]
    pull=HEAT/np.maximum(near[:n],.7)**2;degree=sum((i<n).astype(np.float32) for i in faces)
    count=max(j for j,_,_ in bars)+1;goal=np.zeros((n,count),np.float32);goal[np.arange(n),owner[:n]]=pull
    diagonal=(degree+pull)[:,None].astype(np.float32)
    def apply(w):
        w=np.vstack([w,np.zeros((1,count),np.float32)]);return diagonal*w[:n]-sum(w[i] for i in faces)
    # Conjugate gradient, every bone at once.
    w=(goal>0).astype(np.float32);r=goal-apply(w);z=r/diagonal;p=z.copy();rz=(r*z).sum(0)
    for _ in range(80):
        q=apply(p);step=rz/np.maximum(1e-12,(p*q).sum(0));w+=step*p;r-=step*q
        if abs(r).max()<1e-4: break
        z=r/diagonal;new=(r*z).sum(0);p=z+new/np.maximum(1e-12,rz)*p;rz=new
    return np.vstack([np.clip(w,0,1),np.zeros((1,count),np.float32)]),index
def sample(field,points):
    # Read the field between the centres of the eight cells around each point.
    w,index,lo=field;n=len(w)-1;u=(points-lo)*CELLS-.5;c=np.floor(u).astype(int);t=u-c
    out=np.zeros((len(points),w.shape[1]),np.float32);total=np.zeros(len(points),np.float32)
    for s in np.ndindex(2,2,2):
        i=index[tuple(np.clip(c+s,0,np.array(index.shape)-1).T)];k=np.prod(np.where(s,t,1-t),axis=1)*(i<n)+1e-9*(i<n)
        out+=k[:,None].astype(np.float32)*w[i];total+=k.astype(np.float32)
    return out/np.maximum(total,1e-12)[:,None]

def finger_weights(points,w):
    """Share what the hand holds between its fingers. A point on a finger never follows another finger."""
    for side,digits in hands.items():
        hand=names["hand"+side];zone=np.flatnonzero(w[:,hand]>.02)
        if not len(zone) or "thumb_01"+side not in names: continue
        p=points[zone];own=[n for n in fingers if n.endswith("01"+side)]
        def far(a,b):
            t=np.clip((p-a)@(b-a)/((b-a)@(b-a)),0,1)[:,None]
            return np.linalg.norm(p-a-t*(b-a),axis=1)
        wrist=J["hand"+side]
        share=np.stack([np.min([far(wrist,q[0]) for q,_ in digits],0)]+[np.minimum(far(q[0],q[1]),far(q[1],q[3])) for q,_ in digits],1)
        share=(share+.002)**-4;share/=share.sum(1,keepdims=True)
        close=np.stack([np.concatenate([np.linalg.norm(p[i:i+512,None]-skin[None],axis=2).min(1) for i in range(0,len(p),512)]) for _,skin in digits],1)
        sure=np.flatnonzero(close.min(1)<.004);share[sure]=0;share[sure,1+close[sure].argmin(1)]=1
        held=w[zone,hand].copy();w[zone,hand]*=share[:,0]
        for k,(q,_) in enumerate(digits):
            way=[unit(b-a) for a,b in zip([wrist,*q],q)]
            bend=[ramp((p-q[m])@unit(way[m]+way[m+1]),r) for m,r in ((0,.012),(1,.006),(2,.005))]
            i=names[own[k]];part=held*share[:,1+k]
            w[zone,hand]+=part*(1-bend[0])
            for m,v in enumerate((bend[0]*(1-bend[1]),bend[0]*bend[1]*(1-bend[2]),bend[0]*bend[1]*bend[2])): w[zone,i+m]+=part*v
    return w

def soft_weights(o,points):
    w=finger_weights(points,np.hstack([sample((field,index,corner),points),np.zeros((len(points),len(names)-field.shape[1]),np.float32)])[:,order])
    # Even out the palm along real edges, on split UV vertices welded for the occasion.
    _,ids,back=np.unique(np.round(points,6),axis=0,return_index=True,return_inverse=True)
    back=back.ravel();w=w[ids]
    edges=np.empty(len(o.data.edges)*2,dtype=np.int32)
    o.data.edges.foreach_get("vertices",edges)
    edges=back[edges.reshape(-1,2)]
    a,b=np.vstack((edges,edges[:,::-1])).T
    degree=np.maximum(1,np.bincount(a,minlength=len(w)))
    held=[names[n] for n in names if n in fingers or n.startswith("hand")]
    zone=(w[:,held].sum(1)*.45)[:,None]
    for _ in range(3):
        w=w+zone*(np.stack([np.bincount(a,weights=w[b,j],minlength=len(w))/degree for j in range(w.shape[1])],1)-w)*(np.bincount(a,minlength=len(w))>0)[:,None]
    weights=w[back]
    # Separate eye, brow and scalp shells must turn as a unit with the skull.
    # Exclude long hair, collars and the continuous body from this override.
    for ids,p,size,_ in parts[o]:
        if (p[2]-.5*size[2] > top+.05 and
            abs(p[0])+.5*size[0]<.105 and size[2]<.19):
            weights[ids]=0
            weights[ids,names["head"]]=1
    return weights

if not rigid:
    # Bars of heat: the bones, and the parts of the skeleton around them that no bone stands for.
    solid=[n for n in names if n not in fingers];order=[(solid+fingers).index(n) for n in names]
    bars=[(solid.index(n),a,b) for n,a,b in segments if n in solid]
    def bar(name,a,b): bars.append((solid.index(name),np.array(a,float),np.array(b,float)))
    lift=np.array([0,0,.015])
    bar("pelvis",J["thigh_l"]+lift,J["thigh_r"]+lift)
    # The rib cage: its sides stay with the chest when an arm goes up.
    for sign in (1,-1):
        high,low=(np.array([sign*wide*top,J["spine_03"][1]-.01,z*top]) for wide,z in ((.075,.93),(.085,.80)))
        bar("spine_03",high,low)
    bar("head",J["head"],J["head"]-[0,.07,.02])
    for side in ("_l","_r"):
        bar("foot"+side,J["foot"+side],J["heel"+side])
        for points,_ in hands.get(side,[]): bar("hand"+side,J["hand"+side],points[0])
    field,index=body_weights(inside,corner,bars)
for o in meshes:
    groups=[o.vertex_groups.new(name=n) for n,a,b in segments]
    points=(coords(o)-origin)/h
    if (o,"_l") in eye_parts and (o,"_r") in eye_parts:
        for suffix in ("_l","_r"):
            mask,_=eye_parts[o,suffix]
            o.vertex_groups.new(name="eye"+suffix).add(np.flatnonzero(mask).tolist(),1.0,"REPLACE")
    elif rigid:
        # Assign one transform to the entire piece, including face details.
        for ids,p,size,_ in parts[o]:
            t=np.clip(((p-A)*D).sum(1)/(D*D).sum(1),0,1)
            j=int(np.argmin(np.linalg.norm(p-A-t[:,None]*D,axis=1)))
            if p[2]>top+.045 and abs(p[0])<.13:
                j=next(i for i,(name,_,_) in enumerate(segments) if name=="head")
            groups[j].add(ids,1.0,"REPLACE")
    else:
        matrix=soft_weights(o,points)
        idx=np.argpartition(-matrix,3,axis=1)[:,:4]
        weight=np.take_along_axis(matrix,idx,axis=1)
        if not np.all(np.isfinite(weight)) or np.any(weight.sum(1)<=0):
            raise ValueError("Invalid skin weights")
        weight/=weight.sum(1,keepdims=True)
        for k,(indices,weights) in enumerate(zip(idx,weight)):
            for j,w in zip(indices,weights):
                if w>0:groups[j].add([k],float(w),"REPLACE")
    mod=o.modifiers.new("Stride","ARMATURE")
    mod.object=obj
    o.parent=obj
    o.select_set(True)
bpy.ops.export_scene.fbx(filepath=str(dst),use_selection=True,object_types={"MESH","ARMATURE"},use_custom_props=True,
    add_leaf_bones=False,bake_anim=False,axis_forward="-Z",axis_up="Y",
    path_mode="COPY",embed_textures=True)
print("Stride hands",*(len(hands.get(k,[])) for k in ("_l","_r")))
print("Stride rig",len(rig.bones),"bones",len(cloud),"vertices")
