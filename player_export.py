"""Background Blender FBX encoder for Stride's fully sampled Fortnite profile."""
import json,sys,bpy
from math import radians
from mathutils import Vector, Matrix, Euler, Quaternion
from pathlib import Path
src,dest=map(Path,sys.argv[sys.argv.index("--")+1:])
profile=json.loads(Path(__file__).with_name('FortnitePlayer.rig').read_text())['bones']
clip=json.loads(src.read_text())
assert clip["source"]=="FortnitePlayer.rig"
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
sc.render.fps=30
sc.frame_start=0
sc.frame_end=clip["end"]
data=bpy.data.armatures.new("Armature")
arm=bpy.data.objects.new("Armature",data)
sc.collection.objects.link(arm)
bpy.context.view_layer.objects.active=arm
arm.select_set(True)
bpy.ops.object.mode_set(mode="EDIT")
up=Matrix.Rotation(radians(90),4,'X')
rest={}
for row in profile:
    x,y,z,w=row["xyzw"]
    name=row["name"]
    world=up @ Matrix.Translation(Vector(row["position"])) @ Quaternion((w,x,y,z)).to_matrix().to_4x4()
    rest[name]=world
    b=data.edit_bones.new(name)
    b.tail=(0,3,0)
    b.matrix=world
    if row["parent"]!="None":b.parent=data.edit_bones[row["parent"]]
bpy.ops.object.mode_set(mode="OBJECT")
last={}
keys={}
for k in clip["keys"]:
    keys.setdefault(k["bone"],[]).append(k)
for name,track in keys.items():
    b=arm.pose.bones[name]
    b.rotation_mode="QUATERNION"
    rotation=rest[name].to_quaternion()
    if b.parent:rotation=rest[b.parent.name].to_quaternion().inverted() @ rotation
    for key in track:
        rx,ry,rz,*loc=key["values"]
        q=Euler(tuple(map(radians,(rx,ry,rz))),"XYZ").to_quaternion()
        if name in last and last[name].dot(q)<0:q.negate()
        last[name]=q
        b.rotation_quaternion=q
        b.location=rotation.inverted() @ (Vector(loc) if b.parent else up.to_3x3() @ Vector(loc))
        for prop in ("rotation_quaternion","location"):
            b.keyframe_insert(data_path=prop,frame=key["frame"])
sc.frame_set(0)
res=bpy.ops.export_scene.fbx(filepath=str(dest.resolve()),use_selection=True,object_types={'ARMATURE'},
    global_scale=1,apply_unit_scale=False,apply_scale_options='FBX_SCALE_NONE',add_leaf_bones=False,
    bake_anim=True,bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,
    bake_anim_force_startend_keying=True,bake_anim_simplify_factor=0.0,armature_nodetype='NULL',
    primary_bone_axis='Y',secondary_bone_axis='X')
assert 'FINISHED' in res
