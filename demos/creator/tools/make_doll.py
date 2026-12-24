import bpy, math, os, sys
from mathutils import Vector, Quaternion

OUT = sys.argv[sys.argv.index('--') + 1] if '--' in sys.argv else 'demos/creator/assets/models'
os.makedirs(OUT, exist_ok=True)

# Clear scene
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
for block in (bpy.data.meshes, bpy.data.materials, bpy.data.armatures, bpy.data.actions):
    for b in list(block):
        if b.users == 0:
            block.remove(b)

scene = bpy.context.scene
scene.render.fps = 30
scene.frame_start = 0
scene.frame_end = 30

# Materials (linear RGB for Blender)
def make_mat(name, rgb, rough=0.65, metal=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get('Principled BSDF')
    bsdf.inputs['Base Color'].default_value = (rgb[0], rgb[1], rgb[2], 1.0)
    bsdf.inputs['Roughness'].default_value = rough
    bsdf.inputs['Metallic'].default_value = metal
    m.diffuse_color = (rgb[0], rgb[1], rgb[2], 1.0)
    return m

M = {
    'skin': make_mat('skin', (0.86, 0.62, 0.48), 0.72),
    'hair': make_mat('hair', (0.12, 0.065, 0.03), 0.55),
    'eye_white': make_mat('eye_white', (0.9, 0.88, 0.82), 0.3),
    'iris': make_mat('iris', (0.05, 0.13, 0.10), 0.25),
    'mouth': make_mat('mouth', (0.32, 0.07, 0.06), 0.55),
    'blush': make_mat('blush', (0.85, 0.32, 0.28), 0.8),
    'cloth': make_mat('cloth', (0.07, 0.25, 0.55), 0.75),
    'trim': make_mat('trim', (0.72, 0.48, 0.10), 0.35, 0.4),
    'trousers': make_mat('trousers', (0.06, 0.12, 0.25), 0.82),
    'boots': make_mat('boots', (0.16, 0.08, 0.04), 0.55),
    'hat': make_mat('hat', (0.45, 0.10, 0.08), 0.8),
}

# Collections of objects per exported model and their bone
body_objs, clothes_objs, hat_objs = [], [], []
obj_info = {}

def finish_obj(obj, mat, bone, group):
    obj.data.materials.append(mat)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    vg = obj.vertex_groups.new(name=bone)
    vg.add(list(range(len(obj.data.vertices))), 1.0, 'REPLACE')
    bpy.ops.object.shade_smooth()
    group.append(obj)
    obj_info[obj.name] = bone

def sphere(name, loc, scale, mat, bone, group, rot=(0,0,0), seg=24, rings=16):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=seg, ring_count=rings, radius=1.0, location=loc, rotation=rot)
    o = bpy.context.object
    o.name = name
    o.scale = scale
    finish_obj(o, mat, bone, group)
    return o

def cyl(name, p1, p2, rad, mat, bone, group, seg=20, smooth_ends=False):
    p1 = Vector(p1); p2 = Vector(p2)
    d = p2 - p1
    L = d.length
    mid = (p1 + p2) * 0.5
    bpy.ops.mesh.primitive_cylinder_add(vertices=seg, radius=rad, depth=L, location=mid)
    o = bpy.context.object
    o.name = name
    q = Vector((0,0,1)).rotation_difference(d.normalized())
    o.rotation_mode = 'QUATERNION'
    o.rotation_quaternion = q
    finish_obj(o, mat, bone, group)
    return o

def capsule(name, p1, p2, rad, mat, bone, group, seg=20):
    o = cyl(name, p1, p2, rad, mat, bone, group, seg)
    sphere(name+'_a', p1, (rad,rad,rad), mat, bone, group, seg=16, rings=12)
    sphere(name+'_b', p2, (rad,rad,rad), mat, bone, group, seg=16, rings=12)
    return o

def torus(name, loc, major, minor, mat, bone, group, scale=(1,1,1), rot=(0,0,0)):
    bpy.ops.mesh.primitive_torus_add(major_radius=major, minor_radius=minor, major_segments=28, minor_segments=10, location=loc, rotation=rot)
    o = bpy.context.object
    o.name = name
    o.scale = scale
    finish_obj(o, mat, bone, group)
    return o

def cone(name, loc, rad1, rad2, depth, mat, bone, group, rot=(0,0,0)):
    bpy.ops.mesh.primitive_cone_add(vertices=28, radius1=rad1, radius2=rad2, depth=depth, location=loc, rotation=rot)
    o = bpy.context.object
    o.name = name
    finish_obj(o, mat, bone, group)
    return o

# ---------------- BODY ----------------
sphere('head', (0, 0, 1.38), (0.175, 0.16, 0.17), M['skin'], 'Head', body_objs)
sphere('ear_l', (0.172, 0.01, 1.385), (0.04, 0.026, 0.052), M['skin'], 'Head', body_objs)
sphere('ear_r', (-0.172, 0.01, 1.385), (0.04, 0.026, 0.052), M['skin'], 'Head', body_objs)
for sx in (1, -1):
    tag = 'l' if sx > 0 else 'r'
    sphere('eye_white_'+tag, (sx*0.07, -0.146, 1.40), (0.043, 0.02, 0.046), M['eye_white'], 'Head', body_objs)
    sphere('iris_'+tag, (sx*0.07, -0.162, 1.40), (0.022, 0.012, 0.026), M['iris'], 'Head', body_objs)
    sphere('glint_'+tag, (sx*0.077, -0.172, 1.412), (0.006, 0.004, 0.006), M['eye_white'], 'Head', body_objs)
    sphere('brow_'+tag, (sx*0.072, -0.152, 1.455), (0.042, 0.013, 0.011), M['hair'], 'Head', body_objs, rot=(0, -sx*0.12, 0))
    sphere('blush_'+tag, (sx*0.108, -0.138, 1.335), (0.036, 0.009, 0.022), M['blush'], 'Head', body_objs, rot=(0, 0, sx*0.35))
sphere('nose', (0, -0.163, 1.362), (0.022, 0.028, 0.025), M['skin'], 'Head', body_objs)
sphere('mouth', (0, -0.153, 1.300), (0.042, 0.014, 0.016), M['mouth'], 'Head', body_objs)

# Neck and torso
cyl('neck', (0, 0, 1.17), (0, 0, 1.26), 0.055, M['skin'], 'Neck', body_objs)
sphere('hips_body', (0, 0, 0.77), (0.16, 0.11, 0.13), M['skin'], 'Hips', body_objs)
sphere('torso_body', (0, 0, 1.00), (0.17, 0.115, 0.205), M['skin'], 'Chest', body_objs)

# Arms (rest A-ish pose)
for sx in (1, -1):
    tag = 'L' if sx > 0 else 'R'
    sh = (sx*0.20, 0, 1.10)
    el = (sx*0.32, 0, 0.95)
    wr = (sx*0.37, 0, 0.80)
    hand = (sx*0.385, -0.012, 0.735)
    sphere('shoulder_'+tag, sh, (0.068, 0.068, 0.068), M['skin'], 'UpperArm.'+tag, body_objs)
    capsule('upper_arm_'+tag, sh, el, 0.046, M['skin'], 'UpperArm.'+tag, body_objs)
    sphere('elbow_'+tag, el, (0.045,0.045,0.045), M['skin'], 'UpperArm.'+tag, body_objs)
    capsule('lower_arm_'+tag, el, wr, 0.040, M['skin'], 'LowerArm.'+tag, body_objs)
    sphere('wrist_'+tag, wr, (0.040,0.040,0.040), M['skin'], 'LowerArm.'+tag, body_objs)
    sphere('hand_'+tag, hand, (0.052, 0.046, 0.064), M['skin'], 'Hand.'+tag, body_objs)

# Legs
for sx in (1, -1):
    tag = 'L' if sx > 0 else 'R'
    hip = (sx*0.095, 0, 0.70)
    knee = (sx*0.10, 0, 0.39)
    ank = (sx*0.10, 0, 0.10)
    sphere('hip_'+tag, hip, (0.07,0.07,0.07), M['skin'], 'Hips', body_objs)
    capsule('upper_leg_'+tag, hip, knee, 0.072, M['skin'], 'UpperLeg.'+tag, body_objs)
    sphere('knee_'+tag, knee, (0.062,0.062,0.062), M['skin'], 'LowerLeg.'+tag, body_objs)
    capsule('lower_leg_'+tag, knee, ank, 0.055, M['skin'], 'LowerLeg.'+tag, body_objs)
    sphere('foot_'+tag, (sx*0.10, -0.045, 0.045), (0.062, 0.125, 0.048), M['skin'], 'Foot.'+tag, body_objs)

# ---------------- CLOTHES ----------------
sphere('tunic_upper', (0, 0, 1.01), (0.20, 0.14, 0.205), M['cloth'], 'Chest', clothes_objs)
cone('tunic_skirt', (0, 0, 0.827), 0.215, 0.175, 0.25, M['cloth'], 'Spine', clothes_objs)
sphere('pants_seat', (0, 0.008, 0.735), (0.182, 0.128, 0.13), M['trousers'], 'Hips', clothes_objs)
for sx in (1, -1):
    tag = 'L' if sx > 0 else 'R'
    sh = (sx*0.20, 0, 1.10)
    el = (sx*0.32, 0, 0.95)
    # short sleeve
    mid = (sx*0.255, 0, 1.03)
    capsule('sleeve_'+tag, sh, mid, 0.063, M['cloth'], 'UpperArm.'+tag, clothes_objs)
    hip = (sx*0.095, 0, 0.70)
    knee = (sx*0.10, 0, 0.39)
    ank = (sx*0.10, 0, 0.12)
    capsule('trouser_upper_'+tag, hip, knee, 0.084, M['trousers'], 'UpperLeg.'+tag, clothes_objs)
    capsule('trouser_lower_'+tag, knee, ank, 0.068, M['trousers'], 'LowerLeg.'+tag, clothes_objs)
    torus('cuff_'+tag, (sx*0.10, 0, 0.16), 0.068, 0.019, M['trim'], 'LowerLeg.'+tag, clothes_objs)
    # boots
    cyl('boot_shaft_'+tag, (sx*0.10, 0, 0.09), (sx*0.10, 0, 0.23), 0.074, M['boots'], 'LowerLeg.'+tag, clothes_objs)
    sphere('boot_foot_'+tag, (sx*0.10, -0.055, 0.05), (0.076, 0.145, 0.055), M['boots'], 'Foot.'+tag, clothes_objs)
    sphere('boot_toe_'+tag, (sx*0.10, -0.15, 0.058), (0.064, 0.065, 0.046), M['trim'], 'Foot.'+tag, clothes_objs)

torus('collar', (0, 0, 1.155), 0.088, 0.026, M['trim'], 'Chest', clothes_objs, scale=(1, 0.82, 1))
torus('belt', (0, 0, 0.905), 0.185, 0.022, M['trim'], 'Spine', clothes_objs, scale=(1, 0.76, 1))
sphere('buckle', (0, -0.143, 0.905), (0.028, 0.012, 0.028), M['trim'], 'Spine', clothes_objs)
sphere('pendant', (0, -0.148, 1.105), (0.02, 0.01, 0.024), M['trim'], 'Chest', clothes_objs)

# ---------------- HAIR (small stand-ins for the region pieces) ----------------
hair_groups = {}
def hair_group(name):
    hair_groups[name] = []
    return hair_groups[name]

g = hair_group('creator_hair_base_short')
sphere('hb_short', (0, 0.018, 1.43), (0.19, 0.176, 0.148), M['hair'], 'Head', g)
g = hair_group('creator_hair_base_buzz')
sphere('hb_buzz', (0, 0.015, 1.428), (0.181, 0.166, 0.14), M['hair'], 'Head', g)
g = hair_group('creator_hair_front_fringe')
sphere('hf_fringe', (0.015, -0.118, 1.49), (0.158, 0.052, 0.072), M['hair'], 'Head', g, rot=(0, 0.08, 0.06))
g = hair_group('creator_hair_front_swept')
sphere('hf_swept', (0.04, -0.115, 1.497), (0.155, 0.05, 0.062), M['hair'], 'Head', g, rot=(0, 0.18, 0.18))
g = hair_group('creator_hair_top_quiff')
sphere('ht_quiff', (0, -0.035, 1.572), (0.10, 0.10, 0.055), M['hair'], 'Head', g)
g = hair_group('creator_hair_top_bun')
sphere('ht_bun', (0, 0.045, 1.59), (0.06, 0.06, 0.06), M['hair'], 'Head', g)
g = hair_group('creator_hair_sides_locks')
sphere('hs_lock_l', (0.166, -0.005, 1.38), (0.038, 0.075, 0.105), M['hair'], 'Head', g, rot=(0, 0.12, 0))
sphere('hs_lock_r', (-0.166, -0.005, 1.38), (0.038, 0.075, 0.105), M['hair'], 'Head', g, rot=(0, -0.12, 0))
g = hair_group('creator_hair_sides_braids')
capsule('hs_braid_l', (0.165, 0.01, 1.36), (0.172, -0.025, 1.17), 0.03, M['hair'], 'Head', g, seg=14)
capsule('hs_braid_r', (-0.165, 0.01, 1.36), (-0.172, -0.025, 1.17), 0.03, M['hair'], 'Head', g, seg=14)
g = hair_group('creator_hair_back_bob')
sphere('hback_bob', (0, 0.075, 1.36), (0.185, 0.11, 0.135), M['hair'], 'Head', g)
g = hair_group('creator_hair_back_long')
sphere('hback_long', (0, 0.095, 1.27), (0.16, 0.085, 0.22), M['hair'], 'Head', g)
g = hair_group('creator_hair_tied_ponytail')
capsule('htie_pony', (0, 0.115, 1.47), (0.025, 0.195, 1.23), 0.045, M['hair'], 'Head', g, seg=14)
g = hair_group('creator_hair_tied_twintails')
capsule('htie_twin_l', (0.15, 0.06, 1.47), (0.215, 0.11, 1.21), 0.038, M['hair'], 'Head', g, seg=14)
capsule('htie_twin_r', (-0.15, 0.06, 1.47), (-0.215, 0.11, 1.21), 0.038, M['hair'], 'Head', g, seg=14)

# ---------------- HAT ----------------
sphere('hat_dome', (0, 0.022, 1.50), (0.198, 0.186, 0.135), M['hat'], 'Head', hat_objs)
torus('hat_brim', (0, 0.022, 1.462), 0.192, 0.030, M['trim'], 'Head', hat_objs, scale=(1, 0.95, 1))
sphere('hat_pom', (0, 0.055, 1.62), (0.055, 0.055, 0.055), M['trim'], 'Head', hat_objs)

# ---------------- ARMATURE ----------------
arm_data = bpy.data.armatures.new('Rig')
arm = bpy.data.objects.new('Rig', arm_data)
bpy.context.collection.objects.link(arm)
bpy.context.view_layer.objects.active = arm
bpy.ops.object.mode_set(mode='EDIT')
eb = arm_data.edit_bones
def bone(name, head, tail, parent=None):
    b = eb.new(name)
    b.head = head
    b.tail = tail
    if parent:
        b.parent = eb[parent]
    return b
bone('Root', (0,0,0), (0,0,0.15))
bone('Hips', (0,0,0.68), (0,0,0.82), 'Root')
bone('Spine', (0,0,0.82), (0,0,1.02), 'Hips')
bone('Chest', (0,0,1.02), (0,0,1.18), 'Spine')
bone('Neck', (0,0,1.18), (0,0,1.26), 'Chest')
bone('Head', (0,0,1.26), (0,0,1.55), 'Neck')
for sx, tag in ((1,'L'), (-1,'R')):
    bone('UpperArm.'+tag, (sx*0.20,0,1.10), (sx*0.32,0,0.95), 'Chest')
    bone('LowerArm.'+tag, (sx*0.32,0,0.95), (sx*0.37,0,0.80), 'UpperArm.'+tag)
    bone('Hand.'+tag, (sx*0.37,0,0.80), (sx*0.385,0,0.72), 'LowerArm.'+tag)
    bone('UpperLeg.'+tag, (sx*0.095,0,0.70), (sx*0.10,0,0.39), 'Hips')
    bone('LowerLeg.'+tag, (sx*0.10,0,0.39), (sx*0.10,0,0.10), 'UpperLeg.'+tag)
    bone('Foot.'+tag, (sx*0.10,0,0.10), (sx*0.10,-0.15,0.04), 'LowerLeg.'+tag)
bpy.ops.object.mode_set(mode='OBJECT')

def join_group(objs, name):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    joined = bpy.context.object
    joined.name = name
    joined.data.name = name
    joined.parent = arm
    mod = joined.modifiers.new('Armature', 'ARMATURE')
    mod.object = arm
    return joined

body = join_group(body_objs, 'Body')
clothes = join_group(clothes_objs, 'Clothes')
hat = join_group(hat_objs, 'Hat')
hair_joined = {}
for hname, hobjs in hair_groups.items():
    hair_joined[hname] = join_group(hobjs, hname)

# ---------------- ACTIONS ----------------
arm.animation_data_create()
for pb in arm.pose.bones:
    pb.rotation_mode = 'XYZ'

def set_pose(frame, rots=None, locs=None):
    rots = rots or {}
    locs = locs or {}
    used = set(['Root','Hips','Spine','Chest','Neck','Head'] + ['UpperArm.L','UpperArm.R','LowerArm.L','LowerArm.R','Hand.L','Hand.R','UpperLeg.L','UpperLeg.R','LowerLeg.L','LowerLeg.R','Foot.L','Foot.R'])
    used |= set(rots.keys()) | set(locs.keys())
    for name in used:
        pb = arm.pose.bones[name]
        pb.rotation_euler = rots.get(name, (0.0, 0.0, 0.0))
        pb.location = locs.get(name, (0.0, 0.0, 0.0))
        pb.keyframe_insert('rotation_euler', frame=frame)
        pb.keyframe_insert('location', frame=frame)

# Idle: 30 frames, gentle breath/sway
act_idle = bpy.data.actions.new('Idle')
arm.animation_data.action = act_idle
set_pose(0, {})
set_pose(15, {
    'Root': (0, 0.0, 0),
    'Spine': (0, 0.02, 0.02),
    'Chest': (-0.025, 0.0, -0.025),
    'Head': (0.02, 0.0, 0.05),
    'UpperArm.L': (0.0, 0.0, 0.045),
    'UpperArm.R': (0.0, 0.0, -0.045),
    'LowerArm.L': (0.04, 0.0, 0.0),
    'LowerArm.R': (0.04, 0.0, 0.0),
}, {'Root': (0.0, 0.012, 0.0)})
set_pose(30, {})

# Walk: 30 frames, two steps, loop
act_walk = bpy.data.actions.new('Walk')
arm.animation_data.action = act_walk
cfgs = [
    (0,  {'UpperLeg.L': (0.55,0,0), 'UpperLeg.R': (-0.55,0,0), 'LowerLeg.L': (-0.18,0,0), 'LowerLeg.R': (-0.35,0,0),
          'UpperArm.L': (-0.45,0,0), 'UpperArm.R': (0.45,0,0), 'LowerArm.L': (0.35,0,0), 'LowerArm.R': (0.25,0,0),
          'Spine': (0.06,0,0), 'Head': (-0.04,0,0)}, {'Root': (0.0, 0.0, 0.0)}),
    (7,  {'UpperLeg.L': (0.1,0,0), 'UpperLeg.R': (-0.05,0,0), 'LowerLeg.L': (-0.1,0,0), 'LowerLeg.R': (-0.55,0,0),
          'UpperArm.L': (-0.1,0,0), 'UpperArm.R': (0.1,0,0), 'LowerArm.L': (0.32,0,0), 'LowerArm.R': (0.30,0,0),
          'Spine': (0.05,0,0), 'Head': (-0.03,0,0)}, {'Root': (0.0, 0.035, 0.0)}),
    (15, {'UpperLeg.L': (-0.55,0,0), 'UpperLeg.R': (0.55,0,0), 'LowerLeg.L': (-0.35,0,0), 'LowerLeg.R': (-0.18,0,0),
          'UpperArm.L': (0.45,0,0), 'UpperArm.R': (-0.45,0,0), 'LowerArm.L': (0.25,0,0), 'LowerArm.R': (0.35,0,0),
          'Spine': (0.06,0,0), 'Head': (-0.04,0,0)}, {'Root': (0.0, 0.0, 0.0)}),
    (22, {'UpperLeg.L': (-0.05,0,0), 'UpperLeg.R': (0.1,0,0), 'LowerLeg.L': (-0.55,0,0), 'LowerLeg.R': (-0.1,0,0),
          'UpperArm.L': (0.1,0,0), 'UpperArm.R': (-0.1,0,0), 'LowerArm.L': (0.30,0,0), 'LowerArm.R': (0.32,0,0),
          'Spine': (0.05,0,0), 'Head': (-0.03,0,0)}, {'Root': (0.0, 0.035, 0.0)}),
    (30, {'UpperLeg.L': (0.55,0,0), 'UpperLeg.R': (-0.55,0,0), 'LowerLeg.L': (-0.18,0,0), 'LowerLeg.R': (-0.35,0,0),
          'UpperArm.L': (-0.45,0,0), 'UpperArm.R': (0.45,0,0), 'LowerArm.L': (0.35,0,0), 'LowerArm.R': (0.25,0,0),
          'Spine': (0.06,0,0), 'Head': (-0.04,0,0)}, {'Root': (0.0, 0.0, 0.0)}),
]
for fr, rots, locs in cfgs:
    set_pose(fr, rots, locs)

# Ensure both actions get fake user
act_idle.use_fake_user = True
act_walk.use_fake_user = True

def export(objs, name, anims):
    bpy.ops.object.select_all(action='DESELECT')
    arm.select_set(True)
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = arm
    arm.animation_data.action = bpy.data.actions['Idle'] if anims else None
    bpy.ops.export_scene.gltf(
        filepath=os.path.join(OUT, name),
        export_format='GLB', use_selection=True, export_apply=False,
        export_animations=anims, export_animation_mode='ACTIONS',
        export_skins=True, export_yup=True, export_morph=False,
        export_cameras=False, export_lights=False, export_materials='EXPORT',
    )

export([body], 'creator_body.glb', True)
export([clothes], 'creator_clothes.glb', False)
export([hat], 'creator_hat.glb', False)
for hname, hobj in hair_joined.items():
    export([hobj], hname + '.glb', False)
print('DONE')
