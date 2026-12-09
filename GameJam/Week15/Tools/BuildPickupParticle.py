"""
명령 루트 아이템(AEscapeCommandPickup) 파티클 에셋 생성기.

바닥에 눕는 빛나는 원 + 가운데 명령 표시, 그 둘레의 은은한 빛 웅덩이, 퍼져 나가는 원,
원 중심에서 사방으로 번쩍이며 뻗는 가는 빛줄기, 하늘로 솟는 긴 빛기둥으로 "주울 수 있는 물건"임을 보여 줌.

Content/Particles/Pickup/ 아래에 다음을 만듭니다.
  T_PickupJump.png / T_PickupHighJump.png  굵게 빛나는 원 + 가운데 명령 표시(점 / 안쪽 원)
  T_PickupGlow.png       부드럽게 번지는 둥근 빛 (바닥 빛 웅덩이)
  T_PickupStreak.png     양 끝이 뾰족하고 가운데가 밝은 가는 빛줄기 (세로 = 줄기 방향)
  SM_PickupPlane.masset  바닥에 눕는 1m x 1m 양면 평면 (BuildArrowParticle 의 평면과 같은 UV)
  SM_PickupStreak.masset 원점에서 +X 로 1m 뻗는 가는 십자 평면 두 장 (어느 쪽에서 봐도 보이는 빛줄기)
  M_Pickup*.masset       각 이미지를 쓰는 가산(Additive) 머티리얼
  P_PickupJump / P_PickupHighJump.masset  메시 파티클 시스템

빛줄기는 메시 자체를 길게 만들고 크기는 세 축을 같이 키움. 파티클의 처음 방향(RollPitchYaw)이
크기보다 먼저 적용되므로, 한 축만 늘린 평면을 돌리면 기울어진 평행사변형으로 찌그러지기 때문.

사용: python Tools/BuildPickupParticle.py
"""

import json
import math
import struct
import zlib
from pathlib import Path

import BuildArrowParticle as Arrow

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "Content" / "Particles" / "Pickup"
REL_DIR = "Particles/Pickup"

TEXTURE_SIZE = 256

# 바닥 원의 지름(m). 화살표 명령(2.2m)보다 조금 크게 해 줍는 물건이 눈에 띄게 함
RING_SIZE = 2.6
GLOW_SIZE = 6.0


# ---------------------------------------------------------------- 공통

def stable_guid(name):
    return Arrow.uuid.uuid5(Arrow.uuid.NAMESPACE_URL, f"macaw:{REL_DIR}/{name}")


def write_asset(path, asset_type, payload, version=2):
    path.write_bytes(Arrow.asset_header(version, asset_type, len(payload), stable_guid(path.name).bytes) + payload)


def write_png(path, width, height, value_at):
    """value_at(x, y) -> 0~1. 가산 혼합용이라 색과 알파를 같은 값으로(미리 곱한 흰색) 씀."""
    rows = bytearray()
    for y in range(height):
        rows.append(0)
        for x in range(width):
            value = int(round(max(0.0, min(1.0, value_at(x, y))) * 255))
            rows.extend((value, value, value, value))
    chunk = lambda tag, data: struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(rows), 9))
    png += chunk(b"IEND", b"")
    path.write_bytes(png)


def render_square(path, value_uv, samples=3):
    """value_uv(u, v) -> 0~1, u, v 는 -1~1. 작은 표본을 여러 개 평균해 가장자리를 부드럽게 함."""
    offsets = [(i + 0.5) / samples for i in range(samples)]

    def value_at(x, y):
        total = 0.0
        for oy in offsets:
            for ox in offsets:
                u = (x + ox) / TEXTURE_SIZE * 2.0 - 1.0
                v = (y + oy) / TEXTURE_SIZE * 2.0 - 1.0
                total += value_uv(u, v)
        return total / (samples * samples)

    write_png(path, TEXTURE_SIZE, TEXTURE_SIZE, value_at)


# ---------------------------------------------------------------- 이미지

def band(distance, half_width, glow_strength, glow_falloff):
    """선(띠) 하나: 띠 안은 1, 밖은 가우스로 번짐."""
    if distance <= half_width:
        return 1.0
    outside = distance - half_width
    return glow_strength * math.exp(-(outside / glow_falloff) ** 2)


# 사진처럼 굵고 밝은 원 테두리, 안팎으로 번지는 빛
PICKUP_RING_RADIUS = 0.74
PICKUP_RING_HALF_WIDTH = 0.075


def pickup_ring(u, v):
    return band(abs(math.hypot(u, v) - PICKUP_RING_RADIUS), PICKUP_RING_HALF_WIDTH, 0.55, 0.10)


def pickup_dot(u, v):
    # 가운데 납작한 점. 사진처럼 원보다 작고 은은하게 번짐
    return band(math.hypot(u, v), 0.16, 0.45, 0.07)


def pickup_inner_ring(u, v):
    return band(abs(math.hypot(u, v) - 0.34), 0.07, 0.45, 0.07)


def glow(u, v):
    # 가운데가 가장 밝고 가장자리로 갈수록 0. 가장자리에서 정확히 0이 되도록 끝을 접음
    r = math.hypot(u, v)
    edge = max(0.0, 1.0 - r) ** 1.5
    return 0.55 * math.exp(-(r / 0.42) ** 2) * edge


STREAK_WIDTH = 32
STREAK_LENGTH = 512


def streak_value(x, y):
    """x: 줄기 폭 방향, y: 줄기 길이 방향(위 = 시작점, 아래 = 끝). 양 끝이 뾰족한 가는 바늘 모양."""
    t = (y + 0.5) / STREAK_LENGTH
    across = ((x + 0.5) / STREAK_WIDTH) * 2.0 - 1.0
    # 길이 방향: 시작점 쪽(원 중심 가까이)이 조금 더 일찍 밝아지고 끝으로 갈수록 가늘게 사라짐
    profile = math.sin(math.pi * t ** 0.8) ** 1.4
    width = 0.12 + 0.88 * profile
    core = math.exp(-(across / (0.32 * width)) ** 2)
    return profile * core


def build_textures():
    render_square(OUT_DIR / "T_PickupJump.png", lambda u, v: max(pickup_ring(u, v), pickup_dot(u, v)))
    render_square(OUT_DIR / "T_PickupHighJump.png", lambda u, v: max(pickup_ring(u, v), pickup_inner_ring(u, v)))
    render_square(OUT_DIR / "T_PickupGlow.png", glow, samples=1)
    write_png(OUT_DIR / "T_PickupStreak.png", STREAK_WIDTH, STREAK_LENGTH, streak_value)


# ---------------------------------------------------------------- 메시

def write_mesh(path, quads, slot_name):
    """quads: [(네 꼭짓점 위치, 네 UV, 법선)]. 앞뒷면을 모두 넣어 컬링 방향과 관계없이 보이게 함."""
    positions, normals, tangents, colors, uvs, indices = [], [], [], [], [], []

    for corners, corner_uvs, normal in quads:
        for side in (1.0, -1.0):
            base = len(positions)
            for position, uv in zip(corners, corner_uvs):
                positions.append(position)
                normals.append(tuple(n * side for n in normal))
                tangents.append((0.0, 1.0, 0.0, 1.0))
                colors.append((1.0, 1.0, 1.0, 1.0))
                uvs.append(uv)
            if side > 0:
                indices += [base, base + 1, base + 2, base, base + 2, base + 3]
            else:
                indices += [base, base + 2, base + 1, base, base + 3, base + 2]

    u32, string = Arrow.u32, Arrow.string
    payload = bytearray()
    payload += u32(len(positions)) + b"".join(struct.pack("<3f", *p) for p in positions)
    payload += u32(len(normals)) + b"".join(struct.pack("<3f", *n) for n in normals)
    payload += u32(len(tangents)) + b"".join(struct.pack("<4f", *t) for t in tangents)
    payload += u32(len(colors)) + b"".join(struct.pack("<4f", *c) for c in colors)
    payload += u32(1)
    payload += u32(len(uvs)) + b"".join(struct.pack("<2f", *uv) for uv in uvs)
    payload += u32(len(indices)) + b"".join(u32(i) for i in indices)
    payload += u32(1)
    payload += u32(1) + string(slot_name) + string("")
    payload += u32(1) + u32(0) + u32(len(indices)) + u32(0)

    write_asset(path, Arrow.ASSET_MESH, bytes(payload))


def build_meshes():
    # 바닥 평면: 이미지 위쪽(v=0)이 +X, 이미지 왼쪽(u=0)이 -Y (BuildArrowParticle 과 같음)
    half = 0.5
    plane = [(-half, -half, 0.0), (half, -half, 0.0), (half, half, 0.0), (-half, half, 0.0)]
    plane_uvs = [(y + 0.5, 0.5 - x) for x, y, _ in plane]
    write_mesh(OUT_DIR / "SM_PickupPlane.masset", [(plane, plane_uvs, (0.0, 0.0, 1.0))], "PickupMat")

    # 빛줄기: 원점에서 +X 로 1m. 이미지 위(v=0)가 원점 쪽, 아래(v=1)가 끝. 폭은 길이의 6% (텍스처가 안쪽에서 더 가늘게 그림)
    w = 0.03
    flat = [(0.0, -w, 0.0), (1.0, -w, 0.0), (1.0, w, 0.0), (0.0, w, 0.0)]
    upright = [(0.0, 0.0, -w), (1.0, 0.0, -w), (1.0, 0.0, w), (0.0, 0.0, w)]
    streak_uvs = [(0.0, 0.0), (0.0, 1.0), (1.0, 1.0), (1.0, 0.0)]
    write_mesh(OUT_DIR / "SM_PickupStreak.masset", [
        (flat, streak_uvs, (0.0, 0.0, 1.0)),
        (upright, streak_uvs, (0.0, 1.0, 0.0)),
    ], "PickupMat")


# ---------------------------------------------------------------- 머티리얼

def build_material(name, texture_path):
    """texture_path: Content 기준 이미지 경로."""
    data = Arrow.TEMPLATE_MATERIAL.read_bytes()
    version, asset_type, size = struct.unpack_from("<IIQ", data, 8)
    header_size = 40 if version == 2 else 44
    payload = data[header_size:header_size + size]

    old = Arrow.string(Arrow.TEMPLATE_TEXTURE_PATH)
    if asset_type != Arrow.ASSET_MATERIAL or payload.count(old) != 1:
        raise RuntimeError(f"Unexpected template material layout: {Arrow.TEMPLATE_MATERIAL}")

    write_asset(OUT_DIR / name, Arrow.ASSET_MATERIAL, payload.replace(old, Arrow.string(texture_path)))


# ---------------------------------------------------------------- 파티클

scalar, vector, curve, module = Arrow.scalar, Arrow.vector, Arrow.curve, Arrow.module
UNIFORM = 1
CURVE = 2
ZERO = {"X": 0.0, "Y": 0.0, "Z": 0.0}


def xyz(x, y, z):
    return {"X": x, "Y": y, "Z": z}


def uniform_scalar(low, high):
    return {"Mode": UNIFORM, "Constant": low, "MinValue": low, "MaxValue": high, "CurveKeys": []}


def uniform_vector(low, high, lock=False):
    return {"Mode": UNIFORM, "Constant": xyz(*low), "MinValue": xyz(*low), "MaxValue": xyz(*high),
            "LockAxes": lock, "CurveKeysX": [], "CurveKeysY": [], "CurveKeysZ": []}


def emitter(name, material, mesh, rate, max_particles, lifetime, size, modules, orientation=None, bursts=None):
    return {
        "Name": name,
        "LODLevels": [{
            "Name": "Near",
            "Enabled": True,
            "RequiredModule": {
                "Name": "Required", "Enabled": True,
                "EmitterDuration": 1.0, "EmitterLoops": 0, "EmitterDelay": 0.0, "DelayFirstLoopOnly": False,
                "UseLocalSpace": True,
                "MaxActiveParticles": max_particles,
                "Material": f"{REL_DIR}/{material}",
                "SortMode": 0, "InterpolationMethod": 0,
                "SubImagesHorizontal": 1, "SubImagesVertical": 1, "RandomImageTime": 0.0,
            },
            "SpawnModule": {
                "Name": "Spawn", "Enabled": True,
                "Rate": scalar(rate), "RateScale": scalar(1.0), "BurstList": bursts or [],
            },
            "TypeDataModule": module("UParticleModuleTypeDataMesh", "Mesh Data",
                                     Mesh=f"{REL_DIR}/{mesh}",
                                     OverrideMaterial=True,
                                     RollPitchYaw=orientation or vector()),
            "Modules": [
                module("UParticleModuleLifetime", "Lifetime", Lifetime=lifetime),
                module("UParticleModuleSize", "Size", StartSize=size),
                *modules,
            ],
        }],
    }


def fade(color, *alpha_points):
    return module("UParticleModuleColorOverLife", "Fade",
                  ColorOverLife=vector(color, color, color),
                  AlphaOverLife=scalar(1.0, mode=CURVE, keys=curve(*alpha_points)))


def grow(*points):
    return module("UParticleModuleSizeMultiplyLife", "Grow",
                  LifeMultiplier=vector(1.0, 1.0, 1.0, mode=CURVE, lock=True, keys=curve(*points)),
                  MultiplyX=True, MultiplyY=True, MultiplyZ=True)


def steady(color, alpha=1.0):
    return module("UParticleModuleColorOverLife", "Color",
                  ColorOverLife=vector(color, color, color), AlphaOverLife=scalar(alpha))


ALWAYS = scalar(100000.0)
ONCE = [{"Count": 1, "CountLow": -1, "Time": 0.0}]


def build_particle(name, ring_material):
    emitters = [
        # 바닥에 고이는 은은한 빛
        emitter("Glow", "M_PickupGlow.masset", "SM_PickupPlane.masset", rate=0.0, max_particles=1, lifetime=ALWAYS,
                size=vector(GLOW_SIZE, GLOW_SIZE, GLOW_SIZE, lock=True), bursts=ONCE,
                modules=[steady(0.9, 0.8)]),
        # 굵게 빛나는 원 + 가운데 명령 표시. 계속 떠 있음
        emitter("Ring", ring_material, "SM_PickupPlane.masset", rate=0.0, max_particles=1, lifetime=ALWAYS,
                size=vector(RING_SIZE, RING_SIZE, RING_SIZE, lock=True), bursts=ONCE,
                modules=[steady(1.6)]),
        # 원에서 퍼져 나가며 사라지는 테두리
        emitter("Pulse", "M_PickupPulse.masset", "SM_PickupPlane.masset", rate=0.9, max_particles=3,
                lifetime=scalar(1.1), size=vector(RING_SIZE, RING_SIZE, RING_SIZE, lock=True),
                modules=[grow((0.0, 0.95), (1.0, 1.7)), fade(1.2, (0.0, 0.0), (0.12, 0.8), (1.0, 0.0))]),
        # 원 둘레로 사방으로 번쩍이며 뻗는 가는 빛줄기 (거의 바닥과 나란하게, 조금 위로)
        # RollPitchYaw: X = Roll(줄기 축으로 돌려 십자 평면 각도를 섞음), Y = Pitch(위로 들림), Z = Yaw(방향)
        emitter("Streaks", "M_PickupStreak.masset", "SM_PickupStreak.masset", rate=16.0, max_particles=24,
                lifetime=uniform_scalar(0.35, 0.8),
                size=uniform_vector((2.5, 2.5, 2.5), (5.5, 5.5, 5.5), lock=True),
                orientation=uniform_vector((0.0, -3.0, 0.0), (180.0, 14.0, 360.0)),
                modules=[grow((0.0, 0.55), (1.0, 1.1)), fade(1.6, (0.0, 0.0), (0.18, 1.0), (1.0, 0.0))]),
        # 하늘에서 원으로 내리꽂히는 듯한 긴 빛기둥 (거의 수직, 조금씩 기울어짐)
        emitter("Beams", "M_PickupStreak.masset", "SM_PickupStreak.masset", rate=3.0, max_particles=6,
                lifetime=uniform_scalar(0.6, 1.4),
                size=uniform_vector((7.0, 7.0, 7.0), (12.0, 12.0, 12.0), lock=True),
                orientation=uniform_vector((0.0, 64.0, 0.0), (180.0, 88.0, 360.0)),
                modules=[fade(1.4, (0.0, 0.0), (0.25, 0.85), (1.0, 0.0))]),
    ]

    system = {
        "Id": str(stable_guid(f"{name}.masset")).upper(),
        "Name": name,
        "LODDistances": [0.0],
        "LODMethod": 0,
        "LODDistanceCheckTime": 0.25,
        "ParticleSystemVersion": 1,
        "Emitters": emitters,
    }

    payload = json.dumps(system, indent=2, ensure_ascii=False).encode("utf-8")
    write_asset(OUT_DIR / f"{name}.masset", Arrow.ASSET_PARTICLE, payload, version=3)


def main():
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    build_textures()
    build_meshes()
    build_material("M_PickupJump.masset", f"{REL_DIR}/T_PickupJump.png")
    build_material("M_PickupHighJump.masset", f"{REL_DIR}/T_PickupHighJump.png")
    build_material("M_PickupGlow.masset", f"{REL_DIR}/T_PickupGlow.png")
    build_material("M_PickupStreak.masset", f"{REL_DIR}/T_PickupStreak.png")
    # 퍼져 나가는 원은 화살표 명령과 같은 이미지를 씀
    build_material("M_PickupPulse.masset", f"{Arrow.REL_DIR}/T_ArrowPulse.png")
    build_particle("P_PickupJump", "M_PickupJump.masset")
    build_particle("P_PickupHighJump", "M_PickupHighJump.masset")
    for path in sorted(OUT_DIR.iterdir()):
        print(f"{path.relative_to(ROOT)}  {path.stat().st_size} bytes")


if __name__ == "__main__":
    main()
