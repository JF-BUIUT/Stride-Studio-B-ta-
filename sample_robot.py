"""Generate an original unrigged T-pose robot with Blender."""
import bpy,sys
from math import atan2
from mathutils import Vector
bpy.ops.wm.read_factory_settings(use_empty=True)
mats=[]
for name,rgb in [("Ceramic",(.83,.91,1)),("Slate",(.03,.055,.12)),("Mint",(.04,.92,.72)),("Orange",(1,.33,.09))]:
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*rgb,1)
    m.use_nodes=True
    m.node_tree.nodes.get("Principled BSDF").inputs["Base Color"].default_value=(*rgb,1)
    mats.append(m)
def pod(loc,size,c=0):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16,ring_count=10,location=loc)
    ob=bpy.context.object
    ob.scale=size
    ob.data.materials.append(mats[c])
pod((0,0,1.08),(.175,.116,.14),1)
pod((0,0,1.25),(.136,.102,.19),1)
pod((0,0,1.42),(.211,.13,.177))
pod((0,-.12,1.43),(.057,.02,.055),2)
pod((0,0,1.59),(.075,.075,.09),1)
pod((0,0,1.75),(.155,.132,.155))
pod((0,-.087,1.75),(.148,.072,.089),1)
for s in [-1,1]:
    def p(x,y,z,a,b,c,k=0):pod((s*x,y,z),(a,b,c),k)
    p(.055,-.155,1.75,.019,.012,.031,2)
    p(.149,0,1.75,.023,.052,.054,3)
    p(.207,0,1.495,.087,.083,.086,1)
    p(.351,0,1.495,.14,.064,.068)
    p(.496,0,1.495,.055,.055,.055,1)
    p(.632,0,1.495,.135,.064,.067)
    p(.761,0,1.495,.048,.045,.045,2)
    p(.823,0,1.495,.073,.065,.037,1)
    for i in range(-2,3):p(.907-.009*abs(i),i*.023,1.495,.056,.011,.014)
    p(.106,0,.79,.088,.096,.228)
    p(.106,-.016,.561,.069,.074,.078,1)
    p(.106,0,.348,.078,.081,.19)
    p(.106,0,.148,.056,.063,.071,3)
    p(.106,-.055,.075,.082,.149,.075,1)
bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.join()
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
bpy.ops.export_scene.fbx(filepath=sys.argv[-1],bake_anim=False,axis_forward="-Z",axis_up="Y")
