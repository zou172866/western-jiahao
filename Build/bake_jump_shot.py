"""Bake Jiahao-Jump-Shot.glb into JHS1 and JHB1. Requires NumPy, SciPy, Pillow.

Run with system Python: python Build/bake_jump_shot.py path/to/Jiahao-Jump-Shot.glb
JHS1 stores (frames, bones, fps) as little-endian u32 after the magic, followed
by 32-byte null-padded bone names. Each frame contains one 7-float transform
per bone, then the absolute bottle base. Positions are cm, quaternions XYZW.
"""
from argparse import ArgumentParser
from io import BytesIO
import json
from pathlib import Path
import struct

import numpy as np
from scipy.spatial.transform import Rotation
from PIL import Image


OUTPUT = Path(__file__).resolve().parents[1] / "Content/Frontier/Emotes/JiahaoShot.bin"
PROP = OUTPUT.with_name("JiahaoBottle.bin")
FPS, FRAMES = 60, 361
BASIS = np.eye(3)[[0, 2, 1]]  # glTF (X,Y,Z) -> Unreal (X,Z,Y)


def require(ok, message):
    if not ok:
        raise ValueError(message)


def bake_bottle(doc, blob, mesh, read):
    """JHB1: vertex and index counts, XYZ cm / normal / linear RGB, then u32 indices."""
    primitive, = mesh["primitives"]
    attr = primitive["attributes"]
    positions = read(attr["POSITION"], "VEC3") @ BASIS.T * 100
    normals = read(attr["NORMAL"], "VEC3") @ BASIS.T
    uv = read(attr["TEXCOORD_0"], "VEC2")
    indices = read(primitive["indices"], "SCALAR", 5123).reshape(-1)
    require(primitive.get("mode", 4) == 4 and len(positions) == len(normals) == len(uv) == 2585
            and len(indices) == 11862 and indices.max() < len(positions), "Invalid bottle topology")
    require(np.max(abs(np.linalg.norm(normals, axis=1) - 1)) < 1e-4, "Invalid normals")
    require(abs(positions[:, 2].min()) < .001 and abs(positions[:, 2].max() - 26) < .001,
            "Bottle must be based at Z=0 and extend 26 cm up")
    # Swapping Y/Z reverses winding. Keeping the original indices gives UE's
    # clockwise fronts, with the outward normal along (C - A) cross (B - A).
    triangles = indices.reshape(-1, 3)
    a, b, c = positions[triangles].transpose(1, 0, 2)
    facing = np.cross(c - a, b - a) * normals[triangles].mean(axis=1)
    require((facing.sum(axis=1) > 0).all(), "Inconsistent face orientation")

    pbr = doc["materials"][primitive["material"]]["pbrMetallicRoughness"]
    base = pbr["baseColorTexture"]
    texture = doc["textures"][base["index"]]
    sampler = doc["samplers"][texture["sampler"]]
    require(base.get("texCoord", 0) == 0 and sampler["wrapS"] == sampler["wrapT"] == 33071,
            "Expected clamp-to-edge on TEXCOORD_0")
    image = doc["images"][texture["source"]]
    view = doc["bufferViews"][image["bufferView"]]
    offset = view.get("byteOffset", 0)
    with Image.open(BytesIO(blob[offset:offset + view["byteLength"]])) as jpeg:
        pixels = np.asarray(jpeg.convert("RGB"))
        # JPEG and glTF UVs both start at the top left. Decode before filtering.
        xy = np.clip(uv * jpeg.size - .5, 0, np.array(jpeg.size) - 1)
    x, y = xy.astype(int).T
    x1, y1 = np.minimum(x + 1, pixels.shape[1] - 1), np.minimum(y + 1, pixels.shape[0] - 1)
    u, v = (xy - xy.astype(int)).T[:, :, None]
    srgb = np.arange(256) / 255
    linear = np.where(srgb <= .04045, srgb / 12.92, ((srgb + .055) / 1.055) ** 2.4)
    top = linear[pixels[y, x]] * (1 - u) + linear[pixels[y, x1]] * u
    bottom = linear[pixels[y1, x]] * (1 - u) + linear[pixels[y1, x1]] * u
    rgb = (top * (1 - v) + bottom * v) * pbr.get("baseColorFactor", [1, 1, 1, 1])[:3]
    require(0 <= rgb.min() < rgb.max() <= 1, "Invalid bottle colors")
    vertices = np.column_stack((positions, normals, rgb)).astype("<f4")
    header = struct.pack("<4sII", b"JHB1", len(vertices), len(indices))
    return header + vertices.tobytes() + indices.astype("<u4").tobytes()


def bake(path):
    data = path.read_bytes()
    magic, version, length, js_size, kind = struct.unpack_from("<4sIII4s", data)
    require((magic, version, length, kind) == (b"glTF", 2, len(data), b"JSON"), "Expected GLB 2.0")
    doc = json.loads(data[20:20 + js_size])
    size, kind = struct.unpack_from("<I4s", data, 20 + js_size)
    blob = memoryview(data)[28 + js_size:]
    require(kind == b"BIN\0" and len(blob) == size, "Missing GLB binary data")

    def read(index, shape, component=5126):
        a = doc["accessors"][index]
        view = doc["bufferViews"][a["bufferView"]]
        require(a["componentType"] == component and a["type"] == shape and "sparse" not in a,
                f"Invalid accessor {index}")
        dtype = np.dtype({5126: "<f4", 5123: "<u2"}[component])
        width = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[shape]
        require(view["buffer"] == 0 and view.get("byteStride", dtype.itemsize * width) == dtype.itemsize * width,
                f"Expected packed accessor {index}")
        start = a.get("byteOffset", 0)
        count = a["count"] * width
        require(start + count * dtype.itemsize <= view["byteLength"], f"Truncated accessor {index}")
        values = np.frombuffer(blob, dtype, count, view.get("byteOffset", 0) + start)
        require(np.isfinite(values).all(), f"Non-finite values in accessor {index}")
        return values.astype(np.float64 if component == 5126 else np.uint32).reshape(-1, width)

    nodes = doc["nodes"]
    skin, = doc["skins"]
    bones = skin["joints"]
    names = [nodes[i]["name"].encode("ascii") for i in bones]
    require(len(bones) == len(set(names)) == 16 and all(0 < len(n) < 32 for n in names),
            "Expected the 16-bone Jiahao rig")
    bottle, = [i for i, node in enumerate(nodes) if node.get("name") == "sarsaparilla_bottle"]
    parents = {child: i for i, n in enumerate(nodes) for child in n.get("children", [])}
    clip, = doc["animations"]
    tracks = {}
    for channel in clip["channels"]:
        sampler = clip["samplers"][channel["sampler"]]
        target = channel["target"]
        node, prop = target["node"], target["path"]
        times = read(sampler["input"], "SCALAR").ravel()
        require(len(times) == FRAMES and np.max(abs(times - np.arange(FRAMES) / FPS)) < 1e-6,
                "Expected 361 synchronized samples at 60 Hz")
        require(sampler.get("interpolation", "LINEAR") == "LINEAR", "Expected linear sampling")
        values = read(sampler["output"], {"translation": "VEC3", "rotation": "VEC4"}[prop])
        require(len(values) == FRAMES, "Unexpected track length")
        tracks[node, prop] = values

    # This rig is exported parent first. Validate the bind pose before using its
    # inverse, since component-space skin deltas depend on the exact joint pivots.
    world, rest = {}, {}
    for i in bones + [bottle]:
        parent = parents.get(i)
        require(parent is None or parent in world, f"Missing parent for {nodes[i]['name']}")
        require(nodes[i].get("scale", [1, 1, 1]) == [1, 1, 1] and "matrix" not in nodes[i],
                "Expected rigid TRS tracks")
        local = np.tile(np.eye(4), (FRAMES, 1, 1))
        local[:, :3, :3] = Rotation.from_quat(tracks[i, "rotation"]).as_matrix()
        local[:, :3, 3] = tracks[i, "translation"]
        world[i] = world[parent] @ local if parent is not None else local
        bind = np.eye(4)
        bind[:3, :3] = Rotation.from_quat(nodes[i].get("rotation", [0, 0, 0, 1])).as_matrix()
        bind[:3, 3] = nodes[i].get("translation", [0, 0, 0])
        rest[i] = rest[parent] @ bind if parent is not None else bind

    inverse_bind = read(skin["inverseBindMatrices"], "MAT4").reshape(len(bones), 4, 4).transpose(0, 2, 1)
    reference = np.stack([rest[i] for i in bones])
    require(np.max(abs(reference @ inverse_bind - np.eye(4))) < 1e-5, "Inverse bind mismatch")
    animated = np.stack([world[i] for i in bones], axis=1)
    delta = animated @ inverse_bind
    motion = np.concatenate([delta, world[bottle][:, None]], axis=1)
    rotations = BASIS @ motion[:, :, :3, :3] @ BASIS.T
    q = Rotation.from_matrix(rotations.reshape(-1, 3, 3)).as_quat().reshape(FRAMES, -1, 4)
    # Keep each track in a consistent hemisphere for interpolation across keys.
    for frame in range(1, FRAMES):
        q[frame, np.sum(q[frame - 1] * q[frame], axis=1) < 0] *= -1
    xyz = motion[:, :, :3, 3] @ BASIS.T * 100
    keys = np.concatenate([xyz, q], axis=2).astype("<f4")

    # Verify the decoded float32 records against all original joint positions.
    bind_cm = reference[:, :3, 3] @ BASIS.T * 100
    decoded = Rotation.from_quat(keys[:, :, 3:].reshape(-1, 4)).as_matrix().reshape(rotations.shape)
    actual = keys[:, :-1, :3] + (decoded[:, :-1] @ bind_cm[..., None])[..., 0]
    error = np.max(abs(actual - animated[:, :, :3, 3] @ BASIS.T * 100))
    require(error < .001 and np.max(abs(decoded - rotations)) < 1e-5, "Round-trip mismatch")
    head = names.index(b"Head")
    mouth = bind_cm[head] + [-1.2, 9.5, 4.2]
    lips = keys[:, head, :3] + decoded[:, head] @ mouth
    rim = keys[:, -1, :3] + 26 * decoded[:, -1, :, 2]
    require(np.max(abs(lips[:27] - rim[:27])) < .01, "Bottle misses the opening sip")
    centers = keys[:, -1, :3] + 13 * decoded[:, -1, :, 2]
    require(np.linalg.norm(centers[183] - [-18.3, 46.4, 212.2]) < .01, "Release mismatch")
    require(centers[0, 2] > 140 and centers[128, 2] < 40 and abs(centers[-1, 2] - 3.8) < .1,
            "Expected side-on sip, low sweep and bottle resting on ground")

    for name, pivot in zip(names, bind_cm):
        print(f"{name.decode():16s}", pivot.round(3))
    print(f"Max joint error {error:.7f} cm", "bottle centers", centers[[0, 128, 183, 360]].round(3))
    header = struct.pack("<4sIII", b"JHS1", FRAMES, len(bones), FPS)
    records = header + b"".join(n.ljust(32, b"\0") for n in names) + keys.tobytes()
    bottle_mesh = doc["meshes"][nodes[bottle]["mesh"]]
    return {OUTPUT: records, PROP: bake_bottle(doc, blob, bottle_mesh, read)}


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("glb", type=Path)
    parser.add_argument("--check", action="store_true", help="Verify the existing clip without writing")
    args = parser.parse_args()
    for path, payload in bake(args.glb).items():
        if args.check:
            require(path.read_bytes() == payload, f"Existing {path.name} is out of date")
        elif not path.exists() or path.read_bytes() != payload:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(payload)
        print(path, len(payload), "bytes")
