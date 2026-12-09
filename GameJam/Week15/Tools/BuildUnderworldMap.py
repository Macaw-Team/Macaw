"""
Fab 데모 장면(Platformer_8_Underworld.fbx)의 배치를 Macaw 맵으로 옮깁니다.

메시는 Content/One_file_assets 에 One_file_assets.fbx 를 "Combine Meshes 끔"으로 임포트한 것을 씁니다.
Macaw FBX 임포터는 노드의 전역 변환을 정점에 구워 넣으므로, 임포트된 메시 정점은

    v_asset = P * G_onefile * v_local          (P: FBX Y-up -> Macaw Z-up, Y/Z 교환)

입니다. 데모 장면의 같은 메시 인스턴스가 놓일 위치는 P * G_demo * v_local 이므로 액터 변환은

    A = P * G_demo * inverse(G_onefile) * P

이고, 이를 위치·회전(Pitch/Yaw/Roll)·크기로 분해해 AStaticMeshActor 로 씁니다.

사용법:  python -I Tools/BuildUnderworldMap.py      (Week15 폴더에서 실행)
"""

import json
import math
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from FbxSceneReader import scene_models  # noqa: E402
import BuildCrowdEscapeMap as Common  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
CONTENT = ROOT / "Content"
SOURCE = ROOT / "SourceArt" / "Underworld"
MESH_DIR = "One_file_assets"
OUT_MAP = CONTENT / "Maps" / "Underworld.masset"

# 볼록 외곽 충돌이 길을 막거나 의미 없는 장식은 충돌을 끕니다
NO_COLLISION = re.compile(r"^(arch|passage|chain|hook|fire|hieroglyph|coin|ring|star|key|heart|diamond|crown|apple|"
                          r"berries|bomb|dynamite|gate|pillar_cap|obstacle_1_|obstacle_5_|chest_gold|chest_lid|"
                          r"state_warlock_circle)")


# --------------------------------------------------------------------------- #
# 4x4 행렬 (열 벡터 규약, 리스트의 리스트)
# --------------------------------------------------------------------------- #

def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def translation(t):
    return [[1, 0, 0, t[0]], [0, 1, 0, t[1]], [0, 0, 1, t[2]], [0, 0, 0, 1]]


def scaling(s):
    return [[s[0], 0, 0, 0], [0, s[1], 0, 0], [0, 0, s[2], 0], [0, 0, 0, 1]]


def rot_x(d):
    c, s = math.cos(math.radians(d)), math.sin(math.radians(d))
    return [[1, 0, 0, 0], [0, c, -s, 0], [0, s, c, 0], [0, 0, 0, 1]]


def rot_y(d):
    c, s = math.cos(math.radians(d)), math.sin(math.radians(d))
    return [[c, 0, s, 0], [0, 1, 0, 0], [-s, 0, c, 0], [0, 0, 0, 1]]


def rot_z(d):
    c, s = math.cos(math.radians(d)), math.sin(math.radians(d))
    return [[c, -s, 0, 0], [s, c, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]


def inverse_affine(m):
    """회전·크기·이동만 있는 아핀 행렬의 역행렬 (3x3 부분은 일반 역행렬)."""
    a = [row[:3] for row in m[:3]]
    det = (a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1])
           - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0])
           + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]))
    inv = [[(a[(j + 1) % 3][(i + 1) % 3] * a[(j + 2) % 3][(i + 2) % 3]
             - a[(j + 1) % 3][(i + 2) % 3] * a[(j + 2) % 3][(i + 1) % 3]) / det for j in range(3)] for i in range(3)]
    t = [m[0][3], m[1][3], m[2][3]]
    it = [-sum(inv[i][k] * t[k] for k in range(3)) for i in range(3)]
    return [inv[0] + [it[0]], inv[1] + [it[1]], inv[2] + [it[2]], [0, 0, 0, 1]]


P = [[1, 0, 0, 0], [0, 0, 1, 0], [0, 1, 0, 0], [0, 0, 0, 1]]  # Y <-> Z


def local_matrix(m):
    # FBX eEulerXYZ: X 를 먼저 돌리고 Y, Z 순서 -> Rz * Ry * Rx
    r = mat_mul(rot_z(m["R"][2]), mat_mul(rot_y(m["R"][1]), rot_x(m["R"][0])))
    return mat_mul(translation(m["T"]), mat_mul(r, scaling(m["S"])))


def global_matrices(models):
    by_id = {m["id"]: m for m in models}
    cache = {}

    def get(uid):
        if uid not in cache:
            m = by_id[uid]
            parent = m["parent"]
            g = local_matrix(m)
            if parent in by_id:
                g = mat_mul(get(parent), g)
            cache[uid] = g
        return cache[uid]

    return {m["id"]: get(m["id"]) for m in models}


def decompose(a):
    """Macaw(언리얼과 같은) 규약으로 분해: R = Rz(yaw) * Ry(-pitch) * Rx(-roll), 행렬 = T * R * S."""
    t = (a[0][3], a[1][3], a[2][3])
    cols = [[a[r][c] for r in range(3)] for c in range(3)]
    s = [math.sqrt(sum(v * v for v in col)) for col in cols]
    r = [[cols[c][row] / s[c] for c in range(3)] for row in range(3)]
    det = (r[0][0] * (r[1][1] * r[2][2] - r[1][2] * r[2][1]) - r[0][1] * (r[1][0] * r[2][2] - r[1][2] * r[2][0])
           + r[0][2] * (r[1][0] * r[2][1] - r[1][1] * r[2][0]))
    if det < 0:  # 반사가 섞인 경우 X 크기를 음수로 돌려 회전을 바르게 만듭니다
        s[0] = -s[0]
        for row in range(3):
            r[row][0] = -r[row][0]
    pitch = math.degrees(math.asin(max(-1.0, min(1.0, r[2][0]))))
    yaw = math.degrees(math.atan2(r[1][0], r[0][0]))
    roll = -math.degrees(math.atan2(r[2][1], r[2][2]))
    return t, (pitch, yaw, roll), tuple(s)


def asset_name_for(node_name, assets):
    """데모 노드 이름(platform_003.012 등)을 임포트된 메시 이름으로 바꿉니다."""
    name = node_name
    while True:
        if name in assets:
            return name
        stripped = re.sub(r"\.\d+$", "", name)
        if stripped == name:
            return None
        name = stripped


def main():
    _, _, onefile = scene_models(SOURCE / "One_file_assets.fbx")
    _, _, demo = scene_models(SOURCE / "Platformer_8_Underworld.fbx")

    onefile_globals = global_matrices(onefile)
    asset_global = {m["name"]: onefile_globals[m["id"]] for m in onefile}
    available = {p.stem for p in (CONTENT / MESH_DIR).glob("*.masset")}
    asset_global = {k: v for k, v in asset_global.items() if k in available}

    demo_globals = global_matrices(demo)
    actors, skipped, tilted = [], {}, 0
    walk_points = []

    for m in demo:
        asset = asset_name_for(m["name"], asset_global)
        if asset is None:
            skipped[m["name"]] = skipped.get(m["name"], 0) + 1
            continue
        a = mat_mul(P, mat_mul(demo_globals[m["id"]], mat_mul(inverse_affine(asset_global[asset]), P)))
        t, rot, s = decompose(a)
        if abs(rot[0]) > 0.5 or abs(rot[2]) > 0.5:
            tilted += 1
        collision = NO_COLLISION.match(asset) is None
        actors.append(Common.static_mesh_actor(m["name"], t, rot, s, mesh_path=f"{MESH_DIR}/{asset}.masset",
                                               collision=collision))
        if asset.startswith(("platform_", "circle_001", "ruins_road")):
            walk_points.append((asset, t))

    # 템플릿 맵의 카메라·캐릭터·조명을 가져와 시작 지점으로 옮깁니다
    template = Common.read_asset_json(Common.TEMPLATE_MAP)
    world = template["World"]
    keep = [a for a in world["PersistentLevel"]["Actors"]
            if a["Class"] in ("ACameraActor", "ASkeletalMeshActor", "ADirectionalLightActor", "AAmbientLightActor")]
    remapped, _ = Common.remap_ids({"World": {"ActiveCamera": world["ActiveCamera"], "InputTarget": world["InputTarget"]},
                                    "Actors": keep})
    keep = remapped["Actors"]

    start = START_OVERRIDE or pick_start(walk_points)
    for actor in keep:
        if actor["Class"] in ("ASkeletalMeshActor", "ACameraActor"):
            Common.offset_actor(actor, (start[0] + 9.0, start[1] + 5.0, start[2]))
        elif actor["Class"] == "ADirectionalLightActor":
            light = actor["Components"][0]
            light["ShadowDistance"] = 160
            light["Transform"]["Location"] = {"X": start[0], "Y": start[1], "Z": start[2] + 30}
        elif actor["Class"] == "AAmbientLightActor":
            amb = actor["Components"][0]
            amb["Intensity"] = 0.55
            amb["LightColor"] = {"X": 0.55, "Y": 0.85, "Z": 0.9, "W": 1}

    level = {
        "Version": template.get("Version", 1),
        "World": {
            "Class": "UWorld", "Id": Common.new_id(), "Name": "Underworld",
            "PersistentLevel": {"Class": "ULevel", "Id": Common.new_id(), "Name": "PersistentLevel",
                                "Actors": keep + actors},
            "ActiveCamera": remapped["World"]["ActiveCamera"],
            "InputTarget": remapped["World"]["InputTarget"],
        },
    }
    Common.write_asset_json(OUT_MAP, level)
    print(f"Wrote {OUT_MAP.relative_to(ROOT)}: {len(actors)} meshes, tilted {tilted}, start {tuple(round(v, 1) for v in start)}")
    if skipped:
        print("Skipped (no imported mesh):", skipped)


# 시작 위치 (x, y, 바닥 높이). 데모에는 같은 구조의 스테이지가 X 방향으로 3개 있고, 각 스테이지는 +Y 끝의
# 원형 착지대(circle_001)에서 시작합니다. 첫 스테이지 착지대 = (-812.9, 19.0, 5.28). None 이면 X 가 가장 작은 발판입니다.
START_OVERRIDE = (-812.9, 19.0, 5.28)


def pick_start(walk_points):
    asset, t = min(walk_points, key=lambda p: p[1][0])
    return t


if __name__ == "__main__":
    sys.exit(main())
