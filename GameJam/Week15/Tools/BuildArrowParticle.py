"""
격자 명령(방향 전환/점프/높은 점프) 파티클 에셋 생성기.

Content/Particles/Arrow/ 아래에 다음을 만듭니다.
  T_Arrow.png          원 테두리 + 화살표 이미지 (위쪽이 화살표 방향)
  T_Jump.png           원 테두리 + 가운데 점 (점프)
  T_HighJump.png       원 테두리 + 굵은 안쪽 원 (높은 점프)
  T_TurnSelect.png     작은 원 + 사방 삼각형 (방향 전환을 놓기 전, 방향을 고르는 중)
  T_ArrowPulse.png     퍼져 나가는 원 테두리 이미지 (세 명령 공용)
  SM_ArrowPlane.masset 바닥에 눕는 1m x 1m 양면 평면 메시 (이미지 위쪽 = 메시 +X)
  M_Arrow / M_Jump / M_HighJump / M_TurnSelect / M_ArrowPulse.masset  각 이미지를 쓰는 가산(Additive) 머티리얼
  P_Arrow / P_Jump / P_HighJump / P_TurnSelect.masset  메시 파티클 시스템 (로컬 공간이라 컴포넌트 회전이 곧 화살표 방향과 기울기)

사용: python Tools/BuildArrowParticle.py
"""

import json
import math
import struct
import uuid
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CONTENT = ROOT / "Content"
OUT_DIR = CONTENT / "Particles" / "Arrow"
REL_DIR = "Particles/Arrow"

# 머티리얼 바이너리 레이아웃의 기준이 되는 메시 파티클용 가산 머티리얼
TEMPLATE_MATERIAL = ROOT.parent.parent / "Samples" / "Week12Particles" / "Materials" / "ThrusterStreak.masset"
TEMPLATE_TEXTURE_PATH = b"Week12Particles/Textures/ThrusterConeFade.masset"

ASSET_MESH = 2
ASSET_MATERIAL = 4
ASSET_PARTICLE = 11

# 격자 칸(4m) 위에 놓일 화살표 원의 지름(m). 칸의 절반 남짓이라 아래로 군중이 지나가는 게 보임
ARROW_SIZE = 2.2
TEXTURE_SIZE = 256


# ---------------------------------------------------------------- 공통

def asset_header(version, asset_type, payload_size, guid):
    header = b"MACAWAST" + struct.pack("<IIQ", version, asset_type, payload_size) + guid
    if version == 3:
        header += struct.pack("<I", 0)
    return header


def stable_guid(name):
    # 다시 생성해도 에셋 ID가 바뀌지 않도록 경로로부터 고정 GUID를 만듦
    return uuid.uuid5(uuid.NAMESPACE_URL, f"macaw:{REL_DIR}/{name}")


def write_asset(path, asset_type, payload, version=2):
    path.write_bytes(asset_header(version, asset_type, len(payload), stable_guid(path.name).bytes) + payload)


def u32(value):
    return struct.pack("<I", value)


def string(value):
    data = value.encode("utf-8") if isinstance(value, str) else value
    return u32(len(data)) + data


# ---------------------------------------------------------------- 이미지

def write_png(path, size, pixel):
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


def render(path, coverage, glow):
    """coverage(u, v) -> 0/1 (u, v 는 -1~1, v 가 음수면 위쪽), glow(u, v) -> 0~1 부드러운 번짐."""
    samples = 3
    offsets = [(i + 0.5) / samples for i in range(samples)]

    def pixel(x, y):
        hit = 0
        for oy in offsets:
            for ox in offsets:
                u = (x + ox) / TEXTURE_SIZE * 2.0 - 1.0
                v = (y + oy) / TEXTURE_SIZE * 2.0 - 1.0
                hit += coverage(u, v)
        solid = hit / (samples * samples)
        u = (x + 0.5) / TEXTURE_SIZE * 2.0 - 1.0
        v = (y + 0.5) / TEXTURE_SIZE * 2.0 - 1.0
        alpha = min(1.0, solid + (1.0 - solid) * glow(u, v))
        # 가산 혼합에서도 검은 배경이 투명하게 보이도록 색을 알파로 미리 곱함
        value = int(round(alpha * 255))
        return (value, value, value, value)

    write_png(path, TEXTURE_SIZE, pixel)


RING_RADIUS = 0.80
RING_HALF_WIDTH = 0.045


def ring(u, v, radius=RING_RADIUS, half_width=RING_HALF_WIDTH):
    return 1 if abs(math.hypot(u, v) - radius) <= half_width else 0


def ring_glow(u, v, radius=RING_RADIUS, half_width=RING_HALF_WIDTH, strength=0.45, falloff=0.07):
    distance = max(0.0, abs(math.hypot(u, v) - radius) - half_width)
    return strength * math.exp(-(distance / falloff) ** 2)


def arrow(u, v):
    # 화살촉: 꼭짓점 (0, -0.50), 밑변 v = -0.02, 반폭 0.36
    if -0.50 <= v <= -0.02 and abs(u) <= 0.36 * (v + 0.50) / 0.48:
        return 1
    # 몸통
    if -0.04 <= v <= 0.42 and abs(u) <= 0.13:
        return 1
    return 0


def arrow_glow(u, v):
    best = 1.0
    for du in (-0.04, 0.0, 0.04):
        for dv in (-0.04, 0.0, 0.04):
            if arrow(u + du, v + dv):
                best = min(best, math.hypot(du, dv))
    return 0.35 * math.exp(-(best / 0.04) ** 2) if best < 1.0 else 0.0


def disc(u, v, radius):
    return 1 if math.hypot(u, v) <= radius else 0


def disc_glow(u, v, radius, strength=0.35, falloff=0.05):
    distance = max(0.0, math.hypot(u, v) - radius)
    return strength * math.exp(-(distance / falloff) ** 2)


# 점프: 가운데 작은 점
JUMP_DOT_RADIUS = 0.20

# 높은 점프: 가운데 굵은 원 테두리(가운데는 비어 있음)
HIGH_JUMP_RING_RADIUS = 0.36
HIGH_JUMP_RING_HALF_WIDTH = 0.12


# 방향 고르기: 가운데 작은 원 + 바깥 사방 삼각형
TURN_SELECT_RING_RADIUS = 0.42
TURN_SELECT_RING_HALF_WIDTH = 0.05
TURN_SELECT_TIP = 0.94       # 삼각형 꼭짓점의 중심 거리
TURN_SELECT_BASE = 0.66      # 삼각형 밑변의 중심 거리
TURN_SELECT_HALF_WIDTH = 0.17


def turn_select_triangles(u, v):
    # 위(-v) 방향 삼각형을 기준으로, 네 방향 각각을 위쪽으로 돌려서 판정
    for a, b in ((u, v), (-u, -v), (v, -u), (-v, u)):
        distance = -b
        if TURN_SELECT_BASE <= distance <= TURN_SELECT_TIP:
            ratio = (TURN_SELECT_TIP - distance) / (TURN_SELECT_TIP - TURN_SELECT_BASE)
            if abs(a) <= TURN_SELECT_HALF_WIDTH * ratio:
                return 1
    return 0


def turn_select_triangles_glow(u, v):
    best = 1.0
    for du in (-0.04, 0.0, 0.04):
        for dv in (-0.04, 0.0, 0.04):
            if turn_select_triangles(u + du, v + dv):
                best = min(best, math.hypot(du, dv))
    return 0.35 * math.exp(-(best / 0.04) ** 2) if best < 1.0 else 0.0


def build_textures():
    render(OUT_DIR / "T_Arrow.png",
           lambda u, v: max(ring(u, v), arrow(u, v)),
           lambda u, v: max(ring_glow(u, v), arrow_glow(u, v)))
    render(OUT_DIR / "T_Jump.png",
           lambda u, v: max(ring(u, v), disc(u, v, JUMP_DOT_RADIUS)),
           lambda u, v: max(ring_glow(u, v), disc_glow(u, v, JUMP_DOT_RADIUS)))
    render(OUT_DIR / "T_HighJump.png",
           lambda u, v: max(ring(u, v), ring(u, v, HIGH_JUMP_RING_RADIUS, HIGH_JUMP_RING_HALF_WIDTH)),
           lambda u, v: max(ring_glow(u, v), ring_glow(u, v, HIGH_JUMP_RING_RADIUS, HIGH_JUMP_RING_HALF_WIDTH, 0.35, 0.05)))
    render(OUT_DIR / "T_TurnSelect.png",
           lambda u, v: max(ring(u, v, TURN_SELECT_RING_RADIUS, TURN_SELECT_RING_HALF_WIDTH), turn_select_triangles(u, v)),
           lambda u, v: max(ring_glow(u, v, TURN_SELECT_RING_RADIUS, TURN_SELECT_RING_HALF_WIDTH), turn_select_triangles_glow(u, v)))
    render(OUT_DIR / "T_ArrowPulse.png",
           lambda u, v: ring(u, v, 0.86, 0.03),
           lambda u, v: ring_glow(u, v, 0.86, 0.03, 0.6, 0.09))


# ---------------------------------------------------------------- 메시

def build_plane_mesh():
    """1m x 1m, 두께 없는 양면 평면. 이미지 위쪽(v=0)이 +X, 이미지 왼쪽(u=0)이 -Y."""
    half = 0.5
    corners = [(-half, -half), (half, -half), (half, half), (-half, half)]
    positions, normals, tangents, colors, uvs = [], [], [], [], []

    for normal_z in (1.0, -1.0):
        for x, y in corners:
            positions.append((x, y, 0.0))
            normals.append((0.0, 0.0, normal_z))
            tangents.append((0.0, 1.0, 0.0, 1.0))
            colors.append((1.0, 1.0, 1.0, 1.0))
            uvs.append((y / (2 * half) + 0.5, 0.5 - x / (2 * half)))

    # 앞면과 뒷면을 반대 감김 순서로 넣어 컬링 방향과 관계없이 보이게 함
    indices = [0, 1, 2, 0, 2, 3, 4, 6, 5, 4, 7, 6]

    payload = bytearray()
    payload += u32(len(positions)) + b"".join(struct.pack("<3f", *p) for p in positions)
    payload += u32(len(normals)) + b"".join(struct.pack("<3f", *n) for n in normals)
    payload += u32(len(tangents)) + b"".join(struct.pack("<4f", *t) for t in tangents)
    payload += u32(len(colors)) + b"".join(struct.pack("<4f", *c) for c in colors)
    payload += u32(1)
    payload += u32(len(uvs)) + b"".join(struct.pack("<2f", *uv) for uv in uvs)
    payload += u32(len(indices)) + b"".join(u32(i) for i in indices)
    payload += u32(1)                                   # SectionsVersion
    payload += u32(1) + string("ArrowMat") + string("")  # MaterialSlots
    payload += u32(1) + u32(0) + u32(len(indices)) + u32(0)  # SubMeshes
    # 충돌 섹션은 생략 (없으면 엔진이 경계 상자를 사용)

    write_asset(OUT_DIR / "SM_ArrowPlane.masset", ASSET_MESH, bytes(payload))


# ---------------------------------------------------------------- 머티리얼

def build_material(name, texture_name):
    data = TEMPLATE_MATERIAL.read_bytes()
    version, asset_type, size = struct.unpack_from("<IIQ", data, 8)
    header_size = 40 if version == 2 else 44
    payload = data[header_size:header_size + size]

    old = string(TEMPLATE_TEXTURE_PATH)
    if asset_type != ASSET_MATERIAL or payload.count(old) != 1:
        raise RuntimeError(f"Unexpected template material layout: {TEMPLATE_MATERIAL}")

    payload = payload.replace(old, string(f"{REL_DIR}/{texture_name}"))
    write_asset(OUT_DIR / name, ASSET_MATERIAL, payload)


# ---------------------------------------------------------------- 파티클

def scalar(constant=0.0, mode=0, keys=None):
    return {"Mode": mode, "Constant": constant, "MinValue": 0.0, "MaxValue": 0.0, "CurveKeys": keys or []}


def vector(x=0.0, y=0.0, z=0.0, mode=0, keys=None, lock=False):
    zero = {"X": 0.0, "Y": 0.0, "Z": 0.0}
    keys = keys or []
    return {"Mode": mode, "Constant": {"X": x, "Y": y, "Z": z}, "MinValue": zero, "MaxValue": zero,
            "LockAxes": lock, "CurveKeysX": keys, "CurveKeysY": keys, "CurveKeysZ": keys}


def curve(*points):
    return [{"KeyId": -1, "Time": t, "Value": v, "InterpMode": 1, "ArriveTangent": 0.0, "LeaveTangent": 0.0} for t, v in points]


def module(cls, name, **data):
    return {"Class": cls, "Data": {"Name": name, "Enabled": True, **data}}


def emitter(name, material, rate, max_particles, lifetime, modules, bursts=None):
    return {
        "Name": name,
        "LODLevels": [{
            "Name": "Near",
            "Enabled": True,
            "RequiredModule": {
                "Name": "Required", "Enabled": True,
                "EmitterDuration": 1.0, "EmitterLoops": 0, "EmitterDelay": 0.0, "DelayFirstLoopOnly": False,
                # 로컬 공간: 파티클이 컴포넌트의 회전을 따라가므로 액터 Yaw 로 화살표 방향을 정함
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
                                     Mesh=f"{REL_DIR}/SM_ArrowPlane.masset",
                                     OverrideMaterial=True,
                                     RollPitchYaw=vector()),
            "Modules": [
                module("UParticleModuleLifetime", "Lifetime", Lifetime=scalar(lifetime)),
                module("UParticleModuleSize", "Size", StartSize=vector(ARROW_SIZE, ARROW_SIZE, ARROW_SIZE, lock=True)),
                *modules,
            ],
        }],
    }


def build_particle(name, icon_material, pulse=True):
    """명령 아이콘(계속 떠 있음) + 퍼져 나가는 원 두 에미터로 된 파티클 시스템."""
    # 시작 즉시 1개를 만들어, 템플릿을 바꾸거나 다시 재생할 때 Rate 로 첫 파티클을 기다리는 동안 비어 보이지 않게 함
    icon_emitter = emitter("Icon", icon_material, rate=30.0, max_particles=1, lifetime=100000.0,
                           bursts=[{"Count": 1, "CountLow": -1, "Time": 0.0}], modules=[
        module("UParticleModuleColorOverLife", "Color",
               ColorOverLife=vector(1.2, 1.2, 1.2),
               AlphaOverLife=scalar(1.0)),
    ])

    pulse_emitter = emitter("Pulse", "M_ArrowPulse.masset", rate=0.8, max_particles=2, lifetime=1.25, modules=[
        module("UParticleModuleSizeMultiplyLife", "Expand",
               LifeMultiplier=vector(1.0, 1.0, 1.0, mode=2, lock=True, keys=curve((0.0, 0.92), (1.0, 1.35))),
               MultiplyX=True, MultiplyY=True, MultiplyZ=True),
        module("UParticleModuleColorOverLife", "Fade",
               ColorOverLife=vector(1.0, 1.0, 1.0),
               AlphaOverLife=scalar(1.0, mode=2, keys=curve((0.0, 0.0), (0.15, 0.7), (1.0, 0.0)))),
    ])

    system = {
        "Id": str(stable_guid(f"{name}.masset")).upper(),
        "Name": name,
        "LODDistances": [0.0],
        "LODMethod": 0,
        "LODDistanceCheckTime": 0.25,
        "ParticleSystemVersion": 1,
        "Emitters": [icon_emitter, pulse_emitter] if pulse else [icon_emitter],
    }

    payload = json.dumps(system, indent=2, ensure_ascii=False).encode("utf-8")
    write_asset(OUT_DIR / f"{name}.masset", ASSET_PARTICLE, payload, version=3)


def main():
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    build_textures()
    build_plane_mesh()
    build_material("M_Arrow.masset", "T_Arrow.png")
    build_material("M_Jump.masset", "T_Jump.png")
    build_material("M_HighJump.masset", "T_HighJump.png")
    build_material("M_TurnSelect.masset", "T_TurnSelect.png")
    build_material("M_ArrowPulse.masset", "T_ArrowPulse.png")
    build_particle("P_Arrow", "M_Arrow.masset")
    build_particle("P_Jump", "M_Jump.masset")
    build_particle("P_HighJump", "M_HighJump.masset")
    # 방향을 고르는 짧은 순간에만 보이므로 퍼지는 원 없이 아이콘만
    build_particle("P_TurnSelect", "M_TurnSelect.masset", pulse=False)
    for path in sorted(OUT_DIR.iterdir()):
        print(f"{path.relative_to(ROOT)}  {path.stat().st_size} bytes")


if __name__ == "__main__":
    main()
