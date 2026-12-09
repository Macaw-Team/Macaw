"""
바이너리 FBX(7.x)에서 Model 노드의 이름·부모·로컬 트랜스폼만 읽는 최소 파서.

FBX SDK 없이 데모 장면(Platformer_8_Underworld.fbx)의 배치를 맵 생성에 참고하려고 만든 도구입니다.
메시 정점은 읽지 않습니다.

    python -I Tools/FbxSceneReader.py SourceArt/Underworld/Platformer_8_Underworld.fbx
"""

import json
import struct
import sys
import zlib


def _read_property(data, pos):
    code = chr(data[pos])
    pos += 1
    scalar = {"Y": ("<h", 2), "C": ("<?", 1), "I": ("<i", 4), "F": ("<f", 4), "D": ("<d", 8), "L": ("<q", 8)}
    if code in scalar:
        fmt, size = scalar[code]
        return struct.unpack_from(fmt, data, pos)[0], pos + size
    if code in "fdlib":
        length, encoding, compressed = struct.unpack_from("<III", data, pos)
        pos += 12
        raw = data[pos:pos + compressed]
        pos += compressed
        if encoding == 1:
            raw = zlib.decompress(raw)
        fmt = {"f": "f", "d": "d", "l": "q", "i": "i", "b": "?"}[code]
        return list(struct.unpack(f"<{length}{fmt}", raw)), pos
    if code in "SR":
        length = struct.unpack_from("<I", data, pos)[0]
        pos += 4
        raw = data[pos:pos + length]
        pos += length
        return (raw.decode("utf-8", "replace") if code == "S" else raw), pos
    raise ValueError(f"Unknown FBX property type {code!r} at {pos}")


def _read_node(data, pos, wide):
    if wide:
        end, count, _, name_len = struct.unpack_from("<QQQB", data, pos)
        pos += 25
    else:
        end, count, _, name_len = struct.unpack_from("<IIIB", data, pos)
        pos += 13
    if end == 0:
        return None, pos
    name = data[pos:pos + name_len].decode("ascii", "replace")
    pos += name_len
    props = []
    for _ in range(count):
        value, pos = _read_property(data, pos)
        props.append(value)
    children = []
    sentinel = 25 if wide else 13
    while pos < end - sentinel or (pos < end and data[pos:end] != b"\0" * (end - pos)):
        child, pos = _read_node(data, pos, wide)
        if child is None:
            break
        children.append(child)
    return {"name": name, "props": props, "children": children}, end


def read_fbx(path):
    data = open(path, "rb").read()
    if not data.startswith(b"Kaydara FBX Binary  \0"):
        raise SystemExit("ASCII FBX is not supported")
    version = struct.unpack_from("<I", data, 23)[0]
    wide = version >= 7500
    pos = 27
    nodes = []
    while pos < len(data):
        node, pos = _read_node(data, pos, wide)
        if node is None:
            break
        nodes.append(node)
    return version, nodes


def _child(node, name):
    for c in node["children"]:
        if c["name"] == name:
            return c
    return None


def _p70(node):
    out = {}
    p = _child(node, "Properties70")
    if p:
        for item in p["children"]:
            if item["name"] == "P":
                out[item["props"][0]] = item["props"][4:]
    return out


def scene_models(path):
    """Model 노드 목록: id, 이름, 종류, 부모 id, 로컬 T/R/S, 그리고 GlobalSettings."""
    version, nodes = read_fbx(path)
    top = {n["name"]: n for n in nodes}
    settings = _p70(_child(top["GlobalSettings"], "Properties70") and top["GlobalSettings"] or {})
    models = {}
    for obj in top["Objects"]["children"]:
        if obj["name"] != "Model":
            continue
        uid, full, kind = obj["props"][0], obj["props"][1], obj["props"][2]
        name = full.split("\x00\x01")[0]
        p = _p70(obj)
        models[uid] = {
            "id": uid,
            "name": name,
            "kind": kind,
            "parent": 0,
            "T": list(p.get("Lcl Translation", [0, 0, 0])),
            "R": list(p.get("Lcl Rotation", [0, 0, 0])),
            "S": list(p.get("Lcl Scaling", [1, 1, 1])),
            "PreRotation": list(p.get("PreRotation", [0, 0, 0])),
            "PostRotation": list(p.get("PostRotation", [0, 0, 0])),
            "RotationPivot": list(p.get("RotationPivot", [0, 0, 0])),
            "ScalingPivot": list(p.get("ScalingPivot", [0, 0, 0])),
            "GeoT": list(p.get("GeometricTranslation", [0, 0, 0])),
            "GeoR": list(p.get("GeometricRotation", [0, 0, 0])),
            "GeoS": list(p.get("GeometricScaling", [1, 1, 1])),
            "RotationOrder": p.get("RotationOrder", [0])[0],
        }
    for c in top["Connections"]["children"]:
        if c["props"][0] == "OO" and c["props"][1] in models:
            models[c["props"][1]]["parent"] = c["props"][2]
    return version, settings, list(models.values())


if __name__ == "__main__":
    version, settings, models = scene_models(sys.argv[1])
    keep = ("UpAxis", "UpAxisSign", "FrontAxis", "FrontAxisSign", "CoordAxis", "CoordAxisSign", "UnitScaleFactor")
    print(json.dumps({"version": version, "settings": {k: settings.get(k) for k in keep}, "count": len(models)}, ensure_ascii=False))
    for m in models[:40]:
        print(m["name"], m["kind"], m["parent"] != 0, [round(v, 2) for v in m["T"]], [round(v, 1) for v in m["R"]], [round(v, 2) for v in m["S"]], m["PreRotation"])
