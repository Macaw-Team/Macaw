"""
컨베이어 바닥 무늬 텍스처 생성기.

Content/Materials/T_Conveyor.png 를 만듭니다.
  - 불투명한 어두운 벨트 바탕 위에 오른쪽(+U)을 가리키는 밝은 꺾쇠(>) 하나
  - 가로·세로 모두 이음매 없이 반복되도록 그림
  - 큐브 윗면의 U 는 컨베이어 판의 로컬 +X(흐름 방향)이므로, 이미지 오른쪽이 곧 흐름 방향

사용: python Tools/BuildConveyorTexture.py
"""

import math
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT_PATH = ROOT / "Content" / "Materials" / "T_Conveyor.png"

TEXTURE_SIZE = 256
SAMPLES = 3

# 색 (0~255)
BELT_COLOR = (52, 58, 66)
SEAM_COLOR = (40, 45, 52)
ARROW_COLOR = (232, 236, 240)

# 꺾쇠 모양. u, v 는 -1~1 (u 가 클수록 오른쪽 = 흐름 방향)
CHEVRON_TIP_U = 0.38
CHEVRON_BACK_U = -0.30
CHEVRON_HALF_HEIGHT = 0.62
CHEVRON_HALF_THICKNESS = 0.13

# 위아래 가장자리의 벨트 이음매 두께(v 기준). 세로로 반복될 때 판 조각처럼 보이게 함
SEAM_HALF_WIDTH = 0.03


def segment_distance(pu, pv, au, av, bu, bv):
    du, dv = bu - au, bv - av
    t = max(0.0, min(1.0, ((pu - au) * du + (pv - av) * dv) / (du * du + dv * dv)))
    return math.hypot(pu - (au + du * t), pv - (av + dv * t))


def chevron(u, v):
    upper = segment_distance(u, v, CHEVRON_BACK_U, -CHEVRON_HALF_HEIGHT, CHEVRON_TIP_U, 0.0)
    lower = segment_distance(u, v, CHEVRON_BACK_U, CHEVRON_HALF_HEIGHT, CHEVRON_TIP_U, 0.0)
    return 1.0 if min(upper, lower) <= CHEVRON_HALF_THICKNESS else 0.0


def seam(v):
    return 1.0 if 1.0 - abs(v) <= SEAM_HALF_WIDTH else 0.0


def mix(a, b, t):
    return tuple(int(round(x + (y - x) * t)) for x, y in zip(a, b))


def pixel(x, y):
    offsets = [(i + 0.5) / SAMPLES for i in range(SAMPLES)]
    arrow = 0.0
    edge = 0.0

    for oy in offsets:
        for ox in offsets:
            u = (x + ox) / TEXTURE_SIZE * 2.0 - 1.0
            v = (y + oy) / TEXTURE_SIZE * 2.0 - 1.0
            arrow += chevron(u, v)
            edge += seam(v)

    count = SAMPLES * SAMPLES
    color = mix(BELT_COLOR, SEAM_COLOR, edge / count)
    color = mix(color, ARROW_COLOR, arrow / count)

    return (*color, 255)


def write_png(path, size):
    rows = bytearray()
    for y in range(size):
        rows.append(0)
        for x in range(size):
            rows.extend(pixel(x, y))
    chunk = lambda tag, data: struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(rows), 9))
    png += chunk(b"IEND", b"")
    path.write_bytes(png)


def main():
    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    write_png(OUT_PATH, TEXTURE_SIZE)
    print(f"{OUT_PATH.relative_to(ROOT)}  {OUT_PATH.stat().st_size} bytes")


if __name__ == "__main__":
    main()
