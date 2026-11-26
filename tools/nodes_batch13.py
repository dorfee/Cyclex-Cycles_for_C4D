# SPDX-License-Identifier: GPL-3.0-or-later
"""Cyclex color/vector/input/shader node batch in plugin/res/nodes/*.json.

Creates org.cinecycles.node.* blocks (Texture Coordinate, UV Map, Ambient Occlusion, Bevel,
Hue/Saturation/Value, Bright/Contrast, Gamma, Invert, Separate/Combine Color, Map Range, Clamp,
Separate/Combine XYZ, Vector Transform, Mapping, Diffuse/Glossy BSDF, Emission, Add Shader,
Holdout) from the canonical Voronoi block. Each node has its own menu category.

Port kinds the shared helper lacks (shader closure in/out, string input) are built here;
everything else is delegated to nodes_procedural_textures.

Edits nothing else; the new blocks follow the Voronoi template. Idempotent. Port ids must
match plugin/source/material_nodes_ext_capture.inc (ExtraPort) and material_image_export.inc.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import nodes_procedural_textures as g  # noqa: E402  shared port/entry helpers

BIG = g.BIG
IN = "org.cinecycles.assetcategory.cyclex.input"
COL = "org.cinecycles.assetcategory.cyclex.color"
VEC = "org.cinecycles.assetcategory.cyclex.vector"
SHD = "org.cinecycles.assetcategory.cyclex.shader"
CHOICES_MODE = [("rgb", "RGB"), ("hsv", "HSV"), ("hsl", "HSL")]
CHOICES_CLAMP_RANGE = [("minmax", "Min Max"), ("range", "Range")]


def sh(pid, label):
    return (pid, "shader", label, {})


def osh(pid, label):
    return (pid, "out_shader", label, {})


def st(pid, label):
    return (pid, "string", label, {})


NODES = {
    "org.cinecycles.node.texture_coordinate": ("Texture Coordinate [Cyclex]", IN, [
        g.out("generated", "vector", "Generated"),
        g.out("normal", "vector", "Normal"),
        g.out("uv", "vector", "UV"),
        g.out("object", "vector", "Object"),
        g.out("camera", "vector", "Camera"),
        g.out("window", "vector", "Window"),
        g.out("reflection", "vector", "Reflection"),
    ]),
    "org.cinecycles.node.uv_map": ("UV Map [Cyclex]", IN, [
        st("uv_map", "UV Map (UVW tag name; empty: Material Tag UV)"),
        g.out("uv", "vector", "UV"),
    ]),
    "org.cinecycles.node.ambient_occlusion": ("Ambient Occlusion [Cyclex]", IN, [
        g.col("color", "Color", (1, 1, 1)),
        g.f("distance", "Distance (cm)", 100, 0, BIG, 0, 1000),
        g.vec("normal", "Normal (unconnected: shading normal)"),
        g.i("samples", "Samples", 16, 1, 128),
        g.b("inside", "Inside", False),
        g.b("only_local", "Only Local", False),
        g.out("out_color", "color", "Color"),
        g.out("ao", "float", "AO"),
    ]),
    "org.cinecycles.node.bevel": ("Bevel [Cyclex]", IN, [
        g.f("radius", "Radius (cm)", 5, 0, BIG, 0, 20),
        g.vec("normal", "Normal (unconnected: shading normal)"),
        g.i("samples", "Samples", 4, 1, 16),
        g.out("out_normal", "vector", "Normal"),
    ]),
    "org.cinecycles.node.hue_saturation": ("Hue/Saturation/Value [Cyclex]", COL, [
        g.f("hue", "Hue", 0.5, 0, 1),
        g.f("saturation", "Saturation", 1, 0, BIG, 0, 2),
        g.f("value", "Value", 1, 0, BIG, 0, 2),
        g.f("factor", "Fac", 1, 0, 1),
        g.col("color", "Color", (0.8, 0.8, 0.8)),
        g.out("out_color", "color", "Color"),
    ]),
    "org.cinecycles.node.bright_contrast": ("Bright/Contrast [Cyclex]", COL, [
        g.col("color", "Color", (1, 1, 1)),
        g.f("bright", "Bright", 0, -BIG, BIG, -1, 1),
        g.f("contrast", "Contrast", 0, -BIG, BIG, -1, 1),
        g.out("out_color", "color", "Color"),
    ]),
    "org.cinecycles.node.gamma": ("Gamma [Cyclex]", COL, [
        g.col("color", "Color", (1, 1, 1)),
        g.f("gamma", "Gamma", 1, 0, BIG, 0, 5),
        g.out("out_color", "color", "Color"),
    ]),
    "org.cinecycles.node.invert": ("Invert Color [Cyclex]", COL, [
        g.f("factor", "Fac", 1, 0, 1),
        g.col("color", "Color", (0, 0, 0)),
        g.out("out_color", "color", "Color"),
    ]),
    "org.cinecycles.node.separate_color": ("Separate Color [Cyclex]", COL, [
        g.e("mode", "Mode", CHOICES_MODE, "rgb"),
        g.col("color", "Color", (0.8, 0.8, 0.8)),
        g.out("red", "float", "Red"),
        g.out("green", "float", "Green"),
        g.out("blue", "float", "Blue"),
    ]),
    "org.cinecycles.node.combine_color": ("Combine Color [Cyclex]", COL, [
        g.e("mode", "Mode", CHOICES_MODE, "rgb"),
        g.f("red", "Red", 0, -BIG, BIG, 0, 1),
        g.f("green", "Green", 0, -BIG, BIG, 0, 1),
        g.f("blue", "Blue", 0, -BIG, BIG, 0, 1),
        g.out("color", "color", "Color"),
    ]),
    "org.cinecycles.node.map_range": ("Map Range [Cyclex]", VEC, [
        g.e("range_type", "Interpolation", [("linear", "Linear"), ("stepped", "Stepped Linear"),
                                            ("smoothstep", "Smooth Step"), ("smootherstep", "Smoother Step")],
            "linear"),
        g.f("value", "Value", 1, -BIG, BIG, 0, 1),
        g.f("from_min", "From Min", 0, -BIG, BIG, 0, 1),
        g.f("from_max", "From Max", 1, -BIG, BIG, 0, 1),
        g.f("to_min", "To Min", 0, -BIG, BIG, 0, 1),
        g.f("to_max", "To Max", 1, -BIG, BIG, 0, 1),
        g.f("steps", "Steps", 4, 0, BIG, 0, 10),
        g.b("clamp", "Clamp", True),
        g.out("result", "float", "Result"),
    ]),
    "org.cinecycles.node.clamp": ("Clamp [Cyclex]", VEC, [
        g.e("clamp_type", "Clamp Type", CHOICES_CLAMP_RANGE, "minmax"),
        g.f("value", "Value", 1, -BIG, BIG, 0, 1),
        g.f("min", "Min", 0, -BIG, BIG, 0, 1),
        g.f("max", "Max", 1, -BIG, BIG, 0, 1),
        g.out("result", "float", "Result"),
    ]),
    "org.cinecycles.node.separate_xyz": ("Separate XYZ [Cyclex]", VEC, [
        g.vec("vector", "Vector"),
        g.out("x", "float", "X"),
        g.out("y", "float", "Y"),
        g.out("z", "float", "Z"),
    ]),
    "org.cinecycles.node.combine_xyz": ("Combine XYZ [Cyclex]", VEC, [
        g.f("x", "X", 0, -BIG, BIG, -1, 1),
        g.f("y", "Y", 0, -BIG, BIG, -1, 1),
        g.f("z", "Z", 0, -BIG, BIG, -1, 1),
        g.out("vector", "vector", "Vector"),
    ]),
    "org.cinecycles.node.vector_transform": ("Vector Transform [Cyclex]", VEC, [
        g.e("transform_type", "Type", [("point", "Point"), ("vector", "Vector"), ("normal", "Normal")], "vector"),
        g.e("convert_from", "Convert From", [("world", "World"), ("object", "Object"), ("camera", "Camera")], "world"),
        g.e("convert_to", "Convert To", [("world", "World"), ("object", "Object"), ("camera", "Camera")], "object"),
        g.vec("vector", "Vector"),
        g.out("out_vector", "vector", "Vector"),
    ]),
    "org.cinecycles.node.mapping": ("Mapping [Cyclex]", VEC, [
        g.e("mapping_type", "Type", [("point", "Point"), ("texture", "Texture"),
                                     ("vector", "Vector"), ("normal", "Normal")], "point"),
        g.vec("vector", "Vector (unconnected: tag UV)"),
        g.vec("location", "Location (m)"),
        g.vec("rotation", "Rotation (degrees)"),
        g.vec("scale", "Scale", (1, 1, 1)),
        g.out("out_vector", "vector", "Vector"),
    ]),
    "org.cinecycles.node.diffuse_bsdf": ("Diffuse BSDF [Cyclex]", SHD, [
        g.col("color", "Color", (0.8, 0.8, 0.8)),
        g.f("roughness", "Roughness", 0, 0, 1),
        g.vec("normal", "Normal (unconnected: shading normal)"),
        osh("shader", "BSDF"),
    ]),
    "org.cinecycles.node.glossy_bsdf": ("Glossy BSDF [Cyclex]", SHD, [
        g.e("distribution", "Distribution", [("beckmann", "Beckmann"), ("ggx", "GGX"),
                                             ("ashikhmin_shirley", "Ashikhmin-Shirley"),
                                             ("multi_ggx", "Multiscatter GGX")], "multi_ggx"),
        g.col("color", "Color", (0.8, 0.8, 0.8)),
        g.f("roughness", "Roughness", 0.5, 0, 1),
        g.f("anisotropy", "Anisotropy", 0, -1, 1),
        g.f("rotation", "Rotation", 0, 0, 1),
        g.vec("normal", "Normal (unconnected: shading normal)"),
        g.vec("tangent", "Tangent (unconnected: UV tangent)"),
        osh("shader", "BSDF"),
    ]),
    "org.cinecycles.node.emission": ("Emission [Cyclex]", SHD, [
        g.col("color", "Color", (1, 1, 1)),
        g.f("strength", "Strength", 1, 0, BIG, 0, 10),
        osh("shader", "Emission"),
    ]),
    "org.cinecycles.node.add_shader": ("Add Shader [Cyclex]", SHD, [
        sh("shader1", "Shader"),
        sh("shader2", "Shader"),
        osh("shader", "Shader"),
    ]),
    "org.cinecycles.node.holdout": ("Holdout [Cyclex]", SHD, [
        osh("shader", "Holdout"),
    ]),
}


def data_entry(port):
    pid, kind, _label, _o = port
    if kind in ("shader", "out_shader"):
        direction = "output" if kind == "out_shader" else "input"
        return g.entry(g.ident(pid) + [
            ("net.maxon.description.data.base.classification", {"dataType": "net.maxon.datatype.id", "content": direction}),
            ("net.maxon.description.data.base.datatype", {"dataType": "net.maxon.datatype.id", "content": "org.cinecycles.datatype.shader"})])
    if kind == "string":
        return g.entry(g.ident(pid) + [
            ("net.maxon.description.data.base.classification", {"dataType": "net.maxon.datatype.id", "content": "input"}),
            ("net.maxon.description.data.base.datatype", {"dataType": "net.maxon.datatype.id", "content": "net.maxon.interface.string-C"}),
            ("net.maxon.description.data.base.defaultvalue", {"dataType": "net.maxon.interface.string-C", "content": ""})])
    return g.data_entry(port)


def ui_entry(port):
    pid, kind, _label, _o = port
    if kind in ("shader", "out_shader"):
        group = "net.maxon.node.base.group.outputs" if kind == "out_shader" else "net.maxon.node.base.group.inputs"
        return g.entry(g.ident(pid) + [
            ("net.maxon.description.ui.base.groupid", {"dataType": "net.maxon.datatype.internedid", "content": group})])
    if kind == "string":
        return g.entry(g.ident(pid) + [
            ("net.maxon.description.ui.base.groupid", {"dataType": "net.maxon.datatype.internedid", "content": "net.maxon.node.base.group.inputs"}),
            ("net.maxon.description.ui.base.guitypeid", {"dataType": "net.maxon.datatype.id", "content": "net.maxon.ui.string"})])
    return g.ui_entry(port)


def build(template, node_id, kind):
    import copy
    title, category, ports = NODES[node_id]
    value = copy.deepcopy(template)
    head = [d for d in value["_description"] if g.identifier(d) == "net.maxon.node.base"]
    if len(head) != 1:
        sys.exit("template lacks the include entry")
    body = []
    if kind == "string":
        body.append(g.entry(g.ident("net.maxon.object.base.name") + [
            ("net.maxon.description.string.base.translatedstring",
             {"dataType": "net.maxon.interface.string-C", "content": title})]))
    for port in ports:
        if kind == "data": body.append(data_entry(port))
        elif kind == "ui": body.append(ui_entry(port))
        else: body += g.string_entries(port)
    value["_description"] = head + body
    if kind == "ui":
        fast = value["_info"]["_impl"]["_fastData"]
        for i in range(0, len(fast) - 1, 2):
            if fast[i] == "net.maxon.description.ui.info.menucategory":
                fast[i + 1]["content"] = category
    return value


def process(path):
    text = open(path, "rb").read().decode("utf-8")
    nl = "\r\n" if "\r\n" in text else "\n"
    work = text.replace("\r\n", "\n")
    for node_id in NODES:  # idempotence: drop previously generated blocks
        for k, _start, end in reversed(g.spans(work, node_id)):
            work = work[:work.rfind(",", 0, k)] + work[end:]
    templates = g.spans(work, g.TEMPLATE)
    if not templates:
        sys.exit("%s: no Voronoi template" % path)
    for _k, start, end in reversed(templates):
        value = json.loads(work[start:end])
        if g.dump(value) != work[start:end]:
            sys.exit("refusing %s: Voronoi block is not canonically formatted" % path)
        kind = g.kind_of(value["_description"])
        added = ""
        for node_id in NODES:
            added += ",\n" + " " * g.INDENT + '"%s",\n' % node_id + " " * g.INDENT + g.dump(build(value, node_id, kind))
        work = work[:end] + added + work[end:]
        print("%s: %s batch13 nodes added (%d)" % (os.path.basename(path), kind, len(NODES)))
    json.loads(work)  # whole file must stay valid JSON
    open(path, "wb").write(work.replace("\n", nl).encode("utf-8"))


def main():
    for name in sorted(os.listdir(g.ROOT)):
        if name.endswith(".json"):
            process(os.path.join(g.ROOT, name))


if __name__ == "__main__":
    main()
