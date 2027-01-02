import bpy
import math
import os
from mathutils import Vector, Quaternion, Euler

OUT_DIR = r"C:\Temp\opencode\chair_enemy"
os.makedirs(OUT_DIR, exist_ok=True)
FPS = 30

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.fps = FPS
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1.0

def L(v):
    # centimeters -> meters
    return Vector((v[0] / 100.0, v[1] / 100.0, v[2] / 100.0))

# ---------------------------------------------------------------- materials
def make_mat(name, color):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    if bsdf:
        bsdf.inputs["Base Color"].default_value = (*color, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.65
    return m

mat_primary = make_mat("Primary", (0.24, 0.28, 0.30))
mat_secondary = make_mat("Secondary", (0.06, 0.07, 0.08))

# ---------------------------------------------------------------- mesh parts
parts = []

def add_box(name, center_cm, size_cm, mat, bone):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=L(center_cm))
    obj = bpy.context.object
    obj.name = name
    obj.scale = (size_cm[0] / 100.0, size_cm[1] / 100.0, size_cm[2] / 100.0)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    obj.data.materials.append(mat)
    vg = obj.vertex_groups.new(name=bone)
    vg.add(list(range(len(obj.data.vertices))), 1.0, 'REPLACE')
    parts.append(obj)
    return obj

def add_cyl(name, center_cm, radius_cm, height_cm, mat, bone, verts=12):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=radius_cm / 100.0, depth=height_cm / 100.0, location=L(center_cm))
    obj = bpy.context.object
    obj.name = name
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    obj.data.materials.append(mat)
    vg = obj.vertex_groups.new(name=bone)
    vg.add(list(range(len(obj.data.vertices))), 1.0, 'REPLACE')
    parts.append(obj)
    return obj

# Dimensions copied from build_office_assets.py (SM_OfficeChair):
# seat 46x46x5 at z=46; back 4x44x42 at (-21.5, 0, 72); frame 38x38x2 at z=42.5;
# 4 legs r=1.8 h=41.5 at (+-18, +-18, 20.75). H-braces are omitted so the legs can swing freely.
add_box("Seat", (0, 0, 46), (46, 46, 5), mat_primary, "Body")
add_box("Back", (-21.5, 0, 72), (4, 44, 42), mat_primary, "Back")
add_box("Frame", (0, 0, 42.5), (38, 38, 2), mat_secondary, "Body")
add_cyl("LegFL", (18, 18, 20.75), 1.8, 41.5, mat_secondary, "LegFL")
add_cyl("LegFR", (18, -18, 20.75), 1.8, 41.5, mat_secondary, "LegFR")
add_cyl("LegBL", (-18, 18, 20.75), 1.8, 41.5, mat_secondary, "LegBL")
add_cyl("LegBR", (-18, -18, 20.75), 1.8, 41.5, mat_secondary, "LegBR")

# join all mesh parts into one object, origin at world (0,0,0)
bpy.ops.object.select_all(action='DESELECT')
for p in parts:
    p.select_set(True)
bpy.context.view_layer.objects.active = parts[0]
bpy.ops.object.join()
mesh_obj = bpy.context.object
mesh_obj.name = "SK_OfficeChairEnemy"
mesh_obj.data.name = "SK_OfficeChairEnemy"

# ---------------------------------------------------------------- armature
bpy.ops.object.armature_add(enter_editmode=True, location=(0, 0, 0))
arm_obj = bpy.context.object
arm_obj.name = "Armature"
arm = arm_obj.data
arm.name = "ChairRig"
for eb in list(arm.edit_bones):
    arm.edit_bones.remove(eb)

def add_bone(name, head_cm, tail_cm, parent=None):
    eb = arm.edit_bones.new(name)
    eb.head = L(head_cm)
    eb.tail = L(tail_cm)
    eb.roll = 0.0
    if parent:
        eb.parent = arm.edit_bones[parent]
        eb.use_connect = False
    return eb

add_bone("Root", (0, 0, 0), (0, 0, 10))
add_bone("Body", (0, 0, 43), (0, 0, 58), "Root")
add_bone("Back", (-21.5, 0, 51), (-21.5, 0, 93), "Body")
add_bone("LegFL", (18, 18, 41.5), (18, 18, 0), "Body")
add_bone("LegFR", (18, -18, 41.5), (18, -18, 0), "Body")
add_bone("LegBL", (-18, 18, 41.5), (-18, 18, 0), "Body")
add_bone("LegBR", (-18, -18, 41.5), (-18, -18, 0), "Body")
bpy.ops.object.mode_set(mode='OBJECT')
arm_obj.show_in_front = True

mesh_obj.parent = arm_obj
mod = mesh_obj.modifiers.new("Armature", 'ARMATURE')
mod.object = arm_obj
mod.use_vertex_groups = True

# ---------------------------------------------------------------- pose helpers
BONE_NAMES = ["Root", "Body", "Back", "LegFL", "LegFR", "LegBL", "LegBR"]
bpy.context.view_layer.objects.active = arm_obj
bpy.ops.object.mode_set(mode='POSE')
for pb in arm_obj.pose.bones:
    pb.rotation_mode = 'QUATERNION'

REST_Q = {pb.name: pb.bone.matrix_local.to_quaternion() for pb in arm_obj.pose.bones}

def world_quat_to_local(pb, q_world):
    rq = REST_Q[pb.name]
    return rq.inverted() @ q_world @ rq

def world_offset_to_local(pb, off):
    rq = REST_Q[pb.name]
    return rq.inverted() @ Vector(off)

def reset_pose():
    for pb in arm_obj.pose.bones:
        pb.rotation_quaternion = Quaternion((1, 0, 0, 0))
        pb.location = (0, 0, 0)
        pb.scale = (1, 1, 1)

def key_pose(frame, pose):
    """pose: dict bone -> {'rot': (rx,ry,rz) degrees world/armature space, 'loc': (x,y,z) meters world}"""
    for name in BONE_NAMES:
        pb = arm_obj.pose.bones[name]
        p = pose.get(name, {})
        rot = p.get('rot', (0, 0, 0))
        qw = Euler((math.radians(rot[0]), math.radians(rot[1]), math.radians(rot[2])), 'XYZ').to_quaternion()
        pb.rotation_quaternion = world_quat_to_local(pb, qw)
        loc = p.get('loc', (0, 0, 0))
        pb.location = world_offset_to_local(pb, loc)
        pb.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        pb.keyframe_insert(data_path="location", frame=frame)

def make_action(name, keys):
    if arm_obj.animation_data is None:
        arm_obj.animation_data_create()
    act = bpy.data.actions.new(name)
    act.use_fake_user = True
    arm_obj.animation_data.action = act
    # Blender 4.4+/5.x slotted actions: bind a slot for the armature object
    try:
        if hasattr(arm_obj.animation_data, "action_slot") and len(act.slots) == 0:
            slot = act.slots.new(id_type='OBJECT', name=arm_obj.name)
            arm_obj.animation_data.action_slot = slot
    except Exception as e:
        print("slot note:", e)
    for frame, pose in keys:
        key_pose(frame, pose)
    # linear-ish clean interpolation
    try:
        for layer in act.layers:
            for strip in layer.strips:
                for bag in strip.channelbags:
                    for fc in bag.fcurves:
                        for kp in fc.keyframe_points:
                            kp.interpolation = 'BEZIER'
                            kp.handle_left_type = 'AUTO_CLAMPED'
                            kp.handle_right_type = 'AUTO_CLAMPED'
    except Exception as e:
        print("interp note:", e)
    print("action", name, "range", tuple(act.frame_range))
    return act

# ---------------------------------------------------------------- animations
# Idle: 2s loop, subtle sway/bob/back rocking, feet planted
make_action("Chair_Idle", [
    (0,  {}),
    (15, {"Root": {"loc": (0, 0, 0.008)}, "Body": {"rot": (1.5, 2.0, 2.0)}, "Back": {"rot": (0, -4, 0)},
          "LegFL": {"rot": (0, -2, 0)}, "LegBR": {"rot": (0, 2, 0)}}),
    (30, {"Root": {"loc": (0, 0, 0.002)}, "Body": {"rot": (0, 0, 0)}, "Back": {"rot": (0, 0, 0)}}),
    (45, {"Root": {"loc": (0, 0, 0.007)}, "Body": {"rot": (-1.5, -1.5, -2.0)}, "Back": {"rot": (0, 3, 0)},
          "LegFR": {"rot": (0, -2, 0)}, "LegBL": {"rot": (0, 2, 0)}}),
    (60, {}),
])

# Hop: 0.8s loop, squash/release hop with tucked legs
make_action("Chair_Hop", [
    (0,  {}),
    (4,  {"Root": {"loc": (0, 0, 0.0)}, "Body": {"rot": (0, 8, 0)},
          "LegFL": {"rot": (0, -18, 0)}, "LegFR": {"rot": (0, -18, 0)},
          "LegBL": {"rot": (0, 18, 0)}, "LegBR": {"rot": (0, 18, 0)}}),
    (9,  {"Root": {"loc": (0, 0, 0.07)}, "Body": {"rot": (0, 10, 4)}, "Back": {"rot": (0, -6, 0)},
          "LegFL": {"rot": (0, -45, 0)}, "LegFR": {"rot": (0, -40, 0)},
          "LegBL": {"rot": (0, 35, 0)}, "LegBR": {"rot": (0, 40, 0)}}),
    (14, {"Root": {"loc": (0, 0, 0.10)}, "Body": {"rot": (0, 5, -2)}, "Back": {"rot": (0, 4, 0)},
          "LegFL": {"rot": (0, -30, 0)}, "LegFR": {"rot": (0, -35, 0)},
          "LegBL": {"rot": (0, 25, 0)}, "LegBR": {"rot": (0, 20, 0)}}),
    (19, {"Root": {"loc": (0, 0, 0.03)}, "Body": {"rot": (0, -4, 0)},
          "LegFL": {"rot": (0, -10, 0)}, "LegFR": {"rot": (0, -10, 0)},
          "LegBL": {"rot": (0, 8, 0)}, "LegBR": {"rot": (0, 8, 0)}}),
    (24, {}),
])

# Kick: 1s one-shot, lean back then double front-leg kick forward
make_action("Chair_Kick", [
    (0,  {}),
    (6,  {"Root": {"loc": (-0.04, 0, 0.015)}, "Body": {"rot": (0, -12, 0)}, "Back": {"rot": (0, -6, 0)},
          "LegFL": {"rot": (0, -55, 0)}, "LegFR": {"rot": (0, -55, 0)},
          "LegBL": {"rot": (0, 5, 0)}, "LegBR": {"rot": (0, 5, 0)}}),
    (10, {"Root": {"loc": (0.10, 0, 0.035)}, "Body": {"rot": (0, 18, 0)}, "Back": {"rot": (0, -10, 0)},
          "LegFL": {"rot": (0, -95, 0)}, "LegFR": {"rot": (0, -95, 0)},
          "LegBL": {"rot": (0, 15, 0)}, "LegBR": {"rot": (0, 15, 0)}}),
    (14, {"Root": {"loc": (0.08, 0, 0.02)}, "Body": {"rot": (0, 14, 0)}, "Back": {"rot": (0, -6, 0)},
          "LegFL": {"rot": (0, -82, 0)}, "LegFR": {"rot": (0, -82, 0)},
          "LegBL": {"rot": (0, 10, 0)}, "LegBR": {"rot": (0, 10, 0)}}),
    (22, {"Root": {"loc": (0.02, 0, 0.005)}, "Body": {"rot": (0, 3, 0)},
          "LegFL": {"rot": (0, -15, 0)}, "LegFR": {"rot": (0, -15, 0)},
          "LegBL": {"rot": (0, 2, 0)}, "LegBR": {"rot": (0, 2, 0)}}),
    (30, {}),
])

# Bash: 1.2s one-shot, wind-up then whole body + backrest slam forward
make_action("Chair_Bash", [
    (0,  {}),
    (8,  {"Root": {"loc": (-0.05, 0, 0.02)}, "Body": {"rot": (0, -15, 0)}, "Back": {"rot": (0, -20, 0)},
          "LegFL": {"rot": (0, -10, 0)}, "LegFR": {"rot": (0, -10, 0)},
          "LegBL": {"rot": (0, 8, 0)}, "LegBR": {"rot": (0, 8, 0)}}),
    (14, {"Root": {"loc": (0.12, 0, 0.03)}, "Body": {"rot": (0, 25, 0)}, "Back": {"rot": (0, 45, 0)},
          "LegFL": {"rot": (0, -12, 0)}, "LegFR": {"rot": (0, -12, 0)},
          "LegBL": {"rot": (0, 15, 0)}, "LegBR": {"rot": (0, 15, 0)}}),
    (18, {"Root": {"loc": (0.10, 0, 0.015)}, "Body": {"rot": (0, 20, 0)}, "Back": {"rot": (0, 40, 0)},
          "LegFL": {"rot": (0, -8, 0)}, "LegFR": {"rot": (0, -8, 0)},
          "LegBL": {"rot": (0, 12, 0)}, "LegBR": {"rot": (0, 12, 0)}}),
    (27, {"Root": {"loc": (0.02, 0, 0.005)}, "Body": {"rot": (0, 4, 0)}, "Back": {"rot": (0, 8, 0)},
          "LegFL": {"rot": (0, -2, 0)}, "LegFR": {"rot": (0, -2, 0)},
          "LegBL": {"rot": (0, 2, 0)}, "LegBR": {"rot": (0, 2, 0)}}),
    (36, {}),
])

bpy.ops.object.mode_set(mode='OBJECT')
reset_pose()
arm_obj.animation_data.action = None
scene.frame_start = 0
scene.frame_end = 60

# ---------------------------------------------------------------- export FBX
bpy.ops.object.select_all(action='DESELECT')
mesh_obj.select_set(True)
arm_obj.select_set(True)
bpy.context.view_layer.objects.active = arm_obj

fbx_path = os.path.join(OUT_DIR, "SK_OfficeChairEnemy.fbx")
bpy.ops.export_scene.fbx(
    filepath=fbx_path,
    use_selection=True,
    object_types={'ARMATURE', 'MESH'},
    apply_unit_scale=True,
    apply_scale_options='FBX_SCALE_UNITS',
    global_scale=1.0,
    axis_forward='-Z',
    axis_up='Y',
    add_leaf_bones=False,
    use_armature_deform_only=False,
    bake_anim=True,
    bake_anim_use_all_actions=True,
    bake_anim_use_nla_strips=False,
    bake_anim_use_all_bones=True,
    bake_anim_force_startend_keying=True,
    bake_anim_step=1.0,
    bake_anim_simplify_factor=0.0,
    use_mesh_modifiers=True,
    path_mode='COPY',
    embed_textures=False,
)
print("EXPORTED", fbx_path, os.path.getsize(fbx_path))
print("ACTIONS", [(a.name, tuple(a.frame_range)) for a in bpy.data.actions])

# Also save a .blend for reference
blend_path = os.path.join(OUT_DIR, "ChairEnemy.blend")
bpy.ops.wm.save_as_mainfile(filepath=blend_path)
print("BLEND", blend_path)
