"""
CrowdEscape 맵 생성기.

5 m 격자 위에 Fab 고대 유적 키트(Separate_assets_fbx)로 레벨을 조립해
Content/Maps/CrowdEscape.masset 을 만듭니다.

구성 (스케치 기준, +X 가 위쪽 진행 방향)
    지하 Start(-5 m) -> 계단 -> 지상 광장(0 m) -+-> 모집 건물(0 m, 오른쪽 갈림길)
                                               +-> 계단 -> 퍼즐 구역 PZ(5 m) -> 계단 -> 꼭대기(10 m) -> Exit

보이는 유적 메시는 충돌을 끄고, 바닥/경사/벽 충돌은 게임 중 숨는 큐브로 따로 둡니다.
(임포트한 메시는 볼록 충돌이 없어서 바운딩 박스 하나로 충돌하기 때문입니다.)

사용법:  python -I Tools/BuildCrowdEscapeMap.py      (Week15 폴더에서 실행)
"""

import json
import math
import struct
import sys
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CONTENT = ROOT / "Content"
TEMPLATE_MAP = CONTENT / "Maps" / "Main.masset"
OUT_MAP = CONTENT / "Maps" / "CrowdEscape.masset"

CELL = 5.0  # 격자 한 칸 (m). 키트의 platform_003 이 5 x 5 m 입니다.
KIT = "Separate_assets_fbx"

# 키트 메시의 높이 (바운딩 박스에서 읽은 값)
PLATFORM_003_TOP = 2.48   # 5 x 5 발판, 바닥 z=0 ~ 윗면 2.48
STAIRS_001_LEN = 8.34     # 폭 5.08, 길이 8.34, 높이 5. yaw 0 일 때 -Y 쪽으로 올라갑니다
STAIRS_001_WIDTH = 5.08
WALL_002_LEN = 6.0        # 길이 6(X), 두께 1(Y), 높이 10


def mesh(name):
    """키트 메시 경로. 다시 임포트하면 폴더 이름에 _1 같은 접미사가 붙을 수 있어 실제 파일 위치를 찾습니다."""
    matches = sorted((CONTENT / KIT).glob(f"{name}*/{name}.masset"))
    matches = [m for m in matches if m.parent.name == name or m.parent.name.startswith(name + "_")
               and m.parent.name[len(name) + 1:].isdigit()]
    if not matches:
        raise SystemExit(f"Cannot find kit mesh '{name}' under Content/{KIT}")
    return matches[-1].relative_to(CONTENT).as_posix()


def new_id():
    return str(uuid.uuid4()).upper()


# --------------------------------------------------------------------------- #
# 레벨 정의 (격자 좌표 i = X 방향, j = Y 방향, 칸 중심 = (i*CELL, j*CELL))
# --------------------------------------------------------------------------- #

# 바닥 영역: (이름, i0, i1, j0, j1, 높이, 칸 종류)
AREAS = [
    ("StartChamber", 0, 2, -1, 1, -5.0, "Spawn"),
    ("Plaza", 5, 6, -1, 1, 0.0, "Floor"),
    ("BranchPath", 6, 6, 2, 4, 0.0, "Floor"),
    ("RecruitHouse", 5, 7, 5, 6, 0.0, "Recruit"),
    ("PuzzleZone", 9, 12, -3, 0, 5.0, "Puzzle"),
    ("Summit", 15, 16, -3, 1, 10.0, "Floor"),
    ("ExitDeck", 17, 18, 0, 1, 10.0, "Goal"),
]

# 퍼즐 구역에서 비워 둘 칸 (떨어지는 구멍)
HOLES = {(10, -2), (11, -2), (11, -1), (10, 0)}

# 계단: (이름, 아래쪽 첫 칸 i, j, 진행 방향, 아래 높이). 두 칸(10 m) 동안 5 m 오릅니다
STAIRS = [
    ("StairsUp1", 3, 0, (1, 0), -5.0),
    ("StairsUp2", 7, 0, (1, 0), 0.0),
    ("StairsUp3", 13, -3, (1, 0), 5.0),
]

# 벽: (이름, 시작 칸 경계 좌표, 끝, 고정 좌표, 축, 바닥 높이). 경계 좌표는 칸 가장자리(±2.5) 기준 m 값
WALLS = [
    # 지하 Start 를 둘러싸는 벽 (북쪽은 계단 출구라 열어 둡니다)
    ("StartWallSouth", -7.5, 7.5, -2.5, "Y", -5.0),
    ("StartWallWest", -2.5, 12.5, -7.5, "X", -5.0),
    ("StartWallEast", -2.5, 12.5, 7.5, "X", -5.0),
    ("StartWallNorthL", 2.5, 7.5, 12.5, "Y", -5.0),
    ("StartWallNorthR", -7.5, -2.5, 12.5, "Y", -5.0),
    # 모집 건물 (서쪽 j=4 쪽 가운데 칸이 입구)
    ("HouseWallEast", 22.5, 37.5, 32.5, "X", 0.0),
    ("HouseWallNorth", 22.5, 32.5, 37.5, "Y", 0.0),
    ("HouseWallSouth", 22.5, 32.5, 22.5, "Y", 0.0),
    ("HouseWallWestA", 22.5, 27.5, 22.5, "X", 0.0),
    ("HouseWallWestB", 32.5, 37.5, 22.5, "X", 0.0),
]


# --------------------------------------------------------------------------- #
# 액터 생성
# --------------------------------------------------------------------------- #

def transform(loc, rot=(0.0, 0.0, 0.0), scale=(1.0, 1.0, 1.0)):
    return {
        "Location": {"X": round(loc[0], 4), "Y": round(loc[1], 4), "Z": round(loc[2], 4)},
        "Rotation": {"Pitch": round(rot[0], 4), "Yaw": round(rot[1], 4), "Roll": round(rot[2], 4)},
        "Scale": {"X": round(scale[0], 4), "Y": round(scale[1], 4), "Z": round(scale[2], 4)},
    }


def static_mesh_actor(name, loc, rot=(0, 0, 0), scale=(1, 1, 1), mesh_path="", material="",
                      collision=True, hidden_in_game=False, cast_shadow=True):
    comp_id = new_id()
    return {
        "Class": "AStaticMeshActor",
        "Id": new_id(),
        "Name": name,
        "EditorTickable": False,
        "Visible": True,
        "Components": [{
            "Class": "UStaticMeshComponent",
            "Id": comp_id,
            "Name": "StaticMeshComponent",
            "EditorTickable": False,
            "Transform": transform(loc, rot, scale),
            "CastShadow": cast_shadow,
            "ReceiveShadow": True,
            "HiddenInGame": hidden_in_game,
            "Material": material,
            "Primitive": 1,
            "Mesh": mesh_path,
            "CollisionEnabled": collision,
            "SlotMaterials": [],
        }],
        "RootComponent": comp_id,
    }


def prop(name, mesh_name, loc, yaw=0.0, scale=1.0, collision=True):
    return static_mesh_actor(name, loc, (0, yaw, 0), (scale, scale, scale), mesh(mesh_name), collision=collision)


def collider(name, center, size, rot=(0, 0, 0)):
    """게임 중 보이지 않는 충돌 큐브 (Primitive 1 = 1 m 큐브)."""
    return static_mesh_actor(f"COL_{name}", center, rot, size, material="Materials/White.masset",
                             collision=True, hidden_in_game=True, cast_shadow=False)


def cell_center(i, j):
    return i * CELL, j * CELL


def build_actors():
    actors = []
    grid_cells = []

    # 바닥 발판 + 영역별 충돌 큐브
    for name, i0, i1, j0, j1, h, kind in AREAS:
        for i in range(i0, i1 + 1):
            for j in range(j0, j1 + 1):
                if (i, j) in HOLES:
                    continue
                x, y = cell_center(i, j)
                actors.append(static_mesh_actor(f"{name}_Tile_{i}_{j}", (x, y, h - PLATFORM_003_TOP),
                                                mesh_path=mesh("platform_003"), collision=False))
                grid_cells.append({"i": i, "j": j, "h": h, "type": kind, "area": name})
                actors.append(collider(f"{name}_{i}_{j}", (x, y, h - 0.25), (CELL, CELL, 0.5)))

    # 계단: 메시는 길이를 두 칸에 맞게 늘리고, 충돌은 기울인 판 하나
    for name, i, j, (dx, dy), h in STAIRS:
        x0, y0 = cell_center(i, j)
        cx, cy = x0 + dx * CELL * 0.5, y0 + dy * CELL * 0.5   # 두 칸의 가운데
        run = CELL * 2.0
        # stairs_001 은 yaw 0 에서 -Y 로 오릅니다. yaw t 에서 오르는 방향 = (sin t, -cos t)
        yaw = math.degrees(math.atan2(dx, -dy))
        actors.append(static_mesh_actor(name, (cx, cy, h), (0, yaw, 0),
                                        (CELL / STAIRS_001_WIDTH, run / STAIRS_001_LEN, 1.0),
                                        mesh_path=mesh("stairs_001"), collision=False))
        slope = math.degrees(math.atan2(5.0, run))
        length = math.hypot(run, 5.0)
        # 충돌 판: yaw 로 진행 방향을 맞추고 pitch + 로 진행 방향 끝을 올립니다
        col_yaw = math.degrees(math.atan2(dy, dx))
        actors.append(collider(name, (cx, cy, h + 2.5 - 0.15), (length, CELL, 0.3), (slope, col_yaw, 0)))
        for k in range(2):
            grid_cells.append({"i": i + dx * k, "j": j + dy * k, "h": h + 2.5 * k + 1.25, "type": "Stairs",
                               "area": name, "dir": [dx, dy], "from": h, "to": h + 5.0})

    # 벽: 6 m 짜리 wall_002 를 칸 길이(5 m)에 맞춰 줄여 이어 붙입니다
    for name, a0, a1, fixed, axis, h in WALLS:
        count = int(round((a1 - a0) / CELL))
        for k in range(count):
            mid = a0 + CELL * (k + 0.5)
            if axis == "X":   # X 를 따라 뻗는 벽
                loc, yaw = (mid, fixed, h), 0.0
            else:             # Y 를 따라 뻗는 벽
                loc, yaw = (fixed, mid, h), 90.0
            actors.append(static_mesh_actor(f"{name}_{k}", loc, (0, yaw, 0), (CELL / WALL_002_LEN, 1, 0.8),
                                            mesh_path=mesh("wall_002"), collision=False))
        length = a1 - a0
        mid = (a0 + a1) * 0.5
        if axis == "X":
            actors.append(collider(name, (mid, fixed, h + 4), (length, 1.0, 8.0)))
        else:
            actors.append(collider(name, (fixed, mid, h + 4), (1.0, length, 8.0)))

    # ---- 장식 ----
    # 지하 Start: 계단 양옆 기둥, 통과 소품
    actors += [
        prop("StartColumnL", "column_001_001", (11.0, -5.5, -5.0), scale=0.6),
        prop("StartColumnR", "column_001_001", (11.0, 5.5, -5.0), scale=0.6),
        prop("StartBarrel1", "barrel_001", (-1.0, -6.0, -5.0)),
        prop("StartBarrel2", "barrel_002", (0.3, -6.3, -5.0)),
        prop("StartVase1", "vase_001", (-1.5, 6.2, -5.0)),
        prop("StartVase2", "vase_003", (-0.2, 6.4, -5.0)),
        prop("StartHieroglyph", "hieroglyph_001", (5.0, 0.0, -4.98), scale=4.0, collision=False),
    ]
    # 지상 광장: 스케치의 원기둥 디딤돌, 기사 석상
    actors += [
        prop("PlazaDrum1", "pillar_012", (24.0, -5.5, 0.0), scale=1.4),
        prop("PlazaDrum2", "pillar_006", (24.0, 5.5, 0.0), scale=1.2),
        prop("PlazaPodium", "statue_podium_001", (31.5, -5.5, 0.0), scale=0.5),
        prop("PlazaKnight", "statue_knight_001", (31.5, -5.5, 3.47 * 0.5), yaw=90.0, scale=0.5, collision=False),
    ]
    # 모집 건물: 입구 아치, 모서리 기둥, 안쪽 상자
    actors += [
        prop("HouseArch", "arch_001", (30.0, 22.5, 0.0), yaw=0.0, collision=False),
        prop("HouseColumnNE", "column_001_001", (37.0, 32.0, 0.0), scale=0.5),
        prop("HouseColumnSE", "column_001_001", (23.0, 32.0, 0.0), scale=0.5),
        prop("HouseChest", "chest_001", (34.0, 30.0, 0.0), yaw=180.0),
        prop("HouseBarrel", "barrel_001", (25.0, 30.5, 0.0)),
    ]
    # 퍼즐 구역: 낮은 울타리와 장애물
    actors += [
        prop("PZFence1", "fence_003", (57.5, -5.0, 5.0), yaw=90.0, scale=1.0),
        prop("PZObstacle", "obstacle_5_001", (47.5, -15.0, 5.0), yaw=90.0, scale=0.7),
        prop("PZVase", "vase_002", (46.5, -16.0, 5.0)),
    ]
    # 꼭대기와 출구: 출구 아치, 마법사 석상, 원형 발판
    actors += [
        prop("ExitArch", "arch_001", (82.5, 2.5, 10.0), yaw=90.0, scale=1.5, collision=False),
        prop("ExitWarlock", "statue_warlock_001", (92.0, 6.0, 10.0), yaw=180.0, scale=0.5),
        prop("ExitCircle", "circle_001", (87.5, 2.5, 10.0 - 0.3), scale=0.5, collision=False),
        prop("SummitColumn", "column_001_001", (76.0, -16.0, 10.0), scale=0.5),
    ]
    # 공중에 떠 있는 유적 느낌의 받침 기둥 (충돌 없음)
    for idx, (x, y, top) in enumerate([(5, 0, -7.48), (30, 0, -2.48), (30, 30, -2.48),
                                        (47, -3, 2.52), (60, -12, 2.52), (78, -5, 7.52), (90, 5, 7.52)]):
        actors.append(static_mesh_actor(f"Support_{idx}", (x, y, top - 12.21), (0, 0, 0), (1, 1, 1),
                                        mesh_path=mesh("pillar_008"), collision=False))

    return actors, grid_cells


# --------------------------------------------------------------------------- #
# 템플릿 맵에서 카메라·캐릭터·조명을 가져와 새 맵을 씁니다
# --------------------------------------------------------------------------- #

def read_asset_json(path):
    data = path.read_bytes()
    if data[:8] != b"MACAWAST":
        raise SystemExit(f"Not a Macaw asset: {path}")
    version, kind, size = struct.unpack("<IIQ", data[8:24])
    header = 44 if version == 3 else 40 if version == 2 else 24
    return json.loads(data[header:header + size].decode("utf-8"))


def write_asset_json(path, obj, asset_type=1):
    payload = json.dumps(obj, indent=2, ensure_ascii=False).encode("utf-8")
    header = b"MACAWAST" + struct.pack("<IIQ", 3, asset_type, len(payload)) + bytes(16) + struct.pack("<I", 0)
    path.write_bytes(header + payload)


def remap_ids(obj):
    """복사한 액터의 GUID 를 새로 발급하고 참조도 함께 바꿉니다."""
    text = json.dumps(obj)
    ids = set()

    def collect(node):
        if isinstance(node, dict):
            if "Id" in node:
                ids.add(node["Id"])
            for v in node.values():
                collect(v)
        elif isinstance(node, list):
            for v in node:
                collect(v)

    collect(obj)
    mapping = {old: new_id() for old in ids}
    for old, new in mapping.items():
        text = text.replace(old, new)
    return json.loads(text), mapping


def offset_actor(actor, delta):
    for comp in actor["Components"]:
        loc = comp.get("Transform", {}).get("Location")
        if loc:
            loc["X"] += delta[0]
            loc["Y"] += delta[1]
            loc["Z"] += delta[2]


def main():
    template = read_asset_json(TEMPLATE_MAP)
    world = template["World"]
    old_actors = world["PersistentLevel"]["Actors"]
    keep_classes = ("ACameraActor", "ASkeletalMeshActor", "ADirectionalLightActor", "AAmbientLightActor")
    kept = [a for a in old_actors if a["Class"] in keep_classes]

    header = {"World": {"ActiveCamera": world["ActiveCamera"], "InputTarget": world["InputTarget"]}, "Actors": kept}
    remapped, mapping = remap_ids(header)
    kept = remapped["Actors"]

    # 캐릭터와 카메라를 지하 Start 가운데로 옮깁니다 (원래 맵의 캐릭터 위치 (-9,-5,0) 기준)
    for actor in kept:
        if actor["Class"] in ("ASkeletalMeshActor", "ACameraActor"):
            offset_actor(actor, (9.0, 5.0, -5.0))
        if actor["Class"] == "ADirectionalLightActor":
            light = actor["Components"][0]
            light["ShadowDistance"] = 140
            light["Transform"]["Location"] = {"X": 45, "Y": 0, "Z": 30}

    actors, grid_cells = build_actors()

    level_map = {
        "Version": template.get("Version", 1),
        "World": {
            "Class": "UWorld",
            "Id": new_id(),
            "Name": "CrowdEscape",
            "PersistentLevel": {
                "Class": "ULevel",
                "Id": new_id(),
                "Name": "PersistentLevel",
                "Actors": kept + actors,
            },
            "ActiveCamera": remapped["World"]["ActiveCamera"],
            "InputTarget": remapped["World"]["InputTarget"],
        },
    }
    write_asset_json(OUT_MAP, level_map)

    print(f"Wrote {OUT_MAP.relative_to(ROOT)} ({len(kept) + len(actors)} actors)")


if __name__ == "__main__":
    sys.exit(main())
