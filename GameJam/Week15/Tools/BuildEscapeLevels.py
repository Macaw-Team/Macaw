"""
군중 탈출 스테이지(레벨) 생성기. BuildEscapeGridMap.py 와 같은 격자 규칙을 씁니다.

  - 격자 한 칸 = 4 m, 칸마다 기본 큐브(Primitive 1) 기둥 하나, 레이아웃은 문자열로 편집
  - 높이는 층(level) 단위. 한 층 = LEVEL_HEIGHT m, "levels" 의 사각형 목록으로 칸마다 층을 정함 (지정 안 한 칸은 0 층)
  - 계단 칸(^ > v <)은 화살표 방향으로 두 칸 동안 한 층을 오름. 계단 칸의 층은 아래쪽 층
  - 레벨마다 AEscapeGrid(지형 스캔 · 명령 배치)를 하나 놓음. 격자 정보는 게임 시작 시 지형에서 읽음
  - 골(G) 칸 위에 AEscapeGoalVolume 을 놓음 (골 처리는 아직 비어 있음). 다음 레벨은 World Settings 의 Default Target Map 에 적어 둠
  - "conveyors" 사각형마다 AEscapeConveyor (흐름 방향·속도). 격자가 게임 시작 시 덮인 칸에 흐름을 기록
  - CHECKPOINTS 칸마다 AEscapeCheckpoint (떨어지면 마지막으로 밟은 곳에서 부활)
  - "decks" 는 지상 레이아웃 위에 겹치는 공중 데크 레이어. 칸마다 두께 DECK_THICKNESS 의 판이라 아래 바닥과 위아래로 겹칠 수 있음
    (아래 바닥과 판 밑면 사이에 HEADROOM 이 있어야 함). 컨베이어·체크포인트가 겹친 칸에 있으면 층을 뒤에 적음
  - "starts" 는 군중 무리별 시작점 (x, y, 진행 방향). 없으면 첫 S 칸과 "start_dir"

칸 종류:  .  빈칸(낭떠러지)   F  바닥   S  시작   G  목표   W  벽(통과 불가)   B  건물 블록(한 층 높이의 벽, 데크에서는 상인방 판)
          ^ > v <  계단 (북·동·남·서로 오름, 같은 방향으로 두 칸이 한 계단)
칸 좌표:  x 동쪽(+X), y 북쪽(+Y). LAYOUT 의 첫 줄이 가장 북쪽, 각 줄의 첫 글자가 x = 0.

SOLUTION 은 그 레벨을 푸는 명령 배치 예시입니다. 생성할 때 한 줄로 걷는 군중을 흉내 내어 실제로 골에 닿는지 검사합니다.
  ("T", x, y, "N"|"E"|"S"|"W")  방향 전환  (검사는 컨베이어의 밀림을 계산하지 않고 칸 경로만 확인함)    ("J", x, y)  점프: 진행 방향 두 칸 앞에 착지
  ("H", x, y)  높은 점프: 진행 방향 세 칸 앞에 착지
  점프 착지는 엔진과 같이 도약 발 높이 위아래 4 m(한 층) 안의 가장 가까운 바닥입니다. 한 칸에는 명령 하나만 놓으므로
  꺾은 칸에서 바로 뛸 수 없습니다. 계단 위에는 명령을 놓지 않고, 명령은 바닥이 하나뿐인 칸에만 놓습니다.
  starts 가 여럿이면 모든 무리가 같은 명령 배치로 골에 닿는지 검사합니다. "alt_solutions" 의 해법들도 같이 검사합니다.

Week15 스테이지용 키 (적은 레벨만 만듦):
  "buildings"     [{"rect": ((x0, y0), (x1, y1)), "dir": 방향}]  군중 건물. 벽(B)·출입구는 레이아웃에 그리고, 벽이 아닌 칸 위에
                  지붕 판을 자동으로 얹음. 출입구는 dir 쪽 테두리에 하나. 건물마다 출입구 바로 안쪽 칸에 ACrowdSpawner
                  (dir 방향으로 출발, "crowd_count" 명을 초당 "spawn_per_second" 명씩, 기본 CROWD_COUNT / SPAWN_PER_SECOND)
  "player_start"  (x, y, 방향)  플레이어 시작 칸 (없으면 첫 시작점)
  "pickups"       [("J"|"H", x, y)]  명령 루트 아이템      "vips"  [(x, y, 방향)]  VIP (순서대로 VipSlot 0, 1, ...)
  "time_limit"    제한 시간(초) -> AStageTimer
  "help_on_start" True 면 레벨 시작부터 조작법 도움말을 켜는 AHelpTriggerVolume 을 둠
  "lava"          {"delay": 시작 지연(초), "end_below_goal": m}  ALava. 가장 낮은 바닥 LAVA_START_BELOW 아래에서 시작해 제한 시간이
                  끝날 때 출구 바닥보다 end_below_goal 아래까지 오름. 레벨 둘레에 출구 높이까지 외벽 네 장을 세움.
                  해법을 늦게 따라가도(LAVA_CHECK_*) 지나는 칸이 용암에 잠기지 않는지 검사함
  "style"         "tutorial" 이면 튜토리얼(FlowTest0Cutscene) 규격: 칸 6 m · 층 6 m, 키트 메시 지형, 튜토리얼 맵의 설정 복사 (STYLES)
  "next"          다음 레벨 이름 또는 이 목록에 없는 맵 경로("Maps/....masset"). None 이면 없음, 키가 없으면 목록의 다음 레벨
                  스테이지 목록(Week15Levels.cpp)은 다음 맵으로 지금 스테이지를 찾으므로 그 목록 순서와 맞춤

  python -I Tools/BuildEscapeLevels.py --check [레벨 이름 ...]   검사만 하고 파일은 쓰지 않음

사용법:  python -I Tools/BuildEscapeLevels.py [레벨 이름 ...]   (Week15 폴더에서 실행, 이름을 주면 그 레벨만 다시 만듦)
"""

import copy
import math
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import BuildCrowdEscapeMap as Common  # noqa: E402
import BuildEscapeGridMap as Grid  # noqa: E402  (CELL, 기둥·격자 액터 만드는 함수를 같이 씀)

ROOT = Path(__file__).resolve().parent.parent
CONTENT = ROOT / "Content"
# 조명 · PlayerStart · 캐릭터 · 체크포인트 · World Settings 를 가져올 맵 (1 레벨 자신)
TEMPLATE_MAP = CONTENT / "Maps" / "Escape.masset"
GAMEPLAY_HUD = "AGameplayHUD"  # 생성한 맵의 World Settings HUD. 템플릿(Escape.masset)은 옛 AGameHUD 라 덮어씀
CELL = Grid.CELL

DIRS = {"N": (0, 1), "E": (1, 0), "S": (0, -1), "W": (-1, 0)}
STAIR_CHARS = {"^": "N", ">": "E", "v": "S", "<": "W"}
# 원본 stairs_001 은 yaw 0 에서 -Y 로 오름. 오르는 방향별 yaw
STAIR_YAW = {"S": 0.0, "E": 90.0, "N": 180.0, "W": -90.0}
LEVEL_HEIGHT = 4.0   # 한 층 높이 (m). 계단은 두 칸(8 m) 동안 4 m 를 오름 (26.6°)
DECK_THICKNESS = 2.0 # 공중 데크 바닥 판 두께 (m). 격자의 층 높이(LayerHeight 2 m)와 같아 한 복셀을 꽉 채움
HEADROOM = 2.0       # 위아래로 겹친 바닥 사이(아래 바닥 ~ 위 판 밑면)에 있어야 하는 높이 (m)
PERSON_HEIGHT = 1.8  # 해법 검사에서 몸이 부딪히는지 볼 사람 키 (m)
GRID_LAYER_HEIGHT = 2.0

# 군중 점프(FCrowdSettings / FCrowdProcessors 와 같은 값). 착지 바닥은 도약 발 높이 위아래 4 m 안에서 찾음
JUMP_CELLS = 2
HIGH_JUMP_CELLS = 3
JUMP_REACH = 4.5
JUMP_HEIGHT = 4.0        # mJumpHeight: 점프 꼭대기 기본 높이 (m)
HIGH_JUMP_HEIGHT = 8.0   # mHighJumpHeight
JUMP_CLEARANCE = 0.5     # 꼭대기가 건너는 칸·착지 바닥보다 이만큼 높게
CROWD_GRAVITY = 9.8
JUMP_WARNINGS = {}       # 레벨 이름 -> 포물선이 벽에 부딪힐 것 같은 점프 (해법 검사에서 모음)
# 해법 검사의 대략 시간(초): 평지 한 칸 1초(걷기 4 m/s), 계단은 오를 때·내릴 때 속도 배율, 점프는 칸당
STAIRS_UP_SPEED_SCALE = 0.7
STAIRS_DOWN_SPEED_SCALE = 0.85
JUMP_SECONDS_PER_CELL = 0.9

# 용암 검사: 해법 시각을 이만큼 늘려도(처음 하는 사람이 명령을 놓느라 늦는 몫) 지나는 칸이 용암보다 이만큼 높아야 함
LAVA_CHECK_TIME_SCALE = 1.5
LAVA_CHECK_TIME_ADD = 10.0
LAVA_CHECK_CLEARANCE = 0.5
LAVA_START_BELOW = 2.0   # 용암 시작 높이: 가장 낮은 바닥보다 이만큼 아래
ENCLOSURE_THICKNESS = CELL
CROWD_COUNT = 500        # 건물 하나에서 나오는 인원
SPAWN_PER_SECOND = 25.0  # 건물에서 초당 나오는 인원. 출입구 한 칸으로 막히지 않고 빠져나가는 정도
CROWD_FLOW = 8.0         # 길이 좁아지는 곳(모퉁이·계단·점프)을 군중이 초당 지나가는 인원. 줄이 막혀 꼬리가 늦게 지나가는 만큼을
                         # 용암 검사에 넣음(인원 / CROWD_FLOW 초 늦게). 건물에서 나오는 속도보다 느려서 이쪽이 꼬리를 정함
COMMAND_PICKUP = {"J": 2, "H": 3}   # EEscapeCommand: Jump = 2, HighJump = 3
# ALava 를 가져올 맵 후보. 앞에서부터 읽을 수 있고 ALava 가 있는 맵을 씀 (이름을 바꾼 맵은 리다이렉터만 남아 읽지 못함)
LAVA_TEMPLATE_MAPS = ("FlowTestHard.masset", "FlowTest2.masset", "Level01.masset", "Level02.masset")

# 건물 블록: 지상에서는 바닥 위로 한 층(LEVEL_HEIGHT) 솟는 벽, 데크에서는 출입구 위를 잇는 상인방 판
Grid.MATERIALS.setdefault("B", Grid.MATERIALS["W"])
PILLAR_DEPTH = 2.0   # 가장 낮은 바닥보다 기둥이 더 내려가는 깊이 (m)
STAIRS_MESH = CONTENT / "One_file_assets" / "stairs_001.masset"
CELL_SECONDS = 1.0   # 해법 검사에서 평지 한 칸을 걷는 시간(초) = 칸 크기 / 군중 걷기 속도
# 옆으로 미는 컨베이어의 밀림 거리 계산용. 엔진 군중 설정(FCrowdSettings)과 맞춤
CROWD_WALK_SPEED = 4.0     # m/s
CROWD_WALK_JITTER = 0.15   # 사람마다 걷기 속도 ±15%
CROWD_AGENT_RADIUS = 0.5   # m
KIT = False          # True 면 지형을 튜토리얼처럼 키트 메시(platform_003 · wall_001)로 만들고 튜토리얼 맵의 설정을 씀
PILLAR_INSET = 0.0   # 키트 지형: 바닥 판 아래 기둥을 칸 가장자리에서 들이는 폭 (m)
GOAL_BOX_HALF_HEIGHT = 1.5

# 튜토리얼(FlowTest0Cutscene) 규격. 칸 6 m, 층 6 m, 격자 층 3 m 로 4 m 규격을 1.5 배 한 크기이고,
# 군중 · 플레이어 · 용암 · 안개 · 조명 · 격자 설정을 이 맵에서 복사함
KIT_TEMPLATE_MAP = CONTENT / "Maps" / "FlowTest0Cutscene.masset"
KIT_TILE = "One_file_assets/platform_003.masset"
KIT_WALL = "One_file_assets/wall_001.masset"
KIT_PILLAR_MATERIAL = "Materials/Wall.masset"   # 바닥 판 아래 기둥(기본 큐브). 튜토리얼 건물 채움과 같은 머티리얼
KIT_STAIR_SUPPORT_GAP = 0.05  # 계단 받침 윗면을 계단 아래 바닥 높이보다 이만큼만 낮춤 (첫 단 디딤면과 겹쳐 깜빡이지 않게)
KIT_FOG_BELOW_LAVA = 11.288   # 튜토리얼의 안개 높이 = 용암 시작 높이 - 이 값
KIT_LIGHT_LIFT = 3.75         # 출입구 · 출구 점광원을 바닥 위로 띄우는 높이 (튜토리얼과 같음)
KIT_DOOR_LIGHT_OUT = 2.85     # 출입구 점광원을 출입구 앞면에서 밖으로 내는 거리
KIT_DOOR = "One_file_assets/door_001.masset"
KIT_LINTEL = 1.2              # 군중 건물 출입구 위 상인방(wall_001) 두께. 출입구 높이 = 한 층 - 이 값
KIT_DOOR_THICKNESS = 0.8      # 열어 둔 문짝(door_001) 두께 (튜토리얼과 같음)
KIT_GOAL_WALL_HEIGHT = 15.0   # 출구 건물 벽 높이 (튜토리얼 출구 방과 같음)
KIT_GOAL_OPENING = 7.275      # 출구 건물 입구 높이
KIT_ROOF_THICKNESS = 1.2      # 건물 지붕 판(platform_003) 두께
KIT_GOAL_WALL_THICKNESS = 2.6 # 출구 건물 벽 두께. 칸 반(3 m)보다 얇아 이웃 칸 중심을 덮지 않음(격자 영향 없음)

# 레벨의 "style" 키로 고르는 규격. 값은 이 모듈(와 Grid)의 전역을 바꿈. 키가 없는 레벨은 "default"(4 m 규격)
STYLES = {
    "default": {
        "CELL": 4.0, "GAP": 0.06, "WALL_HEIGHT": 2.0, "LEVEL_HEIGHT": 4.0, "DECK_THICKNESS": 2.0, "HEADROOM": 2.0,
        "GRID_LAYER_HEIGHT": 2.0, "JUMP_REACH": 4.5, "JUMP_HEIGHT": 4.0, "HIGH_JUMP_HEIGHT": 8.0, "CROWD_GRAVITY": 9.8,
        "LAVA_START_BELOW": 2.0, "LAVA_CHECK_CLEARANCE": 0.5, "ENCLOSURE_THICKNESS": 4.0, "PILLAR_DEPTH": 2.0,
        "SPAWN_PER_SECOND": 25.0, "CROWD_FLOW": 8.0, "CELL_SECONDS": 1.0, "KIT": False, "PILLAR_INSET": 0.0,
        "GOAL_BOX_HALF_HEIGHT": 1.5,
    },
    # 튜토리얼 규격: 군중 걷기 3 m/s 라 6 m 칸 하나에 2 초. 점프는 높이·중력이 같이 1.5 배라 체공 시간이 같음
    "tutorial": {
        "CELL": 6.0, "GAP": 0.09, "WALL_HEIGHT": 3.0, "LEVEL_HEIGHT": 6.0, "DECK_THICKNESS": 3.0, "HEADROOM": 3.0,
        "GRID_LAYER_HEIGHT": 3.0, "JUMP_REACH": 6.5, "JUMP_HEIGHT": 6.0, "HIGH_JUMP_HEIGHT": 12.0, "CROWD_GRAVITY": 14.7,
        "LAVA_START_BELOW": 3.0, "LAVA_CHECK_CLEARANCE": 0.75, "ENCLOSURE_THICKNESS": 6.0, "PILLAR_DEPTH": 6.0,
        "SPAWN_PER_SECOND": 100.0, "CROWD_FLOW": 9.0, "CELL_SECONDS": 2.0, "KIT": True, "PILLAR_INSET": 0.3,
        "GOAL_BOX_HALF_HEIGHT": 2.25,
    },
}
_GRID_KEYS = ("CELL", "GAP", "WALL_HEIGHT")


def use_style(name):
    """레벨 규격을 바꿈. 함수들은 전역을 부를 때 읽으므로, 레벨을 만들거나 검사하기 전에 부름."""
    style = STYLES[name or "default"]
    for key, value in style.items():
        globals()[key] = value
        if key in _GRID_KEYS:
            setattr(Grid, key, value)

LEVELS = [
    {
        # Level01: 점프(Jump) 해제. 화이트보드 스케치대로 가운데 1층 칸을 두 번 지나는 고리
        #   건물(0층) -> 계단 -> 1층 발판(북쪽 막다른 칸에 J 루트) -> 점프 두 번: 발판 -> 가운데 1층 칸 -> 오른쪽 1층 발판
        #   -> 오른쪽 계단(1 -> 2층) -> 아래 계단(2 -> 3층) -> 가운데 3층 길을 북쪽으로 -> 1층 칸 위를 점프로 넘음
        #   -> VIP 광장(3층, VIP 는 길 위) -> 계단 -> 출구(4층)
        #   가운데 1층 칸은 남북이 3층 벽(8 m)이라 처음에는 동서로만 지나고, 나중에는 위에서 건너뜀
        "name": "Level01",
        "style": "tutorial",   # 튜토리얼 규격(6 m 칸, 키트 메시, 튜토리얼 맵의 군중 · 플레이어 · 용암 · 안개 · 조명)
        "title": "1. 점프",
        "next": "Level02",
        "layout": [
            # x: 0         1
            #    01234567890
            ".....GGG...",  # 15  출구 (4층)
            ".....GGG...",  # 14
            "......^....",  # 13  계단 3 -> 4
            "......^....",  # 12
            ".....FFF...",  # 11  VIP 광장 (3층)
            ".....FFF...",  # 10  VIP (6,10)
            ".....FFF...",  # 9
            "..F...F....",  # 8   J 루트 (2,8) / 점프 3 착지 (6,8, 3층)
            "..FFF.F.FF.",  # 7   1층 발판 - 틈 - 가운데 1층 칸 - 틈 - 오른쪽 1층 발판
            "..^...F..v.",  # 6   계단 0 -> 1 / 가운데 3층 길 / 오른쪽 계단 1 -> 2
            "..^...F..v.",  # 5
            "..F...F<<F.",  # 4   플레이어 시작 (2,4) / 아래 계단 2 -> 3, (9,4) 2층
            "BBSBB......",  # 3   건물 출입구 (2,3). 군중은 출입구 칸에서 나옴
            "BBBBB......",  # 2   군중 건물 (0층, 안쪽은 막아 둠)
            "BBBBB......",  # 1
            "BBBBB......",  # 0
        ],
        "levels": [
            ((2, 7), (9, 7), 1), ((2, 8), (2, 8), 1), ((9, 5), (9, 6), 1), ((9, 4), (9, 4), 2), ((7, 4), (8, 4), 2),
            ((6, 4), (6, 6), 3), ((5, 8), (7, 11), 3), ((6, 12), (6, 13), 3), ((5, 14), (7, 15), 4),
        ],
        "buildings": [{"rect": ((0, 0), (4, 3)), "dir": "N"}],
        "starts": [(2, 3, "N")],
        "player_start": (2, 4, "N"),
        "pickups": [("J", 2, 8)],
        "vips": [(6, 10, "S")],
        "checkpoints": [(2, 4, "N"), (3, 7, "E"), (8, 7, "E"), (6, 5, "N"), (6, 9, "N")],
        "solution": [("T", 2, 7, "E"), ("J", 4, 7), ("J", 6, 7), ("T", 9, 7, "S"), ("T", 9, 4, "W"), ("T", 6, 4, "N"),
                     ("J", 6, 6)],
        "time_limit": 160,   # 튜토리얼 규격: 군중이 칸 하나에 2 초라 4 m 규격보다 오래 걸림
        "lava": {"delay": 66, "end_below_goal": 1.5},
    },
    {
        # Level02: 높은 점프(High Jump) 해제. 화이트보드 스케치(건물 -> 계단 -> 1층 고리 -> 2층 -> 외딴 2층 칸 -> 높은 점프 -> 3층 ->
        #   계단 -> 4층 ...)를 따라가고, 4층 길을 고리 위를 지나는 공중 다리로 이어 출구(5층)까지 감
        #   건물(2층) -> 계단 -> 1층 고리 서쪽 변 -> 남쪽 변(1층) -> 계단 -> 2층 -> 동쪽 변(2층) -> 점프로 외딴 2층 칸(VIP)
        #   -> 높은 점프로 2칸 틈 + 한 층 위 3층 -> 계단 -> 4층 길 -> 공중 다리(4층)로 남쪽 변 위를 건너 -> 계단 -> 출구(5층)
        #   H 루트는 남쪽 변에 매단 막다른 칸 (6,3). 플레이어는 시작 후 4초쯤에 주움(군중이 높은 점프 칸에 닿는 건 30초 뒤)
        #   플레이어 전용 길: 남쪽 변 동쪽 끝 -> 계단(2 -> 3층) -> 3층 턱 (16,8) -> 북서쪽 대각선 점프(모서리 사이 약 4.5 m) -> 3층 (15,10)
        #   -> (15,11) -> (15,12) -> 3층 모서리. 군중은 동서남북으로만 뛰므로 이 대각선은 못 건넘. 3층·4층에 화살표를 놓으러 감
        #   (플레이어 점프: 위로 약 2.4 m, 같은 높이로 약 10 m. 한 층(4 m) 턱은 못 오름)
        "name": "Level02",
        "style": "tutorial",   # 튜토리얼 규격(6 m 칸, 키트 메시, 튜토리얼 맵의 군중 · 플레이어 · 용암 · 안개 · 조명)
        "title": "2. 높은 점프",
        "next": "Level03",
        "layout": [
            # x: 0         1
            #    01234567890123456
            ".................",  # 14
            ".....FFFFFFF<<F..",  # 13  4층 길 (x5..11) - 계단 3 -> 4 - 3층 모서리 (14,13)
            "..............FF.",  # 12  3층 (14,12) 높은 점프 착지 / 플레이어 전용 길 (15,12)
            "...............F.",  # 11  높은 점프 틈 / 플레이어 전용 길 (15,11)
            "...............F.",  # 10  플레이어 전용 대각선 점프 착지 (15,10)
            "..............F..",  # 9   외딴 2층 칸 (14,9), VIP
            "........BBBB....F",  # 8   군중 건물 / 플레이어 전용 3층 턱 (16,8). 북서쪽 (15,10)으로 대각선 점프
            "...FF>>FSBBB..F.^",  # 7   고리 서쪽 변 - 계단 - 출입구 (8,7, 군중이 나오는 칸. 건물 안쪽은 막아 둠) / 동쪽 변 / 플레이어 전용 계단
            "...F....BBBB..F.^",  # 6
            "...FFFF>>FFFFFFFF",  # 5   남쪽 변: x3..6 1층 - 계단 1 -> 2 - x9..16 2층
            "......F..........",  # 4   H 루트 가지
            ".....vF..........",  # 3   출구 계단 4 -> 5 / H 루트 (6,3)
            ".....v...........",  # 2
            "....GGG..........",  # 1   출구 (5층)
            "....GGG..........",  # 0
        ],
        "levels": [
            ((0, 0), (16, 14), 1), ((9, 5), (16, 9), 2), ((7, 6), (11, 8), 2), ((16, 6), (16, 7), 2),
            ((16, 8), (16, 8), 3), ((15, 10), (15, 11), 3), ((12, 12), (16, 13), 3), ((5, 13), (11, 13), 4), ((5, 2), (5, 3), 4),
            ((4, 0), (6, 1), 5),
        ],
        # 공중 다리: 4층 길 서쪽 끝에서 남쪽으로, 고리 안쪽·남쪽 변 위를 지나 출구 계단까지
        "decks": [
            {
                "layout": [
                    # x: 0         1
                    #    01234567890123456
                    ".................",  # 14
                    ".................",  # 13
                    ".....F...........",  # 12
                    ".....F...........",  # 11
                    ".....F...........",  # 10
                    ".....F...........",  # 9
                    ".....F...........",  # 8
                    ".....F...........",  # 7   계단 (5,7) 위
                    ".....F...........",  # 6
                    ".....F...........",  # 5   남쪽 변 (5,5) 위
                    ".....F...........",  # 4
                    ".................",  # 3
                    ".................",  # 2
                    ".................",  # 1
                    ".................",  # 0
                ],
                "levels": [((5, 4), (5, 12), 4)],
            },
        ],
        "buildings": [{"rect": ((8, 6), (11, 8)), "dir": "W"}],
        "starts": [(8, 7, "W")],
        "player_start": (7, 7, "W"),
        "pickups": [("H", 6, 3)],
        "vips": [(14, 9, "S")],
        "checkpoints": [(7, 7, "W"), (3, 5, "E"), (11, 5, "E"), (14, 12, "N"), (8, 13, "W"), (5, 8, "S", 4)],
        "solution": [("T", 3, 7, "S"), ("T", 3, 5, "E"), ("T", 14, 5, "N"), ("J", 14, 7), ("H", 14, 9),
                     ("T", 14, 13, "W"), ("T", 5, 13, "S")],
        "time_limit": 230,
        "lava": {"delay": 88, "end_below_goal": 1.5},
    },
    {
        # 3 레벨: 컨베이어. 한 건물에서 나온 군중이 북쪽으로 길게 뻗은 코스를 오르며 용암을 피함
        #   출발 · 첫 오르막 (y0..13): 가속 컨베이어와 계단으로 2층까지
        #   덩굴 갈림길 (y14..26): 가운데 곧은 줄기 B(x5)를 덩굴 A 가 감고 오르며 위아래로 두 번 엇갈림
        #     덩굴 A: 서쪽(x2) -> 3층 공중 칸으로 줄기 위 -> 동쪽(x8) -> 2층으로 내려가 줄기 밑 -> 서쪽 -> 3층 합류. 길지만 가로줄마다 가속
        #     줄기 B: 짧지만 역방향 컨베이어 두 구간으로 느림. 지나는 시간이 비슷함
        #     덩굴 A 의 가로줄(y14, y18, y22)을 4칸씩 떨어뜨려 점프로 자기 고리를 건너뛰지 못하게 함
        #   옆바람 (y27..35): 4칸 너비 판에 서쪽으로 미는 2칸 두께 벨트 두 줄. 바람이 불어오는 동쪽 끝(x6)에서
        #     건너야 서쪽 끝에 겨우 닿음. 둘째 벨트 앞에서 다시 동쪽 끝으로 옮겨야 함
        #   점프 오르막 (y36..45): 지그재그 선반을 점프로 오름. 오르막마다 대각선 자리에 반 층 높이 플레이어 발판
        #     (플레이어는 반 층씩 두 번 뛰어 오름. 군중은 동서남북으로만 움직여 발판으로 지름길을 만들 수 없음)
        #   출구 (y45..47): 7층
        "name": "Level03",
        "style": "tutorial",
        "title": '3. 컨베이어',
        "next": 'Maps/FlowTest0.masset',   # 스테이지 목록에서 Level03 다음 항목
        "layout": [
            ".GGG......",  # 47
            ".GGG......",  # 46
            ".GGGFFFFFF",  # 45
            "........F.",  # 44
            ".........F",  # 43
            ".FFFFF.FFF",  # 42
            "..F.......",  # 41
            ".F........",  # 40
            ".FFF.FFFFF",  # 39
            "........F.",  # 38
            ".........F",  # 37
            ".FFFFFFFFF",  # 36
            "....^.....",  # 35
            "....^.....",  # 34
            "...FFFF...",  # 33
            "...FFFF...",  # 32
            "...FFFF...",  # 31
            "...FFFF...",  # 30
            "...FFFF...",  # 29
            "...FFFF...",  # 28
            "...FFFF...",  # 27
            "..FFFFF...",  # 26
            "..F..F....",  # 25
            "..^..F....",  # 24
            "..^..F....",  # 23
            "..FFFFFFF.",  # 22
            ".....F..F.",  # 21
            ".....^..v.",  # 20
            ".....^..v.",  # 19
            "..FFFFFFF.",  # 18
            "..F..F....",  # 17
            "..^..F....",  # 16
            "..^..F....",  # 15
            "..FFFF....",  # 14
            ".....F....",  # 13
            ".....^....",  # 12
            ".....^....",  # 11
            ".....F....",  # 10
            ".....F....",  # 9
            ".....F....",  # 8
            ".....^....",  # 7
            ".....^....",  # 6
            ".....F....",  # 5
            ".....F....",  # 4
            "...BBSBB..",  # 3
            "...BBBBB..",  # 2
            "...BBBBB..",  # 1
            "...BBBBB..",  # 0
        ],
        "levels": [((5, 8), (5, 8), 1), ((5, 9), (5, 9), 1), ((5, 10), (5, 10), 1), ((5, 11), (5, 11), 1),
            ((5, 12), (5, 12), 1), ((5, 13), (5, 13), 2), ((2, 14), (5, 14), 2), ((2, 15), (2, 15), 2),
            ((5, 15), (5, 15), 2), ((2, 16), (2, 16), 2), ((5, 16), (5, 16), 2), ((2, 17), (2, 17), 3),
            ((5, 17), (5, 17), 2), ((2, 18), (4, 18), 3), ((5, 18), (5, 18), 2), ((6, 18), (8, 18), 3),
            ((5, 19), (5, 19), 2), ((8, 19), (8, 19), 2), ((5, 20), (5, 20), 2), ((8, 20), (8, 20), 2),
            ((5, 21), (5, 21), 3), ((8, 21), (8, 21), 2), ((2, 22), (8, 22), 2), ((2, 23), (2, 23), 2),
            ((5, 23), (5, 23), 3), ((2, 24), (2, 24), 2), ((5, 24), (5, 24), 3), ((2, 25), (2, 25), 3),
            ((5, 25), (5, 25), 3), ((2, 26), (6, 26), 3), ((3, 27), (6, 27), 3), ((3, 28), (6, 28), 3),
            ((3, 29), (6, 29), 3), ((3, 30), (6, 30), 3), ((3, 31), (6, 31), 3), ((3, 32), (6, 32), 3),
            ((3, 33), (6, 33), 3), ((4, 34), (4, 34), 3), ((4, 35), (4, 35), 3), ((1, 36), (9, 36), 4),
            ((9, 37), (9, 37), 4), ((8, 38), (8, 38), 4.5), ((1, 39), (3, 39), 5), ((5, 39), (9, 39), 5),
            ((1, 40), (1, 40), 5), ((2, 41), (2, 41), 5.5), ((1, 42), (5, 42), 6), ((7, 42), (9, 42), 6),
            ((9, 43), (9, 43), 6), ((8, 44), (8, 44), 6.5), ((1, 45), (9, 45), 7), ((1, 46), (3, 46), 7),
            ((1, 47), (3, 47), 7)],
        # 엇갈리는 자리의 공중 칸 (땅 칸 위에 겹쳐 놓는 판)
        "decks": [{
            "layout": [
                "..........",  # 47
                "..........",  # 46
                "..........",  # 45
                "..........",  # 44
                "..........",  # 43
                "..........",  # 42
                "..........",  # 41
                "..........",  # 40
                "..........",  # 39
                "..........",  # 38
                "..........",  # 37
                "..........",  # 36
                "..........",  # 35
                "..........",  # 34
                "..........",  # 33
                "..........",  # 32
                "..........",  # 31
                "..........",  # 30
                "..........",  # 29
                "..........",  # 28
                "..........",  # 27
                "..........",  # 26
                "..........",  # 25
                "..........",  # 24
                "..........",  # 23
                ".....F....",  # 22
                "..........",  # 21
                "..........",  # 20
                "..........",  # 19
                ".....F....",  # 18
                "..........",  # 17
                "..........",  # 16
                "..........",  # 15
                "..........",  # 14
                "..........",  # 13
                "..........",  # 12
                "..........",  # 11
                "..........",  # 10
                "..........",  # 9
                "..........",  # 8
                "..........",  # 7
                "..........",  # 6
                "..........",  # 5
                "..........",  # 4
                "..........",  # 3
                "..........",  # 2
                "..........",  # 1
                "..........",  # 0
            ],
            "levels": [((5, 18), (5, 18), 3), ((5, 22), (5, 22), 3)],
        }],
        "buildings": [{'rect': ((3, 0), (7, 3)), 'dir': 'N'}],
        "starts": [(5, 3, 'N')],
        "crowd_count": 800,
        "spawn_per_second": 90.0,
        "crowd_flow": 12.0,
        "player_start": (5, 4, 'N'),
        "vips": [(5, 13, 'S')],
        # 첫 오르막 가속 / 줄기 B 역방향 / 덩굴 A 가속 / 옆바람 벨트 두 줄 / 점프 오르막 선반 가속
        "conveyors": [((5, 4), (5, 5), 'N', 3.0), ((5, 8), (5, 10), 'N', 3.0), ((5, 15), (5, 17), 'S', 2.0),
            ((5, 23), (5, 25), 'S', 2.0), ((3, 14), (4, 14), 'W', 4.5), ((3, 18), (7, 18), 'E', 4.5, 3),
            ((3, 22), (7, 22), 'W', 4.5, 2), ((3, 26), (5, 26), 'E', 4.5), ((3, 28), (6, 29), 'W', 4.5),
            ((3, 31), (6, 32), 'W', 4.5), ((6, 36), (8, 36), 'E', 3.0), ((6, 39), (8, 39), 'W', 3.0),
            ((2, 42), (4, 42), 'E', 3.0), ((5, 45), (8, 45), 'W', 3.0)],
        "checkpoints": [(5, 4, 'N'), (5, 13, 'N'), (6, 27, 'N'), (5, 36, 'E'), (9, 39, 'W'), (1, 42, 'E'),
            (9, 45, 'W')],
        # 덩굴 A -> 옆바람 동쪽 끝에서 건넘 -> 다시 동쪽 끝으로 옮겨 건넘 -> 점프 오르막
        "solution": [('T', 5, 14, 'W'), ('T', 2, 14, 'N'), ('T', 2, 18, 'E'), ('T', 8, 18, 'N'), ('T', 8, 22, 'W'),
            ('T', 2, 22, 'N'), ('T', 2, 26, 'E'), ('T', 6, 26, 'N'), ('T', 3, 30, 'E'), ('T', 4, 30, 'E'),
            ('T', 6, 30, 'N'), ('T', 3, 33, 'E'), ('T', 4, 33, 'N'), ('T', 4, 36, 'E'), ('T', 9, 36, 'N'),
            ('J', 9, 37), ('T', 9, 39, 'W'), ('J', 5, 39), ('T', 1, 39, 'N'), ('J', 1, 40), ('T', 1, 42, 'E'),
            ('J', 5, 42), ('T', 9, 42, 'N'), ('J', 9, 43), ('T', 9, 45, 'W')],
        "alt_solutions": {
            "stalk": [('T', 5, 26, 'E'), ('T', 6, 26, 'N'), ('T', 3, 30, 'E'), ('T', 4, 30, 'E'), ('T', 6, 30, 'N'),
                     ('T', 3, 33, 'E'), ('T', 4, 33, 'N'), ('T', 4, 36, 'E'), ('T', 9, 36, 'N'), ('J', 9, 37),
                     ('T', 9, 39, 'W'), ('J', 5, 39), ('T', 1, 39, 'N'), ('J', 1, 40), ('T', 1, 42, 'E'),
                     ('J', 5, 42), ('T', 9, 42, 'N'), ('J', 9, 43), ('T', 9, 45, 'W')],
        },
        "time_limit": 300,   # 5 분 안
        "lava": {'delay': 170, 'end_below_goal': 1.5},
    },
    {
        # 1 레벨: 화살표(방향 전환)와 점프만 가르칩니다. 스위치 같은 기믹은 2 레벨부터
        "name": "Escape",
        "title": "1. 첫 탈출 - 화살표와 점프",
        "start_dir": "N",
        "layout": [
            # x: 0         1         2
            #    012345678901234567890
            "............GGG......",  # 30  출구 (4 층)
            "............GGG......",  # 29
            ".............^.......",  # 28  계단 4
            ".............^.......",  # 27
            ".............F.......",  # 26
            ".....................",  # 25  점프 3: 출구 앞 틈
            ".............F.......",  # 24
            "............FFFFFFFFF",  # 23  광장 (3 층)
            "............FFFWWWFFF",  # 22
            "............FFFFFFFFF",  # 21
            "............FFFFFFWFF",  # 20
            "............FFFFFFFFF",  # 19
            "................F....",  # 18
            ".....................",  # 17  점프 2: 꺾은 직후 틈
            "................F....",  # 16
            "................F....",  # 15
            ".....FFFF.FFF.FFF....",  # 14  점프 1: 직선 위 틈 두 개 (3 층)
            ".....F...............",  # 13
            ".....^...............",  # 12  계단 3
            ".....^...............",  # 11
            ".....FFFFF...........",  # 10  S자 (2 층)
            ".........F...........",  # 9
            ".........^...........",  # 8   계단 2
            ".........^...........",  # 7
            "..FFFFFFFF...........",  # 6   첫 꺾기 (1 층)
            "..F..................",  # 5
            "..^..................",  # 4   계단 1
            "..^..................",  # 3
            "..F..................",  # 2   시작 (0 층)
            "..S..................",  # 1
            "..S..................",  # 0
        ],
        # 층 지정: ((x0, y0), (x1, y1), 층) 사각형, 뒤에 적은 것이 앞의 것을 덮음
        "levels": [
            ((2, 5), (9, 6), 1), ((9, 7), (9, 8), 1),
            ((5, 9), (9, 10), 2), ((5, 11), (5, 12), 2),
            ((5, 13), (20, 28), 3),
            ((12, 29), (14, 30), 4),
        ],
        # 부활 지점: (x, y, 진행 방향)
        "checkpoints": [(9, 9, "N"), (5, 13, "N"), (16, 15, "N"), (13, 21, "N")],
        "solution": [
            ("T", 2, 6, "E"),
            ("T", 9, 6, "N"), ("T", 9, 10, "W"), ("T", 5, 10, "N"),
            ("T", 5, 14, "E"), ("J", 8, 14), ("J", 12, 14),
            ("T", 16, 14, "N"), ("J", 16, 16),
            ("T", 16, 20, "W"), ("T", 13, 20, "N"), ("J", 13, 24),
        ],
    },
    {
        # 2 레벨: 0층에서 출발한 A 무리에 건물에서 대피해 나오는 B, C 무리가 광장 두 곳에서 합류하며 5층 출구까지 오르는 다층 맵
        #   A: 가속 컨베이어 -> 옆으로 미는 회랑 -> 계단 -> 광장 1
        #   B: 왼쪽 아래 3층 건물 안에서 나타나 북쪽 출입구로 쏟아져 나옴 -> A 회랑 위를 지나는 다리 -> 계단 두 번 -> 광장 1에서 A 와 합류
        #   광장 1 -> 빠른 길(컨베이어 + 점프 + 높은 점프) 또는 느린 길(거슬러 오르는 컨베이어 + 계단) -> 광장 2
        #   C: 광장 2 서쪽 건물에서 나옴 -> 구덩이 점프 -> 세 무리 합류
        #   광장 2 -> 계단 -> 고가 계단 -> 광장 2 북쪽 줄 위를 지나는 4층 고가(안쪽으로 미는 컨베이어, 밀리면 광장 2로 떨어짐) -> 계단 -> 높은 점프 -> 출구
        #   고가·마지막 다리·출구는 광장 2(2층)보다 8 m 이상 높여 광장의 높은 점프 줍기로 한 번에 오르지 못하게 함
        #   대피 건물: 블록(B) 벽과 지붕(데크의 B 판)으로 덮인 한 층 높이 상자. 안쪽 S 칸이 군중이 나타나는 곳이고 출입구는 하나
        "name": "Escape02",
        "title": "2. 합류",
        "layout": [
            # x: 0         1         2
            #    01234567890123456789012345
            "............GGG...........",  # 43  출구 (6층)
            ".........FFFGGG...........",  # 42  마지막 높은 점프 (5층)
            ".........^..GGG...........",  # 41
            ".........^................",  # 40  8 마지막 계단
            ".........F.............F..",  # 39
            "..BBBBBB...............F..",  # 38  7 고가 순환로 (3층 계단 -> 4층 데크) 시작
            "..BSSSSBFFFFFFFFFFFFFFF^..",  # 37
            "..BSSSSBFFFWFF.FFFFFFFF^..",  # 36
            "..BSSSSFFFFFFF.FFFFFFFFF..",  # 35  C 건물 출입구 -> 광장 2, 구덩이 점프
            "..BSSSSBFFFFFFFFFWFFFFF...",  # 34
            "..BSSSSBFFFFFFFFFWFFFFF...",  # 33
            "..BBBBBBFFFFFFFFFFFFFFF...",  # 32  6 광장 2 (2층)
            "...........^.......F......",  # 31
            "...........^.......F......",  # 30  5-a 계단 / 5-b 높은 점프
            "...........F.......F......",  # 29
            "...........F.......F......",  # 28
            "...........F..............",  # 27  5-b 점프 틈
            "...........F.......F......",  # 26
            "...........F.......F......",  # 25
            "...........F.......F......",  # 24  5 두 갈래: 느린 길(x11) / 빠른 길(x19)
            "..........FFFFFFFFFFF.....",  # 23
            "..........FFFFFFFFFFF.....",  # 22
            "..........FFFFFFFFFFF.....",  # 21
            "..........FWFFWWFFFFF.....",  # 20
            "..........FFFFFFFFFFF.....",  # 19
            "..........FFFFFFFFFFF.....",  # 18
            "..........FFFFFFFFFFF.....",  # 17
            "..........FFFFFFFFFFF.....",  # 16  4 광장 1 (1층)
            "..........v..^............",  # 15
            "..........v..^............",  # 14  A 계단 / B 내려오는 계단
            "..FFFFFFFFFFFF............",  # 13
            "..FFFFFFFFFFFF............",  # 12
            "..FFFFFFFFFFFF............",  # 11  2 A 회랑 (옆으로 미는 컨베이어, 위로 B 다리와 계단이 지남)
            "..F.......................",  # 10
            "..F.......................",  # 9
            "..F...BBBBFBB.............",  # 8  B 건물 출입구 -> 다리 (3층)
            "..F...BSSSSSB.............",  # 7
            "..F...BSSSSSB.............",  # 6
            "..F...BSSSSSB.............",  # 5
            "..F...BSSSSSB.............",  # 4
            "..F...BSSSSSB.............",  # 3
            "..F...BBBBBBB.............",  # 2  A 가속 컨베이어 / B 건물 (3층)
            "..S.......................",  # 1
            "..S.......................",  # 0  A 시작(0층)
        ],
        "levels": [
            ((6, 2), (12, 8), 3), ((10, 14), (10, 15), 1), ((10, 16), (20, 23), 1), ((11, 24), (11, 31), 1),
            ((19, 24), (19, 26), 1), ((19, 28), (19, 29), 1), ((19, 30), (19, 31), 2), ((2, 32), (22, 34), 2),
            ((2, 35), (13, 36), 2), ((15, 35), (23, 36), 2), ((2, 37), (23, 37), 2), ((2, 38), (7, 38), 2),
            ((23, 38), (23, 39), 3), ((9, 39), (9, 41), 4), ((12, 41), (14, 43), 6), ((9, 42), (11, 42), 5),
        ],
        # 공중 데크: 지상 칸 위에 떠 있는 바닥 판(아래 바닥과 겹칠 수 있음). 표기와 층 지정은 지상과 같음
        "decks": [
            {
                "layout": [
                    # x: 0         1         2
                    #    01234567890123456789012345
                    "..........................",  # 43
                    "..........................",  # 42
                    "..........................",  # 41
                    "..........................",  # 40
                    "..........................",  # 39
                    ".........FFFFFFFFFFFF<<...",  # 38  고가 계단 (3층 -> 4층)
                    "...BBBB..FFFFFFFFFFFFFF...",  # 37
                    "...BBBB...................",  # 36
                    "...BBBBB..................",  # 35
                    "...BBBB...................",  # 34
                    "...BBBB...................",  # 33
                    "..........................",  # 32
                    "..........................",  # 31
                    "..........................",  # 30
                    "..........................",  # 29
                    "..........................",  # 28
                    "..........................",  # 27
                    "..........................",  # 26
                    "..........................",  # 25
                    "..........................",  # 24
                    "..........................",  # 23
                    "..........................",  # 22
                    "..........................",  # 21
                    "..........................",  # 20
                    "..........................",  # 19
                    "..........................",  # 18
                    "..........................",  # 17
                    "..........................",  # 16
                    "..........................",  # 15
                    "..........................",  # 14
                    "..........F...............",  # 13
                    "..........v...............",  # 12
                    "..........v...............",  # 11
                    "..........F...............",  # 10
                    "..........F...............",  # 9
                    "..........B...............",  # 8
                    ".......BBBBB..............",  # 7
                    ".......BBBBB..............",  # 6
                    ".......BBBBB..............",  # 5
                    ".......BBBBB..............",  # 4
                    ".......BBBBB..............",  # 3
                    "..........................",  # 2
                    "..........................",  # 1
                    "..........................",  # 0
                ],
                "levels": [
                    ((7, 3), (11, 7), 4), ((10, 8), (10, 8), 4), ((10, 9), (10, 10), 3), ((10, 11), (10, 13), 2),
                    ((3, 33), (6, 34), 3), ((3, 35), (7, 35), 3), ((3, 36), (6, 37), 3), ((9, 37), (22, 38), 4), ((21, 38), (22, 38), 3),
                ],
            },
        ],
        # 군중 시작점: (x, y, 진행 방향). 모든 무리가 같은 명령 배치로 골에 닿아야 함
        "starts": [(2, 0, 'N'), (10, 3, 'N'), (4, 35, 'E')],
        # 컨베이어: ((x0, y0), (x1, y1), 흐름 방향, 속도 m/s[, 층]). 위아래로 바닥이 겹친 칸이면 층을 적음
        "conveyors": [
            ((2, 2), (2, 8), 'N', 3.0), ((6, 11), (9, 13), 'S', 1.5), ((12, 18), (16, 18), 'E', 2.0),
            ((17, 18), (17, 21), 'N', 2.0), ((13, 22), (17, 22), 'W', 2.0), ((12, 19), (12, 22), 'S', 2.0),
            ((19, 24), (19, 26), 'N', 3.0), ((11, 24), (11, 29), 'S', 1.5), ((9, 32), (12, 33), 'E', 2.0, 2),
            ((16, 35), (18, 35), 'W', 1.0), ((13, 37), (17, 38), 'S', 0.8, 4),
        ],
        "checkpoints": [
            (2, 10, 'N'), (10, 9, 'N'), (19, 16, 'N'), (19, 28, 'N'), (11, 24, 'N'), (19, 33, 'N'), (23, 38, 'W'),
            (9, 39, 'N'),
        ],
        "solution": [
            ('T', 2, 13, 'E'), ('T', 13, 13, 'N'), ('T', 13, 16, 'E'), ('T', 10, 16, 'E'), ('T', 19, 16, 'N'),
            ('J', 19, 26), ('H', 19, 29), ('J', 13, 35), ('T', 19, 35, 'E'), ('T', 23, 35, 'N'), ('T', 23, 38, 'W'),
            ('T', 9, 38, 'N'), ('T', 9, 42, 'E'), ('H', 11, 42),
        ],
    },
]


# --------------------------------------------------------------------------- #

def parse_layer(level, layout, levels, deck):
    """한 레이어(지상 또는 공중 데크)의 문자열 레이아웃을 칸 사전 {(x, y): 칸} 으로 읽고 계단을 짝지음."""
    name = level["name"]
    width = len(level["layout"][0])
    rows = len(level["layout"])
    if len(layout) != rows or any(len(row) != width for row in layout):
        raise SystemExit(f"{name}: every layout row must be {width} wide and there must be {rows} rows")

    def floor_level(x, y):
        result = 0
        for (x0, y0), (x1, y1), lv in levels:
            if min(x0, x1) <= x <= max(x0, x1) and min(y0, y1) <= y <= max(y0, y1):
                result = lv
        return result

    cells = {}
    for r, row in enumerate(layout):
        y = rows - 1 - r
        for x, kind in enumerate(row):
            if kind == ".":
                continue
            base = floor_level(x, y) * LEVEL_HEIGHT
            if kind in STAIR_CHARS:
                cells[(x, y)] = {"type": "T", "dir": STAIR_CHARS[kind], "base": base, "rise": LEVEL_HEIGHT, "deck": deck}
            elif kind in Grid.MATERIALS:
                cells[(x, y)] = {"type": kind, "height": base, "deck": deck}
            else:
                raise SystemExit(f"{name}: unknown cell type '{kind}' at ({x}, {y})")

    # 계단: 같은 방향의 계단 칸 두 개가 한 계단. 아래 칸 앞과 위 칸 뒤의 높이가 맞는지 검사
    stairs = []
    seen = set()
    for (x, y), c in sorted(cells.items()):
        if c["type"] != "T" or (x, y) in seen:
            continue
        dx, dy = DIRS[c["dir"]]
        if cells.get((x - dx, y - dy), {}).get("type") == "T" and cells[(x - dx, y - dy)]["dir"] == c["dir"]:
            continue  # 아래 칸부터 시작
        upper = (x + dx, y + dy)
        if cells.get(upper, {}).get("type") != "T" or cells[upper]["dir"] != c["dir"] or cells[upper]["base"] != c["base"]:
            raise SystemExit(f"{name}: stairs at ({x}, {y}) must be two cells long in the same direction and level")
        for i, key in enumerate(((x, y), upper)):
            cells[key]["step"] = i
            cells[key]["height"] = c["base"] + c["rise"] * (i + 0.5) / 2
            seen.add(key)
        stairs.append({"cells": [(x, y), upper], "dir": c["dir"], "base": c["base"], "rise": c["rise"], "deck": deck})
    return cells, stairs


def parse_layout(level):
    """지상 레이아웃과 공중 데크(decks)를 읽어 {(x, y): [칸, ...]} 으로 합침. 한 칸 위치에 높이가 다른 바닥이 여러 개 있을 수 있음."""
    name = level["name"]
    width = len(level["layout"][0])
    rows = len(level["layout"])
    layers = [parse_layer(level, level["layout"], level["levels"], False)]
    for deck in level.get("decks", []):
        layers.append(parse_layer(level, deck["layout"], deck["levels"], True))

    cells = {}
    stairs = []
    for layer_cells, layer_stairs in layers:
        for key, c in layer_cells.items():
            cells.setdefault(key, []).append(c)
        stairs += layer_stairs

    # 건물: 벽(지상 B, 한 층 높이)과 출입구는 지상 레이아웃에 그림. 벽이 아닌 칸(안쪽·출입구) 위에 지붕 판(B 데크)을
    # 벽 꼭대기 높이로 얹어 위가 막힌 상자로 만듦
    for building in level.get("buildings", []):
        (x0, y0), (x1, y1) = building["rect"]
        keys = [(x, y) for x in range(min(x0, x1), max(x0, x1) + 1) for y in range(min(y0, y1), max(y0, y1) + 1)]
        floor = max(c["height"] for k in keys for c in cells.get(k, []) if not c["deck"])
        for key in keys:
            if not any(c["type"] == "B" and not c["deck"] for c in cells.get(key, [])):
                cells.setdefault(key, []).append({"type": "B", "height": floor + LEVEL_HEIGHT, "deck": True})

    # 같은 위치에 겹친 칸: 아래가 걷는 바닥이면 위 판 밑면까지 사람이 지나갈 높이(HEADROOM)가 있어야 하고,
    # 아래가 벽이면 위 판과 부피가 겹치지만 않으면 됨(벽 위에 판이 얹힘)
    for key, stack in cells.items():
        stack.sort(key=cell_bottom)
        for lower, upper in zip(stack, stack[1:]):
            gap = cell_bottom(upper) - cell_top(lower)
            if gap < (HEADROOM if walkable(lower) else 0.0) - 0.01:
                raise SystemExit(f"{name}: cells overlap at {key} without enough room between them")

    # 계단 앞뒤 바닥이 계단의 아래/위 높이와 맞는지 검사
    for st in stairs:
        (x, y), _ = st["cells"]
        dx, dy = DIRS[st["dir"]]
        for key, height in (((x - dx, y - dy), st["base"]), ((x + 2 * dx, y + 2 * dy), st["base"] + st["rise"])):
            near = [c for c in cells.get(key, []) if c["type"] != "T"]
            if near and not any(abs(c["height"] - height) < 0.01 for c in near):
                raise SystemExit(f"{name}: floor next to stairs ({x}, {y}) at {key} is not at the stair's level")
    return width, rows, cells, stairs


def cell_top(cell):
    """칸이 차지하는 가장 높은 곳(벽은 벽 꼭대기, 계단은 위 끝)."""
    if cell["type"] == "T":
        return cell["base"] + cell["rise"] * (cell["step"] + 1) / 2
    if cell["type"] == "W":
        return cell["height"] + Grid.WALL_HEIGHT
    if cell["type"] == "B" and not cell["deck"]:
        return cell["height"] + LEVEL_HEIGHT
    return cell["height"]


def cell_bottom(cell):
    """칸이 차지하는 가장 낮은 곳. 지상 칸은 땅속까지 기둥이고, 공중 데크는 바닥 아래 DECK_THICKNESS 두께의 판."""
    if not cell["deck"]:
        return -math.inf
    floor = cell["base"] if cell["type"] == "T" else cell["height"]
    return floor - DECK_THICKNESS


def edge_height(cell, d, entering):
    """진행 방향 d 로 칸에 들어갈 때(entering) 또는 나올 때의 발 높이. 계단을 옆으로 지나가면 None."""
    if cell["type"] != "T":
        return cell["height"]
    sd = DIRS[cell["dir"]]
    low = cell["base"] + cell["rise"] * cell["step"] / 2
    high = low + cell["rise"] / 2
    if d == sd:
        return low if entering else high
    if d == (-sd[0], -sd[1]):
        return high if entering else low
    return None


def blocks(cell, foot):
    """발 높이 foot 에서 걷는 사람이 이 칸에 부딪히는지(사람 키 PERSON_HEIGHT 만큼의 몸이 칸과 겹치는지)."""
    return cell_bottom(cell) < foot + PERSON_HEIGHT and cell_top(cell) > foot + 0.01


def walkable(cell):
    return cell["type"] in ("F", "S", "G", "T")


def unique_floor(level, cells, x, y, what):
    floors = [c for c in cells.get((x, y), []) if walkable(c)]
    if len(floors) != 1:
        raise SystemExit(f"{level['name']}: {what} at ({x}, {y}) needs exactly one floor there, found {len(floors)}")
    return floors[0]


def find_floor(level, cells, x, y, lv, what):
    """(x, y) 의 걷기 가능 칸. lv 가 있으면 그 층 높이의 칸, 없으면 하나뿐인 칸."""
    if lv is None:
        return unique_floor(level, cells, x, y, what)
    for c in cells.get((x, y), []):
        if walkable(c) and c["type"] != "T" and abs(c["height"] - lv * LEVEL_HEIGHT) < 0.01:
            return c
    raise SystemExit(f"{level['name']}: {what} at ({x}, {y}) has no floor at level {lv}")


def level_starts(level, cells):
    """군중 시작점 [(칸 위치, 칸, 진행 방향)]. starts 가 없으면 첫 S 칸과 start_dir."""
    if "starts" in level:
        result = []
        for x, y, d in level["starts"]:
            c = unique_floor(level, cells, x, y, "start")
            if c["type"] != "S":
                raise SystemExit(f"{level['name']}: start ({x}, {y}) is not an S cell")
            result.append(((x, y), c, d))
        return result
    key = sorted(k for k, stack in cells.items() if any(c["type"] == "S" for c in stack))[0]
    return [(key, next(c for c in cells[key] if c["type"] == "S"), level["start_dir"])]


def jump_landing(cells, pos, d, distance, foot):
    """엔진(FCrowdProcessors BeginJump)과 같은 착지: distance 칸 앞 칸에서 발 높이 위아래 JUMP_REACH 안의 가장 가까운 바닥."""
    pos = (pos[0] + distance * d[0], pos[1] + distance * d[1])
    floors = [c for c in cells.get(pos, []) if walkable(c) and abs(c["height"] - foot) <= JUMP_REACH]
    return pos, min(floors, key=lambda c: abs(c["height"] - foot), default=None)


def jump_hits_wall(cells, pos, d, distance, foot, land, high):
    """엔진 BeginJump 의 포물선(칸 중심에서 도약, 꼭대기는 기본 높이·건너는 칸·착지 바닥보다 JUMP_CLEARANCE 위,
    그래도 건너는 칸의 앞뒤 면·착지 칸 앞면을 못 넘으면 꼭대기를 0.5 m 씩 올림)이
    건너는 칸이나 착지 칸의 앞면에 부딪히는지. 부딪히면 그 칸 위치, 아니면 None.
    엔진은 공중 이동이 벽에 막히므로, 부딪히면 그 앞면을 따라 떨어짐."""
    apex = max(HIGH_JUMP_HEIGHT if high else JUMP_HEIGHT, land - foot + JUMP_CLEARANCE)
    faces = []
    for step in range(1, distance):
        key = (pos[0] + step * d[0], pos[1] + step * d[1])
        tops = [cell_top(c) for c in cells.get(key, []) if not c["deck"] and abs(cell_top(c) - foot) <= JUMP_REACH]
        if tops:
            apex = max(apex, max(tops) - foot + JUMP_CLEARANCE)
            faces += [((step - 0.5) * CELL, max(tops) - foot), ((step + 0.5) * CELL, max(tops) - foot)]
    faces.append(((distance - 0.5) * CELL, land - foot))
    for _ in range(32):
        rise = math.sqrt(2.0 * CROWD_GRAVITY * apex)
        flight = rise / CROWD_GRAVITY + math.sqrt(2.0 * max(apex - (land - foot), 0.0) / CROWD_GRAVITY)
        times = [flight * along / (distance * CELL) for along, _ in faces]
        if all(rise * t - 0.5 * CROWD_GRAVITY * t * t >= h + 0.1 for t, (_, h) in zip(times, faces)):
            break
        apex += 0.5
    rise = math.sqrt(2.0 * CROWD_GRAVITY * apex)
    flight = rise / CROWD_GRAVITY + math.sqrt(2.0 * max(apex - (land - foot), 0.0) / CROWD_GRAVITY)
    speed = distance * CELL / flight
    for step in range(1, distance + 1):
        key = (pos[0] + step * d[0], pos[1] + step * d[1])
        t = (step - 0.5) * CELL / speed
        height = foot + rise * t - 0.5 * CROWD_GRAVITY * t * t
        # 지상 칸은 땅속까지 기둥이라 앞면 꼭대기보다 낮으면 부딪힘. 공중 데크 판은 판 두께 안을 지날 때만
        for c in cells.get(key, []):
            top = cell_top(c)
            if (height < top - 0.01) and (not c["deck"] or height > cell_bottom(c)):
                return key
    return None


def conveyor_flow(level, pos, height):
    """(x, y) 칸, 바닥 높이 height 에서 컨베이어가 미는 속도 (vx, vy) m/s. 층을 적은 컨베이어는 그 층 높이에서만."""
    for (x0, y0), (x1, y1), direction, speed, *lv in level.get("conveyors", []):
        if (min(x0, x1) <= pos[0] <= max(x0, x1) and min(y0, y1) <= pos[1] <= max(y0, y1)
                and (not lv or abs(lv[0] * LEVEL_HEIGHT - height) < 0.01)):
            return (DIRS[direction][0] * speed, DIRS[direction][1] * speed)
    return (0.0, 0.0)


def simulate_one(level, cells, commands, start, timeline=None, lane=0.0, walk_speed=CROWD_WALK_SPEED):
    """시작점 하나에서 한 줄로 걷는 군중을 흉내 냅니다. 골에 닿으면 지나간 칸 수, 아니면 실패 이유.
    timeline 목록을 주면 칸에 닿은 대략의 시각(초)과 발 높이를 차례로 담음.
    lane 은 칸 가운데에서 진행 방향 왼쪽으로 벗어난 거리(m), walk_speed 는 그 사람의 걷기 속도(m/s).
    옆으로 미는 컨베이어에서는 이 둘로 밀린 거리를 재어, 칸 경계를 넘으면 옆 칸으로 옮기고 바닥이 없으면 떨어짐으로 봄."""
    pos, here, d = start[0], start[1], DIRS[start[2]]
    t = 0.0
    side = lane
    if timeline is not None:
        timeline.append((t, here["height"], pos))
    for steps in range(1, 1000):
        cmd = commands.get(pos)
        if cmd and cmd[0] == "T":
            if DIRS[cmd[3]] != d:
                side = lane   # 꺾으면 새 진행 방향 기준으로 다시 자기 차선
            d = DIRS[cmd[3]]
        if cmd and cmd[0] in ("J", "H"):
            # 점프: Jump 는 2칸 앞, 높은 점프는 3칸 앞에 착지. 사이 칸은 넘고, 착지 바닥은 한 층 위아래까지 찾음
            distance = JUMP_CELLS if cmd[0] == "J" else HIGH_JUMP_CELLS
            takeoff = pos
            pos, nxt = jump_landing(cells, pos, d, distance, here["height"])
            if nxt is None:
                return f"{'jump' if cmd[0] == 'J' else 'high jump'} lands on no floor at {pos}"
            hit = jump_hits_wall(cells, takeoff, d, distance, here["height"], nxt["height"], cmd[0] == "H")
            if hit is not None:
                # 기존 맵을 막지 않도록 실패 대신 경고로 남김 (main 이 레벨마다 출력)
                JUMP_WARNINGS.setdefault(level["name"], set()).add(
                    f"{'jump' if cmd[0] == 'J' else 'high jump'} from {takeoff} likely hits the side of {hit} before landing")
            t += distance * JUMP_SECONDS_PER_CELL
        else:
            out_h = edge_height(here, d, False)
            pos = (pos[0] + d[0], pos[1] + d[1])
            if out_h is None:
                return f"walked off the side of stairs into {pos}"
            nxt = next((c for c in cells.get(pos, []) if c["type"] != "W" and edge_height(c, d, True) is not None
                        and abs(edge_height(c, d, True) - out_h) < 0.01), None)
            if nxt is None:
                if any(blocks(c, out_h) for c in cells.get(pos, [])):
                    return f"hit a wall or a step at {pos}"
                return f"fell at {pos}"
            if nxt["type"] == "T":
                rising = DIRS[nxt["dir"]] == d
                t += CELL_SECONDS / (STAIRS_UP_SPEED_SCALE if rising else STAIRS_DOWN_SPEED_SCALE)
            else:
                # 컨베이어: 흐름의 진행 방향 성분만큼 빨라지거나 느려짐
                walk = CELL / CELL_SECONDS
                flow = conveyor_flow(level, pos, nxt["height"])
                along = flow[0] * d[0] + flow[1] * d[1]
                if walk + along < 0.5:
                    return f"conveyor at {pos} pushes the crowd back"
                t += CELL / (walk + along)
                # 옆으로 미는 흐름: 이 칸을 건너는 동안(칸 크기 / 걷기 속도) 왼쪽(+)/오른쪽(-)으로 밀림
                # 이 칸에 방향 전환 명령이 있으면 들어서자마자 꺾으므로 꺾은 방향 기준으로 봄
                turn = commands.get(pos)
                heading = DIRS[turn[3]] if turn and turn[0] == "T" else d
                left = (-heading[1], heading[0])
                lateral = flow[0] * left[0] + flow[1] * left[1]
                if abs(lateral) > 0.01:
                    side += lateral * CELL / max(walk_speed + along, 0.5)
                    while abs(side) > CELL / 2:
                        step = 1 if side > 0 else -1
                        beside = (pos[0] + left[0] * step, pos[1] + left[1] * step)
                        floor = next((c for c in cells.get(beside, []) if c["type"] in ("F", "S", "G")
                                      and abs(c["height"] - nxt["height"]) < 0.01), None)
                        if floor is None:
                            if any(blocks(c, nxt["height"]) for c in cells.get(beside, [])):
                                side = step * (CELL / 2 - CROWD_AGENT_RADIUS)   # 벽에 붙어 미끄러짐
                                break
                            return f"conveyor at {pos} pushes the crowd off the edge into {beside}"
                        pos, nxt, side = beside, floor, side - step * CELL
        here = nxt
        if timeline is not None:
            timeline.append((t, here["height"], pos))
        if here["type"] == "G":
            return steps
    return "never reached the goal"


def simulate(level, cells, solution=None, timelines=None):
    """모든 시작점의 군중이 같은 명령 배치로 골에 닿는지 검사. 성공하면 가장 긴 경로의 칸 수.
    timelines 목록을 주면 시작점마다 simulate_one 의 timeline 을 담음."""
    commands = {}
    for cmd in solution if solution is not None else level["solution"]:
        key = (cmd[1], cmd[2])
        if key in commands:
            return f"two commands on {key}"
        floors = [c for c in cells.get(key, []) if walkable(c)]
        if len(floors) != 1 or floors[0]["type"] not in ("F", "S"):
            return f"command on {key} must be on the only floor there, a flat F/S cell"
        commands[key] = cmd
    longest = 0
    for start in level_starts(level, cells):
        timeline = [] if timelines is not None else None
        result = simulate_one(level, cells, commands, start, timeline)
        if timelines is not None:
            timelines.append(timeline)
        if not isinstance(result, int):
            return f"crowd from {start[0]}: {result}"
        longest = max(longest, result)
        # 줄 가장자리를 걷는 사람, 빠르고 느린 사람도 옆으로 미는 컨베이어에서 떨어지지 않아야 함
        edge = CELL / 2 - CROWD_AGENT_RADIUS
        for lane in (-edge, edge):
            for jitter in (-CROWD_WALK_JITTER, CROWD_WALK_JITTER):
                other = simulate_one(level, cells, commands, start, None, lane, CROWD_WALK_SPEED * (1 + jitter))
                if not isinstance(other, int):
                    return f"crowd from {start[0]} (lane {lane:+.1f} m, walk {CROWD_WALK_SPEED * (1 + jitter):.1f} m/s): {other}"
    return longest


def map_path(level):
    return f"Maps/{level['name']}.masset"


def goal_volume(goals, top, prototype_box):
    """골 칸 전체를 덮는 AEscapeGoalVolume. 골에 들어왔을 때의 처리는 아직 비어 있음."""
    xs = [x for x, _ in goals]
    ys = [y for _, y in goals]
    box = copy.deepcopy(prototype_box)
    box["Id"] = Common.new_id()
    box["Name"] = "TriggerBox"
    box["Transform"] = Common.transform(((min(xs) + max(xs) + 1) / 2 * CELL, (min(ys) + max(ys) + 1) / 2 * CELL,
                                         top + GOAL_BOX_HALF_HEIGHT))
    box["BoxExtent"] = {"X": (max(xs) - min(xs) + 1) * CELL / 2, "Y": (max(ys) - min(ys) + 1) * CELL / 2,
                        "Z": GOAL_BOX_HALF_HEIGHT}
    box["ShapeColor"] = {"X": 1.0, "Y": 0.45, "Z": 0.35, "W": 1.0}
    box["AttachParent"] = ""
    return {
        "Class": "AEscapeGoalVolume",
        "Id": Common.new_id(),
        "Name": "Goal",
        "EditorTickable": False,
        "TickGroup": 0,
        "Visible": True,
        "EditorTransformLocked": False,
        "IsSpatiallyLoaded": True,
        "Enabled": True,
        "Components": [box],
        "RootComponent": box["Id"],
    }


_MESH_BOUNDS = {}


def mesh_bounds(mesh_path):
    """메시 애셋(Content 기준 경로)의 로컬 경계 상자 ((최소 x, y, z), (최대 x, y, z)). 꼭짓점 수는 44 바이트 위치의 uint32."""
    if mesh_path not in _MESH_BOUNDS:
        data = (CONTENT / mesh_path).read_bytes()
        count = struct.unpack_from("<I", data, 44)[0]
        v = struct.unpack_from(f"<{count * 3}f", data, 48)
        _MESH_BOUNDS[mesh_path] = ((min(v[0::3]), min(v[1::3]), min(v[2::3])), (max(v[0::3]), max(v[1::3]), max(v[2::3])))
    return _MESH_BOUNDS[mesh_path]


def stairs_bounds():
    return mesh_bounds("One_file_assets/stairs_001.masset")


def fit_mesh_actor(name, mesh_path, center_xy, base_z, yaw, size, collision=True, cast_shadow=True):
    """메시를 늘려 경계 상자가 로컬 축 기준 size (가로 X, 세로 Y, 높이)가 되게 하고, 바닥 가운데를 center_xy, base_z 에 놓음.
    One_file_assets 메시는 원점에서 떨어져 있으므로 그 오프셋을 (yaw 로 돌려) 위치에서 빼 줌."""
    lo, hi = mesh_bounds(mesh_path)
    s = [size[i] / (hi[i] - lo[i]) for i in range(3)]
    cx, cy = (lo[0] + hi[0]) / 2 * s[0], (lo[1] + hi[1]) / 2 * s[1]
    c, sn = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    loc = (center_xy[0] - (c * cx - sn * cy), center_xy[1] - (sn * cx + c * cy), base_z - lo[2] * s[2])
    return Common.static_mesh_actor(name, loc, (0, yaw, 0), s, mesh_path=mesh_path, collision=collision,
                                    cast_shadow=cast_shadow)


# stairs_001 첫 단 코 높이 / 전체 높이 (0.67 / 5)
STAIR_FIRST_STEP = 0.67 / 5.0


def stairs_sink(rise):
    """첫 단 턱을 묻으려고 계단 메시를 아래 바닥보다 내리는 깊이."""
    return rise * STAIR_FIRST_STEP / (1.0 - STAIR_FIRST_STEP)


def stairs_actor(name, center_xy, base_z, direction, width, length, rise):
    """stairs_001 을 폭·길이·높이에 맞게 늘려 경계 상자 바닥 가운데를 center_xy, base_z 에 놓음.
    One_file_assets 메시는 원점에서 떨어져 있으므로 그 오프셋을 위치에서 빼 줌."""
    # 첫 단 턱(전체 높이의 STAIR_FIRST_STEP 비율)을 아래 바닥 밑으로 묻어 턱 없이 오르게 함.
    # 묻은 만큼 높이를 늘려 마지막 단은 위층 높이에 맞춤
    base_z -= stairs_sink(rise)
    rise = rise / (1.0 - STAIR_FIRST_STEP)
    return fit_mesh_actor(name, "One_file_assets/stairs_001.masset", center_xy, base_z, STAIR_YAW[direction],
                          (width, length, rise))


def kit_column(name, x, y, top, low, wall_top=None, wall_yaw=0.0):
    """키트 지형 칸 하나: 위에 DECK_THICKNESS 두께의 platform_003 판, 그 아래 low 까지 PILLAR_INSET 만큼 들인 기둥.
    wall_top 이 있으면 바닥(top) 위 wall_top 까지 wall_001 블록(건물 벽)을 칸 크기로 얹음.
    기둥은 윗면이 평평한 기본 큐브. platform_003 을 세로로 늘리면 윗면 무늬가 같이 늘어나 칸 가운데 높이가 기둥 꼭대기보다
    낮게 읽히고, 격자가 판 바로 아래 층을 막힌 칸이 아니라 계단 바닥으로 잡아 떨어진 군중이 기둥 속에 낌."""
    cx, cy = Grid.cell_center(x, y)
    actors = []
    if wall_top is not None and wall_top - top > 0.01:
        actors.append(fit_mesh_actor(f"{name}_Wall", KIT_WALL, (cx, cy), top, wall_yaw, (CELL, CELL, wall_top - top)))
    slab = min(DECK_THICKNESS, top - low)
    size = CELL - Grid.GAP
    if slab > 0.01:
        actors.append(fit_mesh_actor(name, KIT_TILE, (cx, cy), top - slab, 0.0, (size, size, slab)))
    if top - slab - low > 0.01:
        inner = size - 2 * PILLAR_INSET
        height = top - slab - low
        actors.append(Common.static_mesh_actor(f"{name}_Pillar", (cx, cy, low + height / 2), scale=(inner, inner, height),
                                               material=KIT_PILLAR_MATERIAL))
    return actors


def build_kit_terrain(level, cells, stairs):
    """튜토리얼과 같은 키트 메시 지형. 바닥 칸은 platform_003 판(+ 기둥), 건물 벽(B)은 wall_001 블록, 건물 지붕(B 데크)은 판."""
    bottom = min(c.get("base", c.get("height")) for stack in cells.values() for c in stack) - PILLAR_DEPTH
    # 건물 벽은 출입구 방향이 앞이 되게 돌림 (동서로 나는 건물은 90 도)
    wall_yaw = {}
    for building in level.get("buildings", []):
        (x0, y0), (x1, y1) = building["rect"]
        for x in range(min(x0, x1), max(x0, x1) + 1):
            for y in range(min(y0, y1), max(y0, y1) + 1):
                wall_yaw[(x, y)] = 90.0 if building["dir"] in ("E", "W") else 0.0
    actors = []
    for (x, y), stack in sorted(cells.items()):
        for c in stack:
            prefix = "Deck" if c["deck"] else "Cell"
            level_no = round((c["base"] if c["type"] == "T" else c["height"]) / LEVEL_HEIGHT)
            name = f"{prefix}_{c['type']}_{x}_{y}_L{level_no}"
            low = cell_bottom(c) if c["deck"] else bottom
            if c["type"] == "T":
                # 계단 받침은 계단 아래 바닥 높이 바로 밑까지 올림. 묻힌 계단 메시 바닥(base - sink)에서 멈추면 그 아래 층이
                # 막힌 칸이 되지 못하고 받침 윗면이 계단 밑에 숨은 바닥으로 잡힘
                actors += kit_column(name, x, y, c["base"] - KIT_STAIR_SUPPORT_GAP, low)
            elif c["type"] in ("B", "W") and not c["deck"]:
                actors += kit_column(name, x, y, c["height"], low, cell_top(c), wall_yaw.get((x, y), 0.0))
            elif c["type"] == "B" and (x, y) in wall_yaw:
                # 군중 건물 출입구 위: 튜토리얼처럼 벽과 같은 wall_001 상인방을 얇게 얹어 출입구를 높게 둠
                actors.append(fit_mesh_actor(f"{name}_Lintel", KIT_WALL, Grid.cell_center(x, y), cell_top(c) - KIT_LINTEL,
                                             wall_yaw[(x, y)], (CELL, CELL, KIT_LINTEL)))
            else:
                actors += kit_column(name, x, y, cell_top(c), low)
    for st in stairs:
        (x0, y0), (x1, y1) = st["cells"]
        center = ((x0 + x1 + 1) / 2 * CELL, (y0 + y1 + 1) / 2 * CELL)
        actors.append(stairs_actor(f"Stairs_{x0}_{y0}_L{round(st['base'] / LEVEL_HEIGHT)}", center, st["base"], st["dir"],
                                   CELL - Grid.GAP, 2 * CELL, st["rise"]))
    return actors


def build_terrain(cells, stairs):
    """지상 칸은 큐브 기둥(가장 낮은 바닥 아래까지), 공중 데크 칸은 DECK_THICKNESS 두께의 판, 계단은 그 위에 stairs_001."""
    bottom = min(c.get("base", c.get("height")) for stack in cells.values() for c in stack) - PILLAR_DEPTH
    actors = []
    for (x, y), stack in sorted(cells.items()):
        for c in stack:
            # 계단 칸 기둥은 묻힌 계단 메시 바닥까지만 올려 계단과 면이 겹치지 않게(Z-fighting) 함
            top = c["base"] - stairs_sink(c["rise"]) if c["type"] == "T" else cell_top(c)
            low = cell_bottom(c) if c["deck"] else bottom
            if top - low < 0.01:
                continue
            cx, cy = Grid.cell_center(x, y)
            material = Grid.MATERIALS.get(c["type"], Grid.MATERIALS["F"])
            prefix = "Deck" if c["deck"] else "Cell"
            level = round((c["base"] if c["type"] == "T" else c["height"]) / LEVEL_HEIGHT)
            actors.append(Common.static_mesh_actor(f"{prefix}_{c['type']}_{x}_{y}_L{level}", (cx, cy, (top + low) / 2),
                                                   scale=(CELL - Grid.GAP, CELL - Grid.GAP, top - low), material=material))
    for st in stairs:
        (x0, y0), (x1, y1) = st["cells"]
        center = ((x0 + x1 + 1) / 2 * CELL, (y0 + y1 + 1) / 2 * CELL)
        actors.append(stairs_actor(f"Stairs_{x0}_{y0}_L{round(st['base'] / LEVEL_HEIGHT)}", center, st["base"], st["dir"],
                                   CELL - Grid.GAP, 2 * CELL, st["rise"]))
    return actors


# Time 노드로 무늬를 흘리는 머티리얼. 앞에서부터 있는 것을 씀 (모두 없으면 FALLBACK)
CONVEYOR_MATERIALS = ("Materials/Conveyor.masset", "Materials/Material_1.masset")
CONVEYOR_FALLBACK_MATERIAL = "Materials/Blue.masset"
CONVEYOR_LIFT = 0.02    # 판을 바닥 위로 띄우는 높이 (m)
CONVEYOR_THICKNESS = 0.04


def conveyor_actor(index, rect, direction, speed, floor_top):
    """AEscapeConveyor. 판의 로컬 +X 가 흐름 방향, 판의 XY 크기가 덮는 칸 범위."""
    (x0, y0), (x1, y1) = rect
    xa, xb, ya, yb = min(x0, x1), max(x0, x1), min(y0, y1), max(y0, y1)
    size_x, size_y = (xb - xa + 1) * CELL - Grid.GAP, (yb - ya + 1) * CELL - Grid.GAP
    yaw = {"N": 90.0, "E": 0.0, "S": -90.0, "W": 180.0}[direction]
    along, across = (size_y, size_x) if direction in ("N", "S") else (size_x, size_y)
    center = ((xa + xb + 1) / 2 * CELL, (ya + yb + 1) / 2 * CELL, floor_top + CONVEYOR_LIFT + CONVEYOR_THICKNESS / 2)
    material = next((m for m in CONVEYOR_MATERIALS if (CONTENT / m).exists()), CONVEYOR_FALLBACK_MATERIAL)
    surface = Common.static_mesh_actor("Surface", center, (0.0, yaw, 0.0), (along, across, CONVEYOR_THICKNESS),
                                       material=material, collision=False, cast_shadow=False)["Components"][0]
    surface["Name"] = "Surface"
    return {
        "Class": "AEscapeConveyor",
        "Id": Common.new_id(),
        "Name": f"Conveyor_{index}",
        "EditorTickable": False,
        "TickGroup": 0,
        "Visible": True,
        "EditorTransformLocked": False,
        "IsSpatiallyLoaded": True,
        "FlowSpeed": speed,
        "Enabled": True,
        "Components": [surface],
        "RootComponent": surface["Id"],
    }


def checkpoint_actor(prototype, order, x, y, height, direction):
    actor, _ = Common.remap_ids(copy.deepcopy(prototype))
    actor["Name"] = f"Checkpoint_{order}"
    actor["Order"] = order
    actor["Enabled"] = True
    yaw = {"N": 90.0, "E": 0.0, "S": -90.0, "W": 180.0}[direction]
    cx, cy = Grid.cell_center(x, y)
    for comp in actor["Components"]:
        comp["Transform"] = Common.transform((cx, cy, height + 1.0), (0.0, yaw, 0.0))
        if comp["Class"] == "UBoxComponent":
            comp["BoxExtent"] = {"X": CELL / 2, "Y": CELL / 2, "Z": 1.0}
    return actor


YAWS = {"N": 90.0, "E": 0.0, "S": -90.0, "W": 180.0}
_TEMPLATES = {}   # 한 번 읽은 템플릿 맵 (경로 -> JSON)


def copy_actor(prototype, name):
    actor, _ = Common.remap_ids(copy.deepcopy(prototype))
    actor["Name"] = name
    return actor


def place_components(actor, location, yaw=0.0, lift=None):
    """액터의 모든 컴포넌트를 location 에 놓음(이 맵 형식은 컴포넌트마다 월드 위치를 가짐). lift 는 컴포넌트 이름별 추가 높이."""
    for comp in actor["Components"]:
        z = location[2] + (lift or {}).get(comp["Name"], 0.0)
        comp["Transform"]["Location"] = {"X": location[0], "Y": location[1], "Z": z}
        comp["Transform"]["Rotation"] = {"Pitch": 0.0, "Yaw": yaw, "Roll": 0.0}


def building_spawn_cell(level, cells, building):
    """건물 출입구 칸. 출입구는 건물 테두리에서 벽(B)이 아닌 하나뿐인 칸이고, 출발 방향 쪽 테두리에 있어야 함.
    건물 안쪽은 벽(B)으로 채워, 군중이 안에서 걸려 못 나오는 일이 없게 출입구 칸에서 바로 만듦."""
    (x0, y0), (x1, y1) = building["rect"]
    xa, xb, ya, yb = min(x0, x1), max(x0, x1), min(y0, y1), max(y0, y1)
    doors = [(x, y) for x in range(xa, xb + 1) for y in range(ya, yb + 1)
             if (x in (xa, xb) or y in (ya, yb)) and any(walkable(c) for c in cells.get((x, y), []))]
    if len(doors) != 1:
        raise SystemExit(f"{level['name']}: building {building['rect']} needs exactly one door, found {doors}")
    dx, dy = DIRS[building["dir"]]
    door = doors[0]
    side = {(0, 1): door[1] == yb, (0, -1): door[1] == ya, (1, 0): door[0] == xb, (-1, 0): door[0] == xa}[(dx, dy)]
    if not side:
        raise SystemExit(f"{level['name']}: building {building['rect']} door {door} is not on its '{building['dir']}' side")
    return door


def spawner_actor(prototype, index, level, building, cells, count, per_second, existing=None):
    """건물 출입구 칸에 놓는 ACrowdSpawner. 그 칸에서만 사람을 만들어 곧장 밖으로 나가게 함
    (건물 안쪽에서 만들면 벽에 걸려 못 나오는 사람이 생김)."""
    x, y = building_spawn_cell(level, cells, building)
    floor = unique_floor(level, cells, x, y, "spawner")["height"]
    actor = copy_actor(prototype, f"CrowdSpawner_{index}")
    actor["SpawnOnBeginPlay"] = True
    actor["WaitSwitchTag"] = ""
    actor["Count"] = count
    actor["SpawnRadius"] = 0.0
    if existing is not None:
        # 에디터에서 바꾼 군중 설정 · 인원은 다시 만들 때 덮지 않음 (위치만 출입구로 다시 맞춤)
        actor["Settings"] = copy.deepcopy(existing["Settings"])
        actor["Count"] = existing.get("Count", count)
    else:
        actor["Settings"]["SpawnPerSecond"] = float(per_second)
    actor["Settings"]["MaxAgents"] = max(actor["Settings"].get("MaxAgents", 0), actor["Count"])
    place_components(actor, (*Grid.cell_center(x, y), floor + 1.0), YAWS[building["dir"]])
    return actor


def tail_seconds(level):
    """맨 앞 사람보다 마지막 사람이 늦게 지나가는 시간(초). 건물에서 다 나오는 시간과 좁은 곳을 다 지나는 시간 중 긴 쪽."""
    count = level.get("crowd_count", CROWD_COUNT)
    return max(spawn_seconds(level), count / level.get("crowd_flow", CROWD_FLOW))


def spawn_seconds(level):
    """첫 건물이 모든 인원을 내보내는 데 걸리는 시간(초)."""
    return level.get("crowd_count", CROWD_COUNT) / level.get("spawn_per_second", SPAWN_PER_SECOND)


def pickup_actor(prototype, index, kind, x, y, height):
    actor = copy_actor(prototype, f"Pickup_{kind}_{index}")
    actor["Command"] = COMMAND_PICKUP[kind]
    actor["IconTemplatePath"] = ""
    actor["IconHeight"] = 0.05
    actor["Enabled"] = True
    place_components(actor, (*Grid.cell_center(x, y), height), lift={"IconParticle": 0.05})
    return actor


def recruit_actor(prototype, index, x, y, height, direction, slot):
    actor = copy_actor(prototype, f"Vip_{index}")
    actor["SnapToGrid"] = True
    actor["Enabled"] = True
    actor["VipSlot"] = slot
    place_components(actor, (*Grid.cell_center(x, y), height), YAWS[direction])
    return actor


def timer_actor(prototype, seconds):
    actor = copy_actor(prototype, "StageTimer")
    actor["TimeLimitSeconds"] = float(seconds)
    place_components(actor, (0.0, 0.0, 0.0))
    return actor


HELP_TEMPLATE_MAPS = ("FlowTest0.masset", "FlowTest1.masset", "FlowTestHard.masset")


def help_actor(level, cells):
    """레벨 시작부터 조작법 도움말을 켜는 AHelpTriggerVolume. HELP_TEMPLATE_MAPS 에서 처음 찾은 것을 복사해 플레이어 시작 칸에 둠."""
    for name in HELP_TEMPLATE_MAPS:
        path = CONTENT / "Maps" / name
        try:
            data = Common.read_asset_json(path)
        except (OSError, ValueError, SystemExit):
            continue
        found = next((a for a in data["World"]["PersistentLevel"]["Actors"] if a["Class"] == "AHelpTriggerVolume"), None)
        if found:
            break
    else:
        raise SystemExit(f"no AHelpTriggerVolume to copy in {', '.join(HELP_TEMPLATE_MAPS)}")
    actor = copy_actor(found, "HelpOnStart")
    actor["ShowAllOnLevelStart"] = True
    if "player_start" in level:
        x, y, _ = level["player_start"]
    else:
        (x, y), _, _ = level_starts(level, cells)[0]
    floor = unique_floor(level, cells, x, y, "help")["height"]
    place_components(actor, (*Grid.cell_center(x, y), floor + 2.0), 0.0)
    return actor


def lava_prototype():
    """LAVA_TEMPLATE_MAPS 에서 처음 찾은 ALava."""
    for name in LAVA_TEMPLATE_MAPS:
        path = CONTENT / "Maps" / name
        if path not in _TEMPLATES:
            try:
                _TEMPLATES[path] = Common.read_asset_json(path)
            except (OSError, ValueError):
                _TEMPLATES[path] = None
        data = _TEMPLATES[path]
        found = data and next((a for a in data["World"]["PersistentLevel"]["Actors"] if a["Class"] == "ALava"), None)
        if found:
            return found
    raise SystemExit(f"no ALava to copy in {', '.join(LAVA_TEMPLATE_MAPS)}")


def lava_heights(level, cells):
    """(시작 높이, 끝 높이). 가장 낮은 바닥 아래에서 출발해 제한 시간이 끝날 때 출구 바닥보다 end_below_goal 아래까지."""
    lowest = min(c.get("base", c.get("height")) for stack in cells.values() for c in stack if not c["deck"])
    goal = max(c["height"] for stack in cells.values() for c in stack if c["type"] == "G")
    return lowest - LAVA_START_BELOW, goal - level["lava"]["end_below_goal"]


def lava_at(level, cells, t):
    z0, z1 = lava_heights(level, cells)
    delay, limit = level["lava"]["delay"], level["time_limit"]
    return z0 + (z1 - z0) * min(max((t - delay) / max(limit - delay, 1e-3), 0.0), 1.0)


def lava_actor(prototype, level, cells, width, rows):
    """맵 바닥 전체(외벽 안쪽)를 덮는 ALava. 제한 시간 동안 시작 높이에서 끝 높이까지 오름."""
    z0, z1 = lava_heights(level, cells)
    actor = copy_actor(prototype, "Lava")
    actor["RiseHeight"] = z1 - z0
    actor["StartDelaySeconds"] = float(level["lava"]["delay"])
    surface = actor["Components"][0]
    if KIT:
        # 튜토리얼 용암은 배율을 키운 넓은 바다. 크기·배율·무늬는 그대로 두고 레벨 가운데로만 옮김
        surface["Transform"]["Location"] = {"X": width * CELL / 2, "Y": rows * CELL / 2, "Z": z0}
        return actor
    surface["Transform"] = Common.transform((width * CELL / 2, rows * CELL / 2, z0))
    surface["SizeX"] = width * CELL
    surface["SizeY"] = rows * CELL
    return actor


def grid_depth(cells):
    """격자 층 수. 가장 높은 바닥 위 사람 키 공간(HEADROOM)까지 덮음."""
    top = max(cell_top(c) for stack in cells.values() for c in stack)
    return max(4, math.ceil((top + HEADROOM) / GRID_LAYER_HEIGHT))


def grid_top(cells):
    return grid_depth(cells) * GRID_LAYER_HEIGHT


def enclosure_actors(level, cells, width, rows):
    """레벨을 둘러싸는 외벽 네 장. 용암이 차오르는 웅덩이처럼 보이게 바닥 아래부터 격자 꼭대기(출구 바닥 위)까지.
    외벽은 격자 둘레에 한 칸씩 늘린 고리 칸(grid_ring)을 채워, 격자가 외벽을 막힌 칸으로 읽고 맵 끝에서 군중이
    벽 속으로 걸어 들어가 떨어지지 않고 벽에 막히게 함. 그래서 두께가 칸 크기(ENCLOSURE_THICKNESS = CELL)이고
    높이는 격자 맨 위 층까지 채움(외벽 윗면이 격자 안에 있으면 그 위가 걸을 수 있는 바닥이 됨)."""
    z0, _ = lava_heights(level, cells)
    bottom = z0 - LAVA_START_BELOW
    top = max(max(c["height"] for stack in cells.values() for c in stack if c["type"] == "G"), grid_top(cells))
    t = ENCLOSURE_THICKNESS
    w, h = width * CELL, rows * CELL
    z, sz = (top + bottom) / 2, top - bottom
    walls = [
        ("Enclosure_S", (w / 2, -t / 2), (w + 2 * t, t)),
        ("Enclosure_N", (w / 2, h + t / 2), (w + 2 * t, t)),
        ("Enclosure_W", (-t / 2, h / 2), (t, h)),
        ("Enclosure_E", (w + t / 2, h / 2), (t, h)),
    ]
    if KIT:
        return kit_enclosure(bottom, top, w, h)
    return [Common.static_mesh_actor(name, (x, y, z), scale=(sx, sy, sz), material=Grid.MATERIALS["W"])
            for name, (x, y), (sx, sy) in walls]


KIT_WALL_PANEL = (9.0, 15.0)   # 외벽 wall_001 한 장의 최대 가로 · 높이 (m). 튜토리얼 벽(1.5 배)과 비슷한 크기


def kit_enclosure(bottom, top, w, h):
    """외벽 네 변을 wall_001 판으로 덮음. 판 안쪽 면이 레벨 경계에 오고, 남북 변은 두께만큼 늘려 모서리를 덮음."""
    t = ENCLOSURE_THICKNESS
    # 판 이음매를 격자 층 경계에 맞춤. 층 중간에 이음매(아래 판 윗면)가 있으면 격자가 그 윗면을 고리 칸의 바닥으로 읽어
    # 군중이 벽 속 바닥으로 걸어 들어감. 위에서부터 층 높이 배수로 자름
    step = max(GRID_LAYER_HEIGHT, math.floor(KIT_WALL_PANEL[1] / GRID_LAYER_HEIGHT) * GRID_LAYER_HEIGHT)
    cuts = [top]
    while cuts[-1] - bottom > KIT_WALL_PANEL[1] + 1e-6:
        cuts.append(cuts[-1] - step)
    cuts.append(bottom)
    cuts.reverse()
    rows = [(cuts[r], cuts[r + 1] - cuts[r]) for r in range(len(cuts) - 1)]
    sides = [
        ("S", (-t, -t / 2), (w + t, -t / 2), 0.0),
        ("N", (-t, h + t / 2), (w + t, h + t / 2), 0.0),
        ("W", (-t / 2, 0.0), (-t / 2, h), 90.0),
        ("E", (w + t / 2, 0.0), (w + t / 2, h), 90.0),
    ]
    actors = []
    for side, (ax, ay), (bx, by), yaw in sides:
        length = math.hypot(bx - ax, by - ay)
        count = max(1, math.ceil(length / KIT_WALL_PANEL[0]))
        seg = length / count
        for i in range(count):
            f = (i + 0.5) / count
            center = (ax + (bx - ax) * f, ay + (by - ay) * f)
            for r, (base, panel_h) in enumerate(rows):
                actors.append(fit_mesh_actor(f"Enclosure_{side}_{i}_{r}", KIT_WALL, center, base, yaw,
                                             (seg, t, panel_h)))
    return actors


def check_lava(level, cells):
    """해법들을 늦게(LAVA_CHECK_*) 따라가도 지나는 칸이 용암보다 높은지. 첫 건물의 마지막 사람(tail_seconds 늦게
    지나감)까지 봄. 용암은 발이 표면 아래로 내려간 사람을 지움. 가장 작은 여유(m)와 그 시각·칸을 돌려줌."""
    worst = None
    for solution in [level["solution"], *level.get("alt_solutions", {}).values()]:
        timelines = []
        simulate(level, cells, solution, timelines)
        for i, timeline in enumerate(timelines):
            for t, height, pos in timeline:
                late = t * LAVA_CHECK_TIME_SCALE + LAVA_CHECK_TIME_ADD
                if i < len(level.get("buildings", [])):   # 건물에서 나오는 무리마다 마지막 사람이 늦게 지나감
                    late += tail_seconds(level)
                margin = height - lava_at(level, cells, late)
                if worst is None or margin < worst[0]:
                    worst = (margin, late, pos)
    return worst


def read_template(path):
    """한 번 읽은 맵은 _TEMPLATES 에 두고 다시 씀."""
    if path not in _TEMPLATES:
        _TEMPLATES[path] = Common.read_asset_json(path)
    return _TEMPLATES[path]


def kit_extras(level, cells, width, rows, kit):
    """튜토리얼 맵에서 복사하는 연출 액터: 안개, 클리어 카메라 범위, 건물 출입구의 빛 판 · 점광원, 출구 점광원."""
    actors = kit["World"]["PersistentLevel"]["Actors"]

    def find(cls=None, name=None):
        found = next((a for a in actors if (cls is None or a["Class"] == cls) and (name is None or a["Name"] == name)), None)
        if found is None:
            raise SystemExit(f"{level['name']}: no {cls or name} to copy in {KIT_TEMPLATE_MAP.name}")
        return found

    out = []
    z0, _ = lava_heights(level, cells)
    fog = copy_actor(find("AExponentionFogActor"), "HeightFog")
    fog["Components"][0]["Transform"]["Location"] = {"X": width * CELL / 2, "Y": rows * CELL / 2, "Z": z0 - KIT_FOG_BELOW_LAVA}
    out.append(fog)

    top = max(cell_top(c) for stack in cells.values() for c in stack)
    area = copy_actor(find("AStageClearCameraArea"), "StageClearCameraArea")
    box = area["Components"][0]
    box["Transform"]["Location"] = {"X": width * CELL / 2, "Y": rows * CELL / 2, "Z": top / 2}
    box["BoxExtent"] = {"X": width * CELL / 2, "Y": rows * CELL / 2, "Z": max(top / 2, 1.0)}
    out.append(area)

    def leaf_over_path(center, half, bottom, top):
        """문짝 바닥 사각형(center ± half)이 높이 bottom ~ top 사이에 바닥이 있는 걷기 가능 칸과 겹치는지."""
        for (x, y), stack in cells.items():
            if not any(walkable(c) and bottom - LEVEL_HEIGHT / 2 <= c["height"] <= top for c in stack):
                continue
            cx, cy = Grid.cell_center(x, y)
            if abs(cx - center[0]) < CELL / 2 + half[0] - 0.05 and abs(cy - center[1]) < CELL / 2 + half[1] - 0.05:
                return True
        return False

    def entrance(prefix, glow_name, light_name, blocker_name, face, d, floor, opening, inward, wall=0.0):
        """튜토리얼 출입구 연출 한 벌: 입구 면의 빛 판, 양옆으로 열어 둔 문짝 두 장, 앞의 점광원, 플레이어 막이.
        face 는 입구 면 가운데(x, y), d 는 건물 밖을 향하는 방향, inward 는 빛 판을 면에서 건물 안쪽으로 넣는 거리,
        wall 은 face 바깥에 선 벽 두께(문짝 · 점광원은 벽 바깥면 앞에 둠)."""
        dx, dy = d
        yaw = 0.0 if dy else 90.0
        side = (abs(dy), abs(dx))   # 면을 따라가는 방향
        glow = copy_actor(find(name=glow_name), f"{prefix}Glow")
        glow["Components"][0]["Transform"] = Common.transform(
            (face[0] - dx * inward, face[1] - dy * inward, floor + opening / 2), (0.0, yaw, 0.0),
            (CELL + 0.15, 0.075, opening))
        result = [glow]
        for i, s in enumerate((-1, 1)):
            along = s * (CELL / 2 + CELL / 4)
            center = (face[0] + side[0] * along + dx * (wall + KIT_DOOR_THICKNESS / 2),
                      face[1] + side[1] * along + dy * (wall + KIT_DOOR_THICKNESS / 2))
            # 문짝이 이웃 길 칸 위에 서면 빼 둠. 격자는 충돌을 끈 메시도 지형으로 읽어, 그 칸을 막힌 칸이나 계단으로 잡음
            # (입구 두 개가 붙어 있거나 길이 입구 옆을 지날 때)
            half = (side[0] * CELL / 4 + abs(dx) * KIT_DOOR_THICKNESS / 2, side[1] * CELL / 4 + abs(dy) * KIT_DOOR_THICKNESS / 2)
            if leaf_over_path(center, half, floor, floor + opening):
                continue
            result.append(fit_mesh_actor(
                f"{prefix}Door_{'LR'[i]}", KIT_DOOR, center,
                floor, yaw + (180.0 if s > 0 else 0.0), (CELL / 2, KIT_DOOR_THICKNESS, opening), collision=False))
        light = copy_actor(find(name=light_name), f"{prefix}Light")
        light["Components"][0]["Transform"]["Location"] = {
            "X": face[0] + dx * (wall + KIT_DOOR_LIGHT_OUT), "Y": face[1] + dy * (wall + KIT_DOOR_LIGHT_OUT),
            "Z": floor + KIT_LIGHT_LIFT}
        result.append(light)
        # 플레이어가 입구 안으로 들어가지 못하게 막는 상자(격자는 모양 컴포넌트를 읽지 않아 군중에는 영향 없음)
        # 출구는 플레이어가 들어가야 클리어되므로 blocker_name 을 None 으로 주어 두지 않음
        if blocker_name is not None:
            blocker = copy_actor(find(name=blocker_name), f"{prefix}PlayerBlocker")
            box = blocker["Components"][0]
            box["Transform"] = Common.transform((face[0] - dx * 0.3, face[1] - dy * 0.3, floor + opening / 2), (0.0, yaw, 0.0))
            box["BoxExtent"] = {"X": CELL / 2, "Y": 0.225, "Z": opening / 2}
            result.append(blocker)
        return result

    # 군중 건물 출입구: 출입구 칸 앞면에 빛 판(M_DoorGlow) · 열린 문 · 붉은 점광원. 군중은 출입구 칸에서 나와 빛 판을 지나 나감
    for i, building in enumerate(level.get("buildings", []), start=1):
        x, y = building_spawn_cell(level, cells, building)
        floor = unique_floor(level, cells, x, y, "door")["height"]
        d = DIRS[building["dir"]]
        cx, cy = Grid.cell_center(x, y)
        face = (cx + d[0] * CELL / 2, cy + d[1] * CELL / 2)
        out += entrance(f"Spawn{i}_", "DoorGlow", "DoorLight", "DoorPlayerBlocker", face, d, floor,
                        LEVEL_HEIGHT - KIT_LINTEL, 0.1)
    out += kit_goal_building(level, cells, entrance, width, rows)
    return out


def kit_goal_building(level, cells, entrance, width, rows):
    """출구(G 칸 사각형)를 튜토리얼 출구 방처럼 wall_001 벽 · 지붕으로 덮고, 군중이 들어오는 칸마다 입구(빛 판 M_GoalGlow ·
    열린 문 · 점광원)를 냄. 벽은 사각형 바깥쪽에 KIT_GOAL_WALL_THICKNESS 두께로 세워 이웃 칸 중심을 덮지 않음(격자 영향 없음)."""
    goals = {k for k, stack in cells.items() for c in stack if c["type"] == "G"}
    floor = max(c["height"] for k in goals for c in cells[k] if c["type"] == "G")
    xa, xb = min(x for x, _ in goals), max(x for x, _ in goals)
    ya, yb = min(y for _, y in goals), max(y for _, y in goals)
    t = KIT_GOAL_WALL_THICKNESS
    out = []
    # 변마다 칸 단위로: 바깥 이웃 칸에 출구 바닥 높이로 이어지는 바닥(계단 위 칸 등)이 있으면 입구, 아니면 벽
    sides = {
        "S": [((x, ya), (0, -1)) for x in range(xa, xb + 1)], "N": [((x, yb), (0, 1)) for x in range(xa, xb + 1)],
        "W": [((xa, y), (-1, 0)) for y in range(ya, yb + 1)], "E": [((xb, y), (1, 0)) for y in range(ya, yb + 1)],
    }
    entrances = 0
    for side, items in sides.items():
        for (x, y), (dx, dy) in items:
            cx, cy = Grid.cell_center(x, y)
            face = (cx + dx * CELL / 2, cy + dy * CELL / 2)
            # 벽 조각은 면 바깥 t 두께. 남북 변은 모서리를 덮게 끝 칸에서 t 만큼 늘림
            grow_lo = t if side in ("S", "N") and x == xa else 0.0
            grow_hi = t if side in ("S", "N") and x == xb else 0.0
            length = CELL + grow_lo + grow_hi
            shift = (grow_hi - grow_lo) / 2
            center = (face[0] + dx * t / 2 + (shift if dy else 0.0), face[1] + dy * t / 2)
            yaw = 0.0 if dy else 90.0
            outside = cells.get((x + dx, y + dy), [])
            is_entry = any(walkable(c) and abs(cell_top(c) - floor) < 0.01 for c in outside)
            name = f"Goal_{side}_{x}_{y}"
            if not is_entry:
                # 맵 가장자리 변은 외벽(격자 꼭대기까지)이 아래를 막으므로 그 위부터만 세움 (겹친 면이 깜빡이지 않게)
                on_edge = (x + dx < 0 or x + dx >= width or y + dy < 0 or y + dy >= rows) and "lava" in level
                base = max(floor, grid_top(cells)) if on_edge else floor
                if floor + KIT_GOAL_WALL_HEIGHT - base > 0.01:
                    out.append(fit_mesh_actor(name, KIT_WALL, center, base, yaw, (length, t, floor + KIT_GOAL_WALL_HEIGHT - base)))
                continue
            entrances += 1
            out.append(fit_mesh_actor(f"{name}_Lintel", KIT_WALL, center, floor + KIT_GOAL_OPENING, yaw,
                                      (length, t, KIT_GOAL_WALL_HEIGHT - KIT_GOAL_OPENING)))
            out += entrance(f"Goal{entrances}_", "GoalGlow", "GoalLight", None, face, (dx, dy), floor,
                            KIT_GOAL_OPENING, -0.05, t)
    if entrances == 0:
        raise SystemExit(f"{level['name']}: no walkable cell leads into the goal at its floor height")
    # 지붕: 벽 바깥까지 덮는 platform_003 판
    size_x, size_y = (xb - xa + 1) * CELL + 2 * t, (yb - ya + 1) * CELL + 2 * t
    out.append(fit_mesh_actor("Goal_Roof", KIT_TILE, ((xa + xb + 1) / 2 * CELL, (ya + yb + 1) / 2 * CELL),
                              floor + KIT_GOAL_WALL_HEIGHT, 0.0, (size_x, size_y, KIT_ROOF_THICKNESS)))
    return out


def existing_actors(level):
    """이미 만든 맵(에디터에서 저장했을 수 있음)의 액터 목록. 없으면 빈 목록."""
    path = CONTENT / map_path(level)
    if not path.is_file() or path.stat().st_size <= 1024:
        return []
    return Common.read_asset_json(path)["World"]["PersistentLevel"]["Actors"]


def build_level(level, next_level, template):
    # 에디터에서 바꾼 제한 시간은 다시 만들 때 덮지 않음. 레벨 값 대신 맵의 AStageTimer 값을 쓰고 용암 검사는 경고로만 알림
    timer = next((a for a in existing_actors(level) if a["Class"] == "AStageTimer"), None)
    if timer is not None and "time_limit" in level and abs(timer.get("TimeLimitSeconds", level["time_limit"]) - level["time_limit"]) > 0.01:
        level["time_limit"] = timer["TimeLimitSeconds"]
        level["timer_from_map"] = True
    width, rows, cells, stairs = parse_layout(level)
    result = simulate(level, cells)
    if not isinstance(result, int):
        raise SystemExit(f"{level['name']}: solution does not work: {result}")
    for name, solution in level.get("alt_solutions", {}).items():
        alt = simulate(level, cells, solution)
        if not isinstance(alt, int):
            raise SystemExit(f"{level['name']}: solution '{name}' does not work: {alt}")
    if "lava" in level:
        margin, late, pos = check_lava(level, cells)
        if margin < LAVA_CHECK_CLEARANCE and level.get("timer_from_map"):
            JUMP_WARNINGS.setdefault(level["name"], set()).add(
                f"time limit {level['time_limit']:g}s comes from the map (edited in the editor); lava reaches the solution "
                f"path at {pos} around {late:.0f}s in the slow-play check (clearance {margin:.1f} m)")
        elif margin < LAVA_CHECK_CLEARANCE:
            raise SystemExit(f"{level['name']}: lava reaches the solution path at {pos} around {late:.0f}s "
                             f"(clearance {margin:.1f} m)")

    world = template["World"]
    actors = world["PersistentLevel"]["Actors"]
    # 키트 규격은 조명 · 플레이어(속도 · 점프 · 카메라) · 격자 · 군중 · 용암을 튜토리얼 맵에서 가져옴
    kit = read_template(KIT_TEMPLATE_MAP) if KIT else None
    look = kit if KIT else template
    keep = [copy.deepcopy(a) for a in look["World"]["PersistentLevel"]["Actors"]
            if a["Class"] in ("ADirectionalLightActor", "AAmbientLightActor", "APlayerStart", "AEscapeCharacter")]
    keep, _ = Common.remap_ids({"Actors": keep})
    keep = keep["Actors"]
    proto_checkpoint = next(a for a in actors if a["Class"] == "AEscapeCheckpoint")
    proto_box = next(c for c in proto_checkpoint["Components"] if c["Class"] == "UBoxComponent")

    (sx, sy), start_cell, start_dir = level_starts(level, cells)[0]
    if "player_start" in level:
        # 군중이 건물 안에서 나오는 맵은 플레이어를 건물 밖에 세움: (x, y, 바라볼 방향)
        sx, sy, start_dir = level["player_start"]
        start_cell = unique_floor(level, cells, sx, sy, "player start")
    start_location = (*Grid.cell_center(sx, sy), start_cell["height"] + 1.0)
    start_yaw = {"N": 90.0, "E": 0.0, "S": -90.0, "W": 180.0}[start_dir]
    top = max(cell_top(c) for stack in cells.values() for c in stack)
    for actor in keep:
        if actor["Class"] in ("APlayerStart", "AEscapeCharacter"):
            if actor["Class"] == "AEscapeCharacter":
                actor["AutoPossessPlayer"] = True
            Grid.set_location(actor, start_location)
            if actor["Class"] == "APlayerStart":
                for comp in actor["Components"]:
                    comp["Transform"]["Rotation"]["Yaw"] = start_yaw
        elif actor["Class"] == "ADirectionalLightActor":
            actor["Components"][0]["ShadowDistance"] = max(actor["Components"][0].get("ShadowDistance", 80) if KIT else 80,
                                                           max(width, rows) * CELL)
            actor["Components"][0]["Transform"]["Location"] = {"X": width * CELL / 2, "Y": rows * CELL / 2, "Z": top + 30}

    new_actors = build_kit_terrain(level, cells, stairs) if KIT else build_terrain(cells, stairs)
    if KIT:
        # 튜토리얼 격자(칸 · 층 크기, 점프 화살표 파티클)를 복사하고 크기만 맞춤
        grid = copy_actor(next(a for a in kit["World"]["PersistentLevel"]["Actors"] if a["Class"] == "AEscapeGrid"),
                          "EscapeGrid")
        grid["CellSize"] = CELL
        grid["GridWidth"] = width
        grid["GridHeight"] = rows
    else:
        grid = Grid.grid_actor(width, rows)
    # 격자가 가장 높은 바닥 위 사람 키 공간까지 덮도록 층 수를 정함
    grid["LayerHeight"] = GRID_LAYER_HEIGHT
    grid["GridDepth"] = grid_depth(cells)
    if "lava" in level:
        # 외벽이 있는 레벨은 격자를 둘레로 한 칸씩 넓혀 외벽 칸을 격자 안에 넣음 (enclosure_actors 참고)
        grid["GridOrigin"] = {"X": -CELL, "Y": -CELL, "Z": 0.0}
        grid["GridWidth"] = width + 2
        grid["GridHeight"] = rows + 2
    new_actors.append(grid)
    for order, (x, y, d, *lv) in enumerate(level["checkpoints"], start=1):
        c = find_floor(level, cells, x, y, lv[0] if lv else None, "checkpoint")
        new_actors.append(checkpoint_actor(proto_checkpoint, order, x, y, c["height"], d))
    goals = [(k, c) for k, stack in cells.items() for c in stack if c["type"] == "G"]
    target = (next_level if isinstance(next_level, str) else map_path(next_level)) if next_level else ""
    goal_top = max(c["height"] for _, c in goals)
    new_actors.append(goal_volume([k for k, _ in goals], goal_top, proto_box))
    for i, (rect, direction, speed, *lv) in enumerate(((r[0], r[1]), r[2], r[3], *r[4:]) for r in level.get("conveyors", [])):
        covered = [find_floor(level, cells, x, y, lv[0] if lv else None, "conveyor")
                   for x in range(min(rect[0][0], rect[1][0]), max(rect[0][0], rect[1][0]) + 1)
                   for y in range(min(rect[0][1], rect[1][1]), max(rect[0][1], rect[1][1]) + 1)]
        if any(c["type"] in ("T", "W") or c["height"] != covered[0]["height"] for c in covered):
            raise SystemExit(f"{level['name']}: conveyor {rect} must cover flat floor cells of one height")
        new_actors.append(conveyor_actor(i + 1, rect, direction, speed, covered[0]["height"]))

    def prototype(source, cls):
        found = next((a for a in source["World"]["PersistentLevel"]["Actors"] if a["Class"] == cls), None)
        if found is None:
            raise SystemExit(f"{level['name']}: no {cls} to copy in the template map")
        return found

    # 건물마다 군중 스포너(출입구 칸, 출입구 방향으로 출발). 이미 만든 맵이 있으면 같은 이름 스포너의 설정을 이어 씀
    existing_spawners = {a["Name"]: a for a in existing_actors(level) if a["Class"] == "ACrowdSpawner"}
    for i, building in enumerate(level.get("buildings", []), start=1):
        new_actors.append(spawner_actor(prototype(look, "ACrowdSpawner"), i, level, building, cells,
                                        level.get("crowd_count", CROWD_COUNT),
                                        level.get("spawn_per_second", SPAWN_PER_SECOND),
                                        existing_spawners.get(f"CrowdSpawner_{i}")))
    # 명령 루트: (종류 "J"|"H", x, y)
    for i, (kind, x, y) in enumerate(level.get("pickups", []), start=1):
        c = unique_floor(level, cells, x, y, "pickup")
        new_actors.append(pickup_actor(prototype(template, "AEscapeCommandPickup"), i, kind, x, y, c["height"]))
    # VIP: (x, y, 바라볼 방향). 순서대로 VipSlot 0, 1, ...
    for i, (x, y, d) in enumerate(level.get("vips", [])):
        c = unique_floor(level, cells, x, y, "vip")
        new_actors.append(recruit_actor(prototype(template, "AEscapeRecruit"), i + 1, x, y, c["height"], d, i))
    if "time_limit" in level:
        new_actors.append(timer_actor(prototype(template, "AStageTimer"), level["time_limit"]))
    if level.get("help_on_start"):
        new_actors.append(help_actor(level, cells))
    if "lava" in level:
        new_actors.append(lava_actor(prototype(kit, "ALava") if KIT else lava_prototype(), level, cells, width, rows))
        new_actors += enclosure_actors(level, cells, width, rows)
    if KIT:
        new_actors += kit_extras(level, cells, width, rows, kit)

    # World Settings 는 템플릿(Escape.masset, HUD 가 옛 AGameHUD)이 아니라, 이미 만든 맵이 있으면 그 맵 것을 이어 씀.
    # 에디터에서 바꾼 World Settings 가 다시 만들 때 덮이지 않게 함. 처음 만들 때만 템플릿을 쓰고 HUD 는 AGameplayHUD 로 바꿈
    existing = CONTENT / map_path(level)
    if existing.is_file() and existing.stat().st_size > 1024:
        settings = copy.deepcopy(Common.read_asset_json(existing)["World"]["WorldSettings"])
    else:
        settings = copy.deepcopy(world["WorldSettings"])
        settings["HUDClass"] = GAMEPLAY_HUD
    settings["DefaultTargetMap"] = target
    settings["DefaultTransitionMode"] = 0

    out = {
        "Version": template.get("Version", 1),
        "World": {
            "Class": "UWorld", "Id": Common.new_id(), "Name": level["name"],
            "PersistentLevel": {"Class": "ULevel", "Id": Common.new_id(), "Name": "PersistentLevel",
                                "Actors": keep + new_actors},
            "ActiveCamera": "", "InputTarget": "",
            "WorldSettings": settings,
        },
    }
    if "PerspectiveCamera" in template:
        camera = copy.deepcopy(template["PerspectiveCamera"])
        camera["Location"] = {"X": width * CELL / 2, "Y": -rows * CELL * 0.35, "Z": rows * CELL * 0.9}
        camera["Rotation"] = {"Pitch": -55.0, "Yaw": 90.0, "Roll": 0.0}
        out["PerspectiveCamera"] = camera

    return out, target, result, width, rows, sum(len(stack) for stack in cells.values())


def main():
    # 인자로 레벨 이름을 주면 그 레벨만 다시 만듦 (예: python -I Tools/BuildEscapeLevels.py Escape02)
    # --check 를 주면 검사만 하고 파일은 쓰지 않음
    args = sys.argv[1:]
    check_only = "--check" in args
    only = {a for a in args if a != "--check"}
    by_name = {level["name"]: level for level in LEVELS}
    unknown = only - set(by_name)
    if unknown:
        raise SystemExit(f"unknown level: {', '.join(sorted(unknown))}")
    template = Common.read_asset_json(TEMPLATE_MAP)
    built = []
    for i, level in enumerate(LEVELS):
        if only and level["name"] not in only:
            continue
        # "next" 를 적은 레벨은 그 이름의 레벨로(None 이면 다음 맵 없음), 아니면 목록의 다음 레벨로 넘어감
        if "next" in level:
            # 이 목록에 없는 맵은 "Maps/....masset" 경로로 적음
            next_level = by_name.get(level["next"], level["next"]) if level["next"] else None
        else:
            next_level = LEVELS[i + 1] if i + 1 < len(LEVELS) else None
        use_style(level.get("style"))
        built.append((level, *build_level(level, next_level, template)))
    # 템플릿(Escape.masset)을 다 읽은 뒤에 씁니다
    for level, out, target, steps, width, rows, count in built:
        if not check_only:
            Common.write_asset_json(CONTENT / map_path(level), out)
        line = (f"{map_path(level)}: {width}x{rows}, {count} cells, solution {steps} steps, "
                f"{len(level['solution'])} commands, next -> {target or '(none)'}")
        use_style(level.get("style"))
        if "lava" in level:
            _, _, cells, _ = parse_layout(level)
            z0, z1 = lava_heights(level, cells)
            margin, late, pos = check_lava(level, cells)
            line += (f", time {level['time_limit']}s, lava {z0:.0f} -> {z1:.0f} m after {level['lava']['delay']}s"
                     f" (closest {margin:.1f} m at {pos} ~{late:.0f}s)")
        print(("[check] " if check_only else "") + line)
        for warning in sorted(JUMP_WARNINGS.get(level["name"], ())):
            print(f"  warning: {warning}")


if __name__ == "__main__":
    sys.exit(main())
