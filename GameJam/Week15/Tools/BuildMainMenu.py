"""
타이틀 화면(MainMenu.masset) 배경 생성기. 광장 가운데의 네모 개미지옥을 군중이 끝없이 돕니다.

  - 지형 · 조명 · 안개 · 용암 · 군중 설정은 레벨과 같은 튜토리얼 규격(BuildEscapeLevels 의 "tutorial" 스타일)
  - 광장 SIZE × SIZE 칸(칸 6 m), 높이 PLAZA_HEIGHT. 가운데 PIT × PIT 칸이 구덩이
  - 구덩이는 테두리부터 한 칸 폭의 네모 고리이고, 안쪽 고리일수록 RING_DROP 씩 낮아짐. 맨 가운데는 뚫려 있고 아래에 용암
  - 고리마다 군중이 반시계 방향으로 돎. 모퉁이 칸의 방향 전환 명령은 AEscapeGrid 의 Preset Commands 에 적어
    게임 시작 때 놓음(화살표는 숨김). 고리마다 변 가운데에 스포너 넷
  - 메뉴 카메라 · World Settings(AMainMenuGameMode · AMainMenuHUD)는 지금 맵 것을 그대로 씀

사용법:  python -I Tools/BuildMainMenu.py [--check]   (Week15 폴더에서 실행)
"""

import copy
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import BuildEscapeLevels as L  # noqa: E402

Common = L.Common
Grid = L.Grid
L.use_style("tutorial")

MAP = L.CONTENT / "Maps" / "MainMenu.masset"
SIZE = 20             # 광장 한 변 칸 수
PIT = 12              # 구덩이 한 변 칸 수 (짝수)
PLAZA_HEIGHT = 15.0   # 광장 바닥 높이 (m)
RING_DROP = 3.0       # 고리 하나 안쪽으로 갈 때 낮아지는 높이 (m). 격자 층 높이(3 m)의 배수여야 함
PEOPLE_PER_CELL = 5   # 고리 한 칸에 둘 인원
SPAWNERS_PER_RING = 4
SPAWN_PER_SECOND = 3.0  # 스포너 하나가 초당 내보내는 인원. 고리 한 바퀴의 1/4 을 걷는 동안 다 나오게 맞춤
LAVA_BELOW = 3.0      # 가장 낮은 고리 아래 용암 표면까지 (m)
# 메뉴 카메라: 구덩이 남쪽 위에서 내려다봄. 화면 위쪽 타이틀 글자 아래로 구덩이가 오도록 구덩이를 보는 각보다 덜 숙임
CAMERA_BACK = 65.0    # 광장 가운데에서 남쪽으로 (m)
CAMERA_HEIGHT = 55.0
CAMERA_PITCH = -30.0
PIT_LIGHT_LIFT = 2.0  # 구덩이 가운데 붉은 점광원을 가장 낮은 고리 위로 띄우는 높이

LO = (SIZE - PIT) // 2                 # 구덩이 남서 모서리 칸
RINGS = PIT // 2 - 1                   # 걷는 고리 수 (가운데 2 × 2 는 구멍)


def ring_of(x, y):
    """구덩이 고리 번호(바깥 0). 광장이면 -1, 가운데 구멍이면 RINGS."""
    if not (LO <= x < LO + PIT and LO <= y < LO + PIT):
        return -1
    return min(x - LO, y - LO, LO + PIT - 1 - x, LO + PIT - 1 - y)


def ring_height(k):
    return PLAZA_HEIGHT - (k + 1) * RING_DROP


def ring_corners(k):
    a, b = LO + k, LO + PIT - 1 - k
    return a, b


def build_cells():
    """BuildEscapeLevels 의 레이아웃 형식으로 칸을 만듦 (높이는 LEVEL_HEIGHT 배수가 아니어도 됨)."""
    layout = []
    for r in range(SIZE):
        y = SIZE - 1 - r
        layout.append("".join("." if ring_of(x, y) >= RINGS else "F" for x in range(SIZE)))
    levels = [((0, 0), (SIZE - 1, SIZE - 1), PLAZA_HEIGHT / L.LEVEL_HEIGHT)]
    for k in range(RINGS):
        a, b = ring_corners(k)
        levels.append(((a, a), (b, b), ring_height(k) / L.LEVEL_HEIGHT))
    level = {"name": "MainMenu", "layout": layout, "levels": levels}
    width, rows, cells, stairs = L.parse_layout(level)
    return level, width, rows, cells, stairs


def preset_commands():
    """고리마다 모퉁이 네 칸의 방향 전환(반시계: 남쪽 변은 동쪽으로 걷다 남동 모퉁이에서 북쪽으로 꺾음)."""
    entries = []
    for k in range(RINGS):
        a, b = ring_corners(k)
        entries += [f"{b},{a},N", f"{b},{b},W", f"{a},{b},S", f"{a},{a},E"]
    return "; ".join(entries)


def spawners(prototype):
    """고리마다 변 가운데 칸에 스포너. 그 변의 진행 방향을 보고 섬."""
    actors = []
    for k in range(RINGS):
        a, b = ring_corners(k)
        side = b - a + 1
        mid = a + side // 2 - 1
        cells_in_ring = 4 * (side - 1)
        per_spawner = round(cells_in_ring * PEOPLE_PER_CELL / SPAWNERS_PER_RING)
        floor = ring_height(k)
        for i, (x, y, d) in enumerate([(mid, a, "E"), (b, mid, "N"), (mid + 1, b, "W"), (a, mid + 1, "S")]):
            actor = L.copy_actor(prototype, f"RingSpawner_{k + 1}_{'ENWS'[i]}")
            actor["SpawnOnBeginPlay"] = True
            actor["WaitSwitchTag"] = ""
            actor["Count"] = per_spawner
            actor["SpawnRadius"] = 2.0
            actor["Settings"]["SpawnPerSecond"] = SPAWN_PER_SECOND
            L.place_components(actor, (*Grid.cell_center(x, y), floor + 1.0), L.YAWS[d])
            actors.append(actor)
    return actors


def main():
    check_only = "--check" in sys.argv[1:]
    level, width, rows, cells, stairs = build_cells()
    kit = L.read_template(L.KIT_TEMPLATE_MAP)
    kit_actors = kit["World"]["PersistentLevel"]["Actors"]
    old = Common.read_asset_json(MAP)
    old_actors = old["World"]["PersistentLevel"]["Actors"]

    def find(actors, cls=None, name=None):
        found = next((a for a in actors if (cls is None or a["Class"] == cls) and (name is None or a["Name"] == name)), None)
        if found is None:
            raise SystemExit(f"no {cls or name} to copy")
        return found

    center = (width * L.CELL / 2, rows * L.CELL / 2)
    lowest = ring_height(RINGS - 1)
    lava_z = lowest - LAVA_BELOW

    # 메뉴 카메라(지금 맵 것). 활성 카메라 Id 가 그대로 남도록 Id 를 바꾸지 않음
    camera = copy.deepcopy(find(old_actors, "ACameraActor"))
    cam = camera["Components"][0]["Transform"]
    cam["Location"] = {"X": center[0], "Y": center[1] - CAMERA_BACK, "Z": CAMERA_HEIGHT}
    cam["Rotation"] = {"Pitch": CAMERA_PITCH, "Yaw": 90.0, "Roll": 0.0}

    # 조명은 레벨과 같이 튜토리얼 맵 것
    lights = [copy.deepcopy(a) for a in kit_actors if a["Class"] in ("ADirectionalLightActor", "AAmbientLightActor")]
    lights, _ = Common.remap_ids({"Actors": lights})
    lights = lights["Actors"]
    for actor in lights:
        if actor["Class"] == "ADirectionalLightActor":
            comp = actor["Components"][0]
            comp["ShadowDistance"] = max(comp.get("ShadowDistance", 80), SIZE * L.CELL * 1.5)
            comp["Transform"]["Location"] = {"X": center[0], "Y": center[1], "Z": PLAZA_HEIGHT + 30}

    terrain = L.build_kit_terrain(level, cells, stairs)

    grid = L.copy_actor(find(kit_actors, "AEscapeGrid"), "EscapeGrid")
    grid["CellSize"] = L.CELL
    grid["GridWidth"] = width
    grid["GridHeight"] = rows
    grid["LayerHeight"] = L.GRID_LAYER_HEIGHT
    grid["GridDepth"] = L.grid_depth(cells)
    grid["GridOrigin"] = {"X": 0.0, "Y": 0.0, "Z": 0.0}
    grid["MaxCommands"] = 0
    grid["ShowDebugGrid"] = False
    grid["PresetCommands"] = preset_commands()
    grid["ShowPresetArrows"] = False

    crowd = spawners(find(kit_actors, "ACrowdSpawner"))
    total = sum(a["Count"] for a in crowd)
    for actor in crowd:
        actor["Settings"]["MaxAgents"] = max(actor["Settings"].get("MaxAgents", 0), total)

    # 용암: 튜토리얼 용암(넓은 바다)을 가운데로 옮기고, 타이머가 없어 오르지 않음
    lava = L.copy_actor(find(kit_actors, "ALava"), "Lava")
    lava["RiseHeight"] = 0.0
    lava["StartDelaySeconds"] = 0.0
    lava["Components"][0]["Transform"]["Location"] = {"X": center[0], "Y": center[1], "Z": lava_z}

    fog = L.copy_actor(find(kit_actors, "AExponentionFogActor"), "HeightFog")
    fog["Components"][0]["Transform"]["Location"] = {"X": center[0], "Y": center[1], "Z": lava_z - L.KIT_FOG_BELOW_LAVA}

    # 구덩이 가운데 구멍 위 붉은 빛 (튜토리얼 출입구 점광원을 키움)
    glow = L.copy_actor(find(kit_actors, name="DoorLight"), "PitLight")
    glow_comp = glow["Components"][0]
    glow_comp["Transform"]["Location"] = {"X": center[0], "Y": center[1], "Z": lowest + PIT_LIGHT_LIFT}
    glow_comp["AttenuationRadius"] = PIT * L.CELL / 2
    glow_comp["Intensity"] = glow_comp.get("Intensity", 5.0) * 2

    out = copy.deepcopy(old)
    out["World"]["PersistentLevel"]["Actors"] = [camera, *lights, fog, lava, glow, grid, *crowd, *terrain]
    out["World"]["ActiveCamera"] = camera["Components"][0]["Id"]

    print(f"MainMenu: {width}x{rows} cells, {RINGS} rings, {len(crowd)} spawners, {total} people, "
          f"{len(terrain)} terrain actors, lava {lava_z:g} m, grid depth {grid['GridDepth']}")
    print(f"  preset commands: {grid['PresetCommands']}")
    if not check_only:
        Common.write_asset_json(MAP, out)


if __name__ == "__main__":
    sys.exit(main())
