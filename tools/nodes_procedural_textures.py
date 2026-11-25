# SPDX-License-Identifier: GPL-3.0-or-later
"""Cycles procedural texture nodes (MaterialNodes=11) in plugin/res/nodes/*.json.

Adds the full Blender/Cycles parameter set to org.cinecycles.node.noise and
org.cinecycles.node.voronoi (dimensions, fractal type/feature/metric, W, ...), and
creates Checker, Wave, Magic, Brick, White Noise and Gabor texture nodes cloned from
the Voronoi block (same include, UV Context port, menu category Texture).

Edits only those node blocks; every other byte is kept. A block must round-trip
unchanged through json before editing (canonical formatting), otherwise the file is
refused. Idempotent: rerunning rebuilds the same blocks. Port ids must match
plugin/source/material_nodes_ext_capture.inc (ExtraPort) and the output names in
material_image_export.inc.
"""
import copy
import json
import os
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "plugin", "res", "nodes")
TEMPLATE = "org.cinecycles.node.voronoi"
INDENT = 6
BIG = 1000000.0


def entry(fields):
    fast = []
    for key, value in fields:
        fast += [key, value]
    return {"referenceDataType": "net.maxon.interface.datadictionary-C",
            "_impl": {"_mode": 1, "_keyType": "net.maxon.datatype.internedid", "_fastData": fast}}


def ident(name, command="attribute"):
    return [("net.maxon.description.base.command", {"dataType": "net.maxon.datatype.id", "content": command}),
            ("net.maxon.description.base.identifier", {"dataType": "net.maxon.datatype.internedid", "content": name})]


def identifier(item):
    fast = item.get("_impl", {}).get("_fastData", [])
    for i in range(0, len(fast) - 1, 2):
        if fast[i] == "net.maxon.description.base.identifier":
            return fast[i + 1]["content"]
    return None


def base_id(name):
    return name.split("#", 1)[0] if name else name


# Port helpers: (id, kind, label, options). Kinds: float, int, bool, enum, vector, color,
# out_float, out_color, out_vector. Float/int options: default, data min/max, ui min/max.
def f(pid, label, default, lo, hi, ui_lo=None, ui_hi=None):
    return (pid, "float", label, dict(default=default, lo=lo, hi=hi,
                                      ui_lo=lo if ui_lo is None else ui_lo, ui_hi=hi if ui_hi is None else ui_hi))


def i(pid, label, default, lo, hi):
    return (pid, "int", label, dict(default=default, lo=lo, hi=hi))


def b(pid, label, default):
    return (pid, "bool", label, dict(default=default))


def e(pid, label, choices, default=None):
    return (pid, "enum", label, dict(choices=choices, default=default or choices[0][0]))


def vec(pid, label, default=(0, 0, 0)):
    return (pid, "vector", label, dict(default=default))


def col(pid, label, default):
    return (pid, "color", label, dict(default=default))


def out(pid, kind, label):
    return (pid, "out_" + kind, label, {})


VECTOR = vec("vector", "Vector (unconnected: tag UV)")
DIMENSIONS = e("dimensions", "Dimensions", [("1d", "1D"), ("2d", "2D"), ("3d", "3D"), ("4d", "4D")], "3d")

NODES = {
    "org.cinecycles.node.noise": ("Noise Texture [Cyclex]", [
        DIMENSIONS,
        e("noise_type", "Type", [("fbm", "fBM"), ("multifractal", "Multifractal"),
                                 ("hybrid_multifractal", "Hybrid Multifractal"),
                                 ("ridged_multifractal", "Ridged Multifractal"),
                                 ("hetero_terrain", "Hetero Terrain")]),
        b("normalize", "Normalize", True),
        VECTOR,
        f("w", "W", 0.0, -BIG, BIG, -10, 10),
        f("scale", "Scale", 5, 0, BIG, 0, 50),
        f("detail", "Detail", 2, 0, 15),
        f("roughness", "Roughness", 0.5, 0, 1),
        f("lacunarity", "Lacunarity", 2, 0, BIG, 0, 10),
        f("offset", "Offset", 0.0, -1000.0, 1000.0, -10, 10),
        f("gain", "Gain", 1, 0, 1000.0, 0, 10),
        f("distortion", "Distortion", 0, 0, BIG, 0, 10),
        out("factor", "float", "Factor"),
        out("color", "color", "Color"),
    ]),
    "org.cinecycles.node.voronoi": ("Voronoi Texture [Cyclex]", [
        DIMENSIONS,
        e("feature", "Feature", [("f1", "F1"), ("f2", "F2"), ("smooth_f1", "Smooth F1"),
                                 ("distance_to_edge", "Distance to Edge"),
                                 ("n_sphere_radius", "N-Sphere Radius")]),
        e("metric", "Distance Metric", [("euclidean", "Euclidean"), ("manhattan", "Manhattan"),
                                        ("chebychev", "Chebychev"), ("minkowski", "Minkowski")]),
        b("normalize", "Normalize", False),
        VECTOR,
        f("w", "W", 0.0, -BIG, BIG, -10, 10),
        f("scale", "Scale", 5, 0, BIG, 0, 50),
        f("detail", "Detail", 0, 0, 15),
        f("roughness", "Roughness", 0.5, 0, 1),
        f("lacunarity", "Lacunarity", 2, 0, BIG, 0, 10),
        f("smoothness", "Smoothness", 1, 0, 1),
        f("exponent", "Exponent", 0.5, 0, 32),
        f("randomness", "Randomness", 1, 0, 1),
        out("factor", "float", "Distance"),
        out("color", "color", "Color"),
        out("position", "vector", "Position"),
        out("out_w", "float", "W"),
        out("radius", "float", "Radius"),
    ]),
    "org.cinecycles.node.checker": ("Checker Texture [Cyclex]", [
        VECTOR,
        col("color1", "Color 1", (0.8, 0.8, 0.8)),
        col("color2", "Color 2", (0.2, 0.2, 0.2)),
        f("scale", "Scale", 5, -BIG, BIG, 0, 50),
        out("color", "color", "Color"),
        out("factor", "float", "Factor"),
    ]),
    "org.cinecycles.node.wave": ("Wave Texture [Cyclex]", [
        e("wave_type", "Type", [("bands", "Bands"), ("rings", "Rings")]),
        e("bands_direction", "Bands Direction", [("x", "X"), ("y", "Y"), ("z", "Z"), ("diagonal", "Diagonal")]),
        e("rings_direction", "Rings Direction", [("x", "X"), ("y", "Y"), ("z", "Z"), ("spherical", "Spherical")]),
        e("profile", "Profile", [("sine", "Sine"), ("saw", "Saw"), ("triangle", "Triangle")]),
        VECTOR,
        f("scale", "Scale", 5, -BIG, BIG, 0, 50),
        f("distortion", "Distortion", 0, -BIG, BIG, -10, 10),
        f("detail", "Detail", 2, 0, 15),
        f("detail_scale", "Detail Scale", 1, -BIG, BIG, 0, 10),
        f("detail_roughness", "Detail Roughness", 0.5, 0, 1),
        f("phase_offset", "Phase Offset", 0, -BIG, BIG, -100, 100),
        out("color", "color", "Color"),
        out("factor", "float", "Factor"),
    ]),
    "org.cinecycles.node.magic": ("Magic Texture [Cyclex]", [
        i("depth", "Depth", 2, 0, 10),
        VECTOR,
        f("scale", "Scale", 5, -BIG, BIG, 0, 50),
        f("distortion", "Distortion", 1, -BIG, BIG, -10, 10),
        out("color", "color", "Color"),
        out("factor", "float", "Factor"),
    ]),
    "org.cinecycles.node.brick": ("Brick Texture [Cyclex]", [
        f("offset", "Offset", 0.5, 0, 1),
        i("offset_frequency", "Offset Frequency", 2, 1, 99),
        f("squash", "Squash", 1, 0, 99, 0, 10),
        i("squash_frequency", "Squash Frequency", 2, 1, 99),
        VECTOR,
        col("color1", "Color 1", (0.8, 0.8, 0.8)),
        col("color2", "Color 2", (0.2, 0.2, 0.2)),
        col("mortar", "Mortar", (0.0, 0.0, 0.0)),
        f("scale", "Scale", 5, -BIG, BIG, 0, 50),
        f("mortar_size", "Mortar Size", 0.02, 0, 0.125),
        f("mortar_smooth", "Mortar Smooth", 0.1, 0, 1),
        f("bias", "Bias", 0, -1, 1),
        f("brick_width", "Brick Width", 0.5, 0.01, 100, 0.01, 2),
        f("row_height", "Row Height", 0.25, 0.01, 100, 0.01, 2),
        out("color", "color", "Color"),
        out("factor", "float", "Factor"),
    ]),
    "org.cinecycles.node.white_noise": ("White Noise Texture [Cyclex]", [
        DIMENSIONS,
        VECTOR,
        f("w", "W", 0.0, -BIG, BIG, -10, 10),
        out("value", "float", "Value"),
        out("color", "color", "Color"),
    ]),
    "org.cinecycles.node.gabor": ("Gabor Texture [Cyclex]", [
        e("gabor_type", "Type", [("2d", "2D"), ("3d", "3D")]),
        VECTOR,
        f("scale", "Scale", 5, -BIG, BIG, 0, 50),
        f("frequency", "Frequency", 2, 0, BIG, 0, 10),
        f("anisotropy", "Anisotropy", 1, 0, 1),
        f("orientation_2d", "Orientation 2D (degrees)", 45, -BIG, BIG, -180, 180),
        vec("orientation_3d", "Orientation 3D", (1.41421356, 1.41421356, 0.0)),
        out("value", "float", "Value"),
        out("phase", "float", "Phase"),
        out("intensity", "float", "Intensity"),
    ]),
}
ORDER = list(NODES)  # New nodes are inserted after the template in this order.


def number(v):
    return {"dataType": "float64", "content": v}


def data_entry(port):
    pid, kind, _label, o = port
    if kind.startswith("out_"):
        dtype = {"out_float": "float", "out_color": "net.maxon.parametrictype.col<3,float>",
                 "out_vector": "net.maxon.parametrictype.vec<3,float64>"}[kind]
        fields = ident(pid) + [
            ("net.maxon.description.data.base.classification", {"dataType": "net.maxon.datatype.id", "content": "output"}),
            ("net.maxon.description.data.base.datatype", {"dataType": "net.maxon.datatype.id", "content": dtype})]
        if kind != "out_float":
            fields.append(("net.maxon.node.attribute.ispreviewport", {"dataType": "bool", "content": True}))
        return entry(fields)
    fields = ident(pid) + [("net.maxon.description.data.base.classification",
                            {"dataType": "net.maxon.datatype.id", "content": "input"})]

    def dtype(value):
        fields.append(("net.maxon.description.data.base.datatype", {"dataType": "net.maxon.datatype.id", "content": value}))

    def default(data_type, value):
        fields.append(("net.maxon.description.data.base.defaultvalue", {"dataType": data_type, "content": value}))

    if kind == "float":
        dtype("float")
        default("float64", o["default"])
        fields += [("net.maxon.description.data.base.limitvalue", {"dataType": "net.maxon.datatype.id", "content": "both"}),
                   ("net.maxon.description.data.base.minvalue", number(o["lo"])),
                   ("net.maxon.description.data.base.maxvalue", number(o["hi"]))]
    elif kind == "int":
        dtype("int")
        default("int64", o["default"])
    elif kind == "bool":
        dtype("bool")
        default("bool", o["default"])
    elif kind == "enum":
        dtype("net.maxon.datatype.internedid")
        default("net.maxon.datatype.internedid", o["default"])
        fields.append(("net.maxon.description.data.base.enum",
                       {"dataType": "(net.maxon.datatype.id,net.maxon.datatype.data)", "isArray": True,
                        "content": [{"_0": c, "_1": {"dataType": "net.maxon.datatype.internedid", "content": c}}
                                    for c, _ in o["choices"]]}))
    elif kind == "vector":
        dtype("net.maxon.parametrictype.vec<3,float64>")
        x, y, z = o["default"]
        default("net.maxon.parametrictype.vec<3,float64>", {"x": x, "y": y, "z": z})
        fields.append(("net.maxon.description.data.base.limitvalue", {"dataType": "net.maxon.datatype.id", "content": "none"}))
    elif kind == "color":
        dtype("net.maxon.parametrictype.col<3,float>")
        r, g, bb = o["default"]
        default("net.maxon.parametrictype.col<3,float64>", {"r": r, "g": g, "b": bb})
        fields.append(("net.maxon.description.data.base.limitvalue", {"dataType": "net.maxon.datatype.id", "content": "none"}))
    return entry(fields)


def ui_entry(port):
    pid, kind, _label, o = port
    group = "net.maxon.node.base.group.outputs" if kind.startswith("out_") else "net.maxon.node.base.group.inputs"
    fields = ident(pid)
    if kind == "float":
        fields += [("net.maxon.description.ui.base.addminmax.limitvalue", {"dataType": "bool", "content": True}),
                   ("net.maxon.description.ui.base.addminmax.maxvalue", number(o["ui_hi"])),
                   ("net.maxon.description.ui.base.addminmax.minvalue", number(o["ui_lo"])),
                   ("net.maxon.description.ui.base.addminmax.stepvalue", number(0.001))]
    fields.append(("net.maxon.description.ui.base.groupid", {"dataType": "net.maxon.datatype.internedid", "content": group}))
    gui = {"float": "net.maxon.ui.number", "int": "net.maxon.ui.number", "bool": "net.maxon.ui.bool",
           "enum": "net.maxon.ui.enum", "vector": "net.maxon.ui.number", "color": "net.maxon.ui.color"}.get(kind)
    if gui:
        fields.append(("net.maxon.description.ui.base.guitypeid", {"dataType": "net.maxon.datatype.id", "content": gui}))
    if kind == "float":
        fields.append(("net.maxon.description.ui.net.maxon.ui.number.slider", {"dataType": "bool", "content": True}))
    return entry(fields)


def string_entries(port):
    pid, kind, label, o = port

    def text(name, value, command="attribute"):
        return entry(ident(name, command) + [("net.maxon.description.string.base.translatedstring",
                                              {"dataType": "net.maxon.interface.string-C", "content": value})])
    out = [text(pid, label)]
    if kind == "enum":
        out += [text(pid + "#enum#" + c, l, "string") for c, l in o["choices"]]
    return out


def kind_of(desc):
    for item in desc:
        keys = item.get("_impl", {}).get("_fastData", [])[0::2]
        if any(k.startswith("net.maxon.description.string.") for k in keys): return "string"
        if any(k.startswith("net.maxon.description.ui.base.group") for k in keys): return "ui"
        if any(k.startswith("net.maxon.description.data.base.datatype") for k in keys): return "data"
    return None


def build(template, node_id, kind):
    """Node block from the Voronoi template: include + UV Context + ports from NODES."""
    title, ports = NODES[node_id]
    value = copy.deepcopy(template)
    desc = value["_description"]
    head = [d for d in desc if identifier(d) in ("net.maxon.node.base", "context")]
    if len(head) != 2:
        sys.exit("template %s lacks include/context entries" % TEMPLATE)
    body = []
    if kind == "string":
        body.append(entry(ident("net.maxon.object.base.name") + [
            ("net.maxon.description.string.base.translatedstring",
             {"dataType": "net.maxon.interface.string-C", "content": title})]))
    for port in ports:
        if kind == "data": body.append(data_entry(port))
        elif kind == "ui": body.append(ui_entry(port))
        else: body += string_entries(port)
    # Strings: include, name, context label; data/ui: include, context.
    value["_description"] = [head[0]] + (body[:1] if kind == "string" else []) + [head[1]] + (body[1:] if kind == "string" else body)
    return value


def dump(value):
    return json.dumps(value, indent=2, ensure_ascii=False).replace("\n", "\n" + " " * INDENT)


def spans(text, node_id):
    """(start, end) of every top-level list value that follows the node id."""
    key = "\n" + " " * INDENT + '"%s",\n' % node_id + " " * INDENT + "{"
    pos, dec, out = 0, json.JSONDecoder(), []
    while True:
        k = text.find(key, pos)
        if k < 0: return out
        start = k + len(key) - 1
        _, end = dec.raw_decode(text, start)
        out.append((k, start, end))
        pos = end


def process(path):
    text = open(path, "rb").read().decode("utf-8")
    nl = "\r\n" if "\r\n" in text else "\n"
    work = text.replace("\r\n", "\n")
    templates = spans(work, TEMPLATE)
    if not templates:
        sys.exit("%s: no %s block" % (path, TEMPLATE))
    # Remove previously generated new-node blocks (idempotence), last first.
    for node_id in ORDER:
        if node_id in ("org.cinecycles.node.noise", TEMPLATE): continue
        for k, _start, end in reversed(spans(work, node_id)):
            prefix = work.rfind(",", 0, k)  # the comma that precedes this list item
            work = work[:prefix] + work[end:]
    for k, start, end in reversed(spans(work, TEMPLATE)):
        original = work[start:end]
        value = json.loads(original)
        if dump(value) != original:
            sys.exit("refusing %s: %s block is not canonically formatted" % (path, TEMPLATE))
        kind = kind_of(value["_description"])
        added = ""
        for node_id in ORDER:
            if node_id in ("org.cinecycles.node.noise", TEMPLATE): continue
            added += ",\n" + " " * INDENT + '"%s",\n' % node_id + " " * INDENT + dump(build(value, node_id, kind))
        work = work[:start] + dump(build(value, TEMPLATE, kind)) + added + work[end:]
        print("%s: %s voronoi + new nodes" % (os.path.basename(path), kind))
    for k, start, end in reversed(spans(work, "org.cinecycles.node.noise")):
        original = work[start:end]
        value = json.loads(original)
        if dump(value) != original:
            sys.exit("refusing %s: noise block is not canonically formatted" % path)
        kind = kind_of(value["_description"])
        work = work[:start] + dump(build(value, "org.cinecycles.node.noise", kind)) + work[end:]
        print("%s: %s noise" % (os.path.basename(path), kind))
    json.loads(work)  # whole file must stay valid JSON
    open(path, "wb").write(work.replace("\n", nl).encode("utf-8"))


def main():
    for name in sorted(os.listdir(ROOT)):
        if name.endswith(".json"):
            process(os.path.join(ROOT, name))


if __name__ == "__main__":
    main()
