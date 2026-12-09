# 강아지 FBX(Mixamo 리그)를 읽어 플레이어용 클립을 모두 담은 SK_Pup.fbx 로 내보낸다.
#  Run        : 원본 Mixamo 달리기(제자리, 20프레임 반복)
#  Idle       : 가만히 서서 숨쉬며 천천히 두리번(반복)
#  Jump       : 땅 점프 직후 한쪽 무릎을 올리고 두 팔을 번쩍 드는 동작(한 번, 끝 포즈 유지)
#  DoubleJump : 공중에서 몸을 웅크려 앞으로 한 바퀴 도는 동작(한 번)
#  Fall       : 떨어지는 동안 팔을 허우적대고 다리를 버둥거림(반복)
#  Land       : 착지 순간 쪼그렸다가 일어남(한 번)
#  Point      : 화살표를 놓는 동안 오른팔로 앞을 가리키며 초조하게 들썩임(반복)
# 팔 가중치 정리: 팔을 들어도 옆구리가 같이 올라가지 않게 몸통 쪽 팔 가중치를 Spine1 로 넘김
# 실행: blender -b --factory-startup --python build_pup.py -- <원본 fbx> <출력 fbx>
import bpy, sys, math
from mathutils import Matrix, Quaternion, Vector

argv = sys.argv[sys.argv.index("--") + 1:]
src, dst = argv[0], argv[1]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=src)
arm = [o for o in bpy.data.objects if o.type == 'ARMATURE'][0]
arm.name = "Armature"
sc = bpy.context.scene
vl = bpy.context.view_layer
P = arm.pose.bones
run = arm.animation_data.action
run.name = "Run"

# 아마추어 공간 축: X = 캐릭터 왼쪽, Y = 위, Z = 앞
X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
def B(n): return P["mixamorig:" + n] if "mixamorig:" + n in P else P[n]

# ---------- 팔 가중치 정리 ----------
# Meshy 자동 리그는 팔 뼈 가중치가 옆구리(조끼 옆면 앞뒤 전체, 허리까지)에 퍼져 있어, 팔을 들면 옆구리도 같이 끌려 올라감.
# 팔 뼈 줄기(Arm→ForeArm→Hand)에서 ARM_KEEP(m) 안쪽 정점만 팔 가중치를 유지하고,
# ARM_DROP 보다 먼 정점은 팔 가중치를 모두 Spine1 로 넘김. 그 사이는 부드럽게 나눔
from mathutils.geometry import intersect_point_line
ARM_KEEP, ARM_DROP = 0.09, 0.13
mesh_obj = [o for o in bpy.data.objects if o.type == 'MESH'][0]
to_arm = arm.matrix_world.inverted() @ mesh_obj.matrix_world
groups = {g.name: g for g in mesh_obj.vertex_groups}
spine = groups["mixamorig:Spine1"]
def arm_chain(side):
    b = arm.data.bones
    return [b[f"mixamorig:{side}Arm"].head_local, b[f"mixamorig:{side}ForeArm"].head_local,
            b[f"mixamorig:{side}Hand"].head_local, b[f"mixamorig:{side}Hand"].tail_local]
chains = {s: arm_chain(s) for s in ("Left", "Right")}
def chain_dist(p, pts):
    best = 1e9
    for a, b in zip(pts, pts[1:]):
        _, t = intersect_point_line(p, a, b)
        best = min(best, (p - a.lerp(b, min(max(t, 0.0), 1.0))).length)
    return best
moved = 0
for v in mesh_obj.data.vertices:
    p = to_arm @ v.co
    side = "Left" if p.x > 0 else "Right"
    names = (f"mixamorig:{side}Arm", f"mixamorig:{side}ForeArm", f"mixamorig:{side}Hand")
    t = min(max((chain_dist(p, chains[side]) - ARM_KEEP) / (ARM_DROP - ARM_KEEP), 0.0), 1.0)
    keep = 1 - t * t * (3 - 2 * t)
    if keep >= 1.0:
        continue
    freed = 0.0
    for g in v.groups:
        n = mesh_obj.vertex_groups[g.group].name
        if n in names and g.weight > 0:
            freed += g.weight * (1 - keep)
            groups[n].add([v.index], g.weight * keep, 'REPLACE')
    if freed > 0:
        spine.add([v.index], freed, 'ADD'); moved += 1
print("ARM WEIGHTS MOVED", moved)

# ---------- 포즈 도우미 ----------
def reset():
    for pb in P:
        pb.location = (0, 0, 0); pb.rotation_quaternion = Quaternion(); pb.scale = (1, 1, 1)
    vl.update()

def rot(name, axis, deg):
    # 본 머리를 중심으로 아마추어 공간 축 기준 회전. 부모부터 순서대로 불러야 자식이 따라옴
    pb = B(name); m = pb.matrix.copy(); h = m.translation.copy()
    pb.matrix = Matrix.Translation(h) @ Matrix.Rotation(math.radians(deg), 4, axis) @ Matrix.Translation(-h) @ m
    vl.update()

def move(name, offset):
    pb = B(name); pb.matrix = Matrix.Translation(Vector(offset)) @ pb.matrix; vl.update()

def key(f):
    for pb in P:
        pb.keyframe_insert("location", frame=f); pb.keyframe_insert("rotation_quaternion", frame=f)

def ease(t): return t * t * (3 - 2 * t)
def lerp(a, b, t): return a + (b - a) * t

def legs(l_thigh, l_knee, r_thigh, r_knee):
    # 허벅지: 음수면 무릎이 앞으로 올라감. 무릎: 양수면 정강이가 뒤로 접힘
    rot("LeftUpLeg", X, l_thigh); rot("LeftLeg", X, l_knee)
    rot("RightUpLeg", X, r_thigh); rot("RightLeg", X, r_knee)

def arms(l_up, r_up, l_fwd=0, r_fwd=0, l_elbow=0, r_elbow=0):
    # *_up: 양수면 팔을 옆으로 들어 올림. *_fwd: 양수면 팔을 앞으로 뻗음. *_elbow: 양수면 팔꿈치를 굽힘
    rot("LeftArm", Z, l_up); rot("LeftArm", Y, -l_fwd); rot("LeftForeArm", Z, l_elbow)
    rot("RightArm", Z, -r_up); rot("RightArm", Y, r_fwd); rot("RightForeArm", Z, -r_elbow)

def new_action(name):
    a = bpy.data.actions.new(name); arm.animation_data.action = a; return a

actions = [run]

# ---------- Idle: 제자리에 가만히 서서 숨쉬며 천천히 두리번(반복, 2초) ----------
idle = new_action("Idle"); actions.append(idle)
IDLE_LEN = 60
for i in range(IDLE_LEN + 1):
    a = 2 * math.pi * i / IDLE_LEN
    reset()
    move("Hips", (0, 0.006 * math.sin(2 * a), 0))      # 숨쉴 때 몸이 아주 살짝 오르내림
    rot("Spine1", X, 1.5 * math.sin(2 * a))
    arms(-8, -8)                                         # 팔을 몸 쪽으로 살짝 붙임
    rot("Head", Y, 15 * math.sin(a))                     # 불안하게 좌우를 봄
    key(i + 1)

# ---------- Jump: 한 번, 0.4초 ----------
jump = new_action("Jump"); actions.append(jump)
for i in range(13):
    t = ease(min(i / 8, 1.0))
    reset()
    rot("Hips", X, lerp(0, -8, t))                         # 살짝 뒤로 젖힘(위로 솟는 느낌)
    rot("Spine1", X, lerp(0, -6, t))
    legs(lerp(0, -70, t), lerp(0, 85, t), lerp(0, 15, t), lerp(0, 25, t))   # 왼무릎 올리고 오른발은 뒤로 뻗음
    arms(lerp(0, 95, t), lerp(0, 95, t), 0, 0, lerp(0, 20, t), lerp(0, 20, t))  # 두 팔 번쩍
    rot("Head", X, lerp(0, -10, t))
    key(i + 1)

# ---------- DoubleJump: 한 번, 0.5초 앞구르기 ----------
djump = new_action("DoubleJump"); actions.append(djump)
DJ = 15
for i in range(DJ + 1):
    t = i / DJ; tuck = math.sin(math.pi * t)           # 가운데서 가장 웅크림
    reset()
    rot("Hips", X, 360 * ease(t))                       # 앞으로 한 바퀴
    rot("Spine", X, 25 * tuck); rot("Spine1", X, 15 * tuck)
    legs(-95 * tuck, 120 * tuck, -95 * tuck, 120 * tuck)
    arms(lerp(95, 40, tuck), lerp(95, 40, tuck), 60 * tuck, 60 * tuck, 70 * tuck, 70 * tuck)
    rot("Head", X, 20 * tuck)
    key(i + 1)

# ---------- Fall: 반복, 0.53초 ----------
fall = new_action("Fall"); actions.append(fall)
FL = 16
for i in range(FL + 1):
    a = 2 * math.pi * i / FL
    reset()
    rot("Hips", X, -6)
    rot("Spine1", X, -4 + 3 * math.sin(2 * a))
    legs(-30 + 35 * math.sin(a), 45 + 30 * math.sin(a + 1.2), -30 - 35 * math.sin(a), 45 - 30 * math.sin(a + 1.2))  # 버둥버둥
    arms(110 + 25 * math.sin(a), 110 - 25 * math.sin(a), 20 * math.cos(a), -20 * math.cos(a), 25, 25)              # 허우적
    rot("Head", X, -15 + 5 * math.sin(2 * a))
    key(i + 1)

# ---------- Land: 한 번, 0.3초 ----------
land = new_action("Land"); actions.append(land)
LD = 9
for i in range(LD + 1):
    t = i / LD
    s = math.sin(math.pi * min(t / 0.35, 1.0) * 0.5) if t < 0.35 else 1 - ease((t - 0.35) / 0.65)   # 빠르게 눌렸다가 천천히 펴짐
    if t < 0.35: s = ease(t / 0.35)
    reset()
    move("Hips", (0, -0.12 * s, 0))
    rot("Hips", X, 12 * s); rot("Spine1", X, 8 * s)
    legs(-45 * s, 80 * s, -45 * s, 80 * s)
    arms(lerp(60, 0, t), lerp(60, 0, t), 25 * s, 25 * s, 30 * s, 30 * s)
    rot("Head", X, -8 * s)
    key(i + 1)

# ---------- Point: 반복, 1초 ----------
point = new_action("Point"); actions.append(point)
PT = 30
for i in range(PT + 1):
    a = 2 * math.pi * i / PT
    reset()
    move("Hips", (0, 0.015 * math.sin(2 * a), 0))      # 초조하게 들썩
    rot("Spine1", X, 6)
    rot("Spine1", Y, -10)                               # 가리키는 쪽으로 몸을 살짝 틈
    arms(10, 75, 60, 80, 90, 0)                          # 오른팔을 어깨높이로 들어 앞으로 쭉, 왼손은 가슴 앞
    rot("RightArm", Z, 4 * math.sin(2 * a))
    rot("Head", Y, -8); rot("Head", X, 6 * math.sin(a))
    key(i + 1)

# ---------- 내보내기: 액션마다 NLA 트랙 하나. 스트립 이름이 FBX 애니메이션 스택 이름이 됨 ----------
ad = arm.animation_data
ad.action = None
for act in actions:
    tr = ad.nla_tracks.new(); tr.name = act.name
    st = tr.strips.new(act.name, int(act.frame_range[0]), act); st.name = act.name
bpy.ops.object.select_all(action='SELECT')
bpy.ops.export_scene.fbx(filepath=dst, use_selection=False, add_leaf_bones=False,
    bake_anim=True, bake_anim_use_nla_strips=True, bake_anim_use_all_actions=False,
    bake_anim_force_startend_keying=True, bake_anim_simplify_factor=0.0,
    path_mode='COPY', embed_textures=True, armature_nodetype='NULL')
print("EXPORTED", dst, [(a.name, a.frame_range[:]) for a in actions])
