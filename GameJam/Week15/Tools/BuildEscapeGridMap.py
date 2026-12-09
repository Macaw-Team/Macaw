"""
화살표 격자용 기본 박스 맵 생성기.

격자 한 칸 = 4 m (화살표 파티클 지름 2.2 m, 사람 여러 명이 지나가는 폭). 칸마다 기본 큐브(Primitive 1) 하나를 기둥으로 세웁니다.
레이아웃은 아래 LAYOUT 문자열로 편집합니다.

  Content/Maps/EscapeGrid.masset     맵

칸 좌표: x 동쪽(+X), y 북쪽(+Y). 칸 (x, y) 의 월드 중심 = ((x + 0.5) * CELL, (y + 0.5) * CELL).
LAYOUT 의 첫 줄이 가장 북쪽(y 최대), 각 줄의 첫 글자가 가장 서쪽(x = 0) 입니다.

조명, PlayerStart, 배치된 AEscapeCharacter(자동 빙의), World Settings(GameMode, Pawn, Controller)는 Escape.masset 에서 가져옵니다.

사용법:  python -I Tools/BuildEscapeGridMap.py      (Week15 폴더에서 실행)
"""

import copy
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import BuildCrowdEscapeMap as Common  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
CONTENT = ROOT / "Content"
TEMPLATE_MAP = CONTENT / "Maps" / "Escape.masset"
OUT_MAP = CONTENT / "Maps" / "EscapeGrid.masset"

CELL = 4.0          # 칸 크기 (m). 한 칸에 사람이 가로로 4~5명 들어가는 크기
GAP = 0.06          # 칸 사이 틈 (격자선이 보이도록)
BASE_Z = -2.0       # 기둥 바닥 높이 (m)
WALL_HEIGHT = 2.0   # 벽 칸이 바닥 위로 솟는 높이 (m)
ARROW_HEIGHT = 2.2  # 화살표를 바닥 위로 띄우는 높이 (m). 사람 키(약 1.8 m)보다 위

# 칸 종류
#   .  빈칸(낭떠러지)   F  바닥   S  시작   G  목표   W  벽(통과 불가)
LAYOUT = [
    "............GG",
    "............FF",
    "..FFFFFFFF..FF",
    "..FFWWFFFF..FF",
    "..FFFFFFFFFFFF",
    "..FF..........",
    "SSFF..........",
]

# 칸별 바닥 높이 (m). 지정하지 않은 칸은 0
HEIGHTS = {}

MATERIALS = {
    "F": "Materials/Floor.masset",
    "S": "Materials/Floor.masset",
    "G": "Materials/Blue.masset",
    "W": "Materials/Wall.masset",
}


def parse_layout():
    width = len(LAYOUT[0])
    if any(len(row) != width for row in LAYOUT):
        raise SystemExit("LAYOUT rows must all have the same length")

    cells = {}
    rows = len(LAYOUT)
    for r, row in enumerate(LAYOUT):
        y = rows - 1 - r
        for x, kind in enumerate(row):
            if kind == ".":
                continue
            if kind not in MATERIALS:
                raise SystemExit(f"Unknown cell type '{kind}' at ({x}, {y})")
            cells[(x, y)] = {"type": kind, "height": HEIGHTS.get((x, y), 0.0)}
    return width, rows, cells


def cell_center(x, y):
    return (x + 0.5) * CELL, (y + 0.5) * CELL


def build_actors(cells):
    actors = []
    for (x, y), cell in sorted(cells.items()):
        top = cell["height"] + (WALL_HEIGHT if cell["type"] == "W" else 0.0)
        height = top - BASE_Z
        cx, cy = cell_center(x, y)
        actors.append(Common.static_mesh_actor(
            f"Cell_{cell['type']}_{x}_{y}",
            (cx, cy, BASE_Z + height / 2),
            scale=(CELL - GAP, CELL - GAP, height),
            material=MATERIALS[cell["type"]],
        ))
    return actors


def debug_grid_component(root_id):
    """격자를 디버그 선으로 그리는 컴포넌트(UEscapeGridDebugComponent). 표시 여부는 격자의 ShowDebugGrid."""
    return {
        "Class": "UEscapeGridDebugComponent",
        "Id": Common.new_id(),
        "Name": "DebugGrid",
        "CreationMethod": 0,
        "EditorTickable": False,
        "Transform": Common.transform((0.0, 0.0, 0.0)),
        "HiddenInGame": False,
        "GenerateOverlapEvents": False,
        "DrawOnlyIfSelected": False,
        "AttachParent": root_id,
    }


def grid_actor(width, rows):
    """런타임 격자(AEscapeGrid). 게임 시작 시 칸마다 레이캐스트로 바닥을 읽고, 플레이어가 놓는 화살표를 관리합니다."""
    root_id = Common.new_id()
    return {
        "Class": "AEscapeGrid",
        "Id": Common.new_id(),
        "Name": "EscapeGrid",
        "EditorTickable": False,
        "Visible": True,
        "CellSize": CELL,
        "GridOrigin": {"X": 0.0, "Y": 0.0, "Z": 0.0},
        "GridWidth": width,
        "GridHeight": rows,
        "GridDepth": 4,
        "LayerHeight": 2.0,
        "MaxStepHeight": 1.0,
        "MaxCommands": 0,
        "ArrowTemplatePath": "Particles/Arrow/P_Arrow.masset",
        "ArrowHeightOffset": ARROW_HEIGHT,
        "Components": [{
            "Class": "USceneComponent",
            "Id": root_id,
            "Name": "Root",
            "CreationMethod": 0,
            "EditorTickable": False,
            "Transform": Common.transform((0.0, 0.0, 0.0)),
            "AttachParent": "",
        }, debug_grid_component(root_id)],
        "RootComponent": root_id,
    }


def set_location(actor, location):
    """루트를 기준으로 모든 컴포넌트를 같은 만큼 옮깁니다."""
    root = actor["Components"][0]["Transform"]["Location"]
    delta = (location[0] - root["X"], location[1] - root["Y"], location[2] - root["Z"])
    Common.offset_actor(actor, delta)


def main():
    width, rows, cells = parse_layout()
    starts = [key for key, cell in cells.items() if cell["type"] == "S"]
    if not starts:
        raise SystemExit("LAYOUT needs at least one 'S' cell")

    template = Common.read_asset_json(TEMPLATE_MAP)
    world = template["World"]
    keep = [copy.deepcopy(a) for a in world["PersistentLevel"]["Actors"]
            if a["Class"] in ("ADirectionalLightActor", "AAmbientLightActor", "APlayerStart", "AEscapeCharacter")]
    remapped, _ = Common.remap_ids({"Actors": keep})
    keep = remapped["Actors"]

    # PlayerStart 는 첫 번째 S 칸 위, 캡슐 중심 높이(바닥 + 0.9 m) 보다 살짝 위
    sx, sy = min(starts)
    start_location = (*cell_center(sx, sy), cells[(sx, sy)]["height"] + 1.0)
    for actor in keep:
        if actor["Class"] == "APlayerStart":
            set_location(actor, start_location)
        elif actor["Class"] == "AEscapeCharacter":
            # 배치된 캐릭터(자동 빙의 On)를 GameMode 가 재사용하므로 에디터에서 고친 값이 플레이에 그대로 적용됨
            actor["AutoPossessPlayer"] = True
            set_location(actor, start_location)
        elif actor["Class"] == "ADirectionalLightActor":
            actor["Components"][0]["ShadowDistance"] = 80
            actor["Components"][0]["Transform"]["Location"] = {"X": width * CELL / 2, "Y": rows * CELL / 2, "Z": 30}

    actors = build_actors(cells)
    actors.append(grid_actor(width, rows))
    level = {
        "Version": template.get("Version", 1),
        "World": {
            "Class": "UWorld",
            "Id": Common.new_id(),
            "Name": "EscapeGrid",
            "PersistentLevel": {"Class": "ULevel", "Id": Common.new_id(), "Name": "PersistentLevel",
                                "Actors": keep + actors},
            "ActiveCamera": "",
            "InputTarget": "",
            "WorldSettings": copy.deepcopy(world["WorldSettings"]),
        },
    }
    if "PerspectiveCamera" in template:
        # 에디터 뷰포트 카메라: 맵 남쪽 위에서 전체를 내려다보게 둠
        camera = copy.deepcopy(template["PerspectiveCamera"])
        camera["Location"] = {"X": width * CELL / 2, "Y": -rows * CELL * 0.6, "Z": rows * CELL * 1.1}
        camera["Rotation"] = {"Pitch": -50.0, "Yaw": 90.0, "Roll": 0.0}
        level["PerspectiveCamera"] = camera

    Common.write_asset_json(OUT_MAP, level)
    print(f"Wrote {OUT_MAP.relative_to(ROOT)} ({len(cells)} cells + grid actor, {width}x{rows}) ")


if __name__ == "__main__":
    sys.exit(main())
