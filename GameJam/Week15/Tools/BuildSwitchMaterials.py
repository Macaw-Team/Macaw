"""
바닥 스위치(AEscapeSwitch) 머티리얼 생성기.

Content/Materials/Switch/ 아래에 다음을 만듭니다.
  M_SwitchFrame.masset    바닥 판: 어두운 회색
  M_SwitchIdle.masset     버튼(안 눌림): 주황, 약하게 빛남 → "밟아야 할 곳"
  M_SwitchPressed.masset  버튼(눌림): 초록, 밝게 빛남 → "풀렸음"

Materials/Blue.masset 같은 단순 Lit 머티리얼(버전 2)을 복제해 이름, 바탕색, 발광색만 바꿉니다.
필드 순서는 Asset/Private/FMaterialAssetData.cpp 의 SerializeShaderSettings 와 같습니다.
  Name, Shader(경로), BaseColor(4f), BaseColorTexture, NormalMap, SpecularStrength, Shininess, NormalStrength,
  TwoSided(1바이트), SpecularColor(4f), AmbientColor(4f), EmissiveColor(4f), ...

사용: python Tools/BuildSwitchMaterials.py
"""

import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TEMPLATE = ROOT / "Content" / "Materials" / "Blue.masset"
OUT_DIR = ROOT / "Content" / "Materials" / "Switch"

HEADER_SIZE = 24  # "MACAWAST" + 버전 u32 + 종류 u32 + 크기 u64 (버전 1 헤더는 GUID 없음)

MATERIALS = {
    # 이름: (바탕색 RGBA, 발광색 RGB)
    "M_SwitchFrame": ((0.16, 0.17, 0.19, 1.0), (0.0, 0.0, 0.0)),
    "M_SwitchIdle": ((0.95, 0.45, 0.10, 1.0), (0.35, 0.12, 0.0)),
    "M_SwitchPressed": ((0.20, 0.90, 0.35, 1.0), (0.15, 0.75, 0.25)),
}


def read_string(data, offset):
    (length,) = struct.unpack_from("<I", data, offset)
    return data[offset + 4:offset + 4 + length], offset + 4 + length


def string(value):
    encoded = value.encode("utf-8")
    return struct.pack("<I", len(encoded)) + encoded


def build(name, base_color, emissive):
    data = TEMPLATE.read_bytes()
    if data[:8] != b"MACAWAST":
        raise RuntimeError(f"Not an asset: {TEMPLATE}")

    file_version, asset_type, size = struct.unpack_from("<IIQ", data, 8)
    payload = data[HEADER_SIZE:HEADER_SIZE + size]
    (version,) = struct.unpack_from("<I", payload, 0)
    if file_version != 1 or asset_type != 4 or version != 2:
        raise RuntimeError(f"Unexpected template material layout: {TEMPLATE}")

    _, offset = read_string(payload, 4)            # Name
    shader, offset = read_string(payload, offset)  # Shader
    rest = bytearray(payload[offset:])

    # BaseColor
    struct.pack_into("<4f", rest, 0, *base_color)
    cursor = 16
    _, cursor = read_string(rest, cursor)          # BaseColorTexture
    _, cursor = read_string(rest, cursor)          # NormalMap
    cursor += 4 * 3                                # SpecularStrength, Shininess, NormalStrength
    cursor += 1                                    # TwoSided
    cursor += 16 * 2                               # SpecularColor, AmbientColor
    struct.pack_into("<4f", rest, cursor, *emissive, 1.0)  # EmissiveColor

    new_payload = struct.pack("<I", version) + string(name) + struct.pack("<I", len(shader)) + shader + bytes(rest)
    header = b"MACAWAST" + struct.pack("<IIQ", file_version, asset_type, len(new_payload))
    path = OUT_DIR / f"{name}.masset"
    path.write_bytes(header + new_payload)

    return path


def main():
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for name, (base_color, emissive) in MATERIALS.items():
        path = build(name, base_color, emissive)
        print(f"{path.relative_to(ROOT)}  {path.stat().st_size} bytes")


if __name__ == "__main__":
    main()
