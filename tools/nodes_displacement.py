# SPDX-License-Identifier: GPL-3.0-or-later
"""Cycles displacement nodes (MaterialNodes=12) in plugin/res/nodes/*.json.

Creates org.cinecycles.node.displacement and org.cinecycles.node.vector_displacement
(menu category Vector, like Blender) from the canonical Voronoi block, without its UV
Context port, and turns Material Output "displacement" into a vector input (the
Displacement node output) by removing its old midlevel/scale ports. The method
(Bump/True/Both) stays on Material Output.

Edits only those blocks and Material Output entries; every other byte is kept. The new
blocks follow the Material Output block. Idempotent. Port ids must match
plugin/source/material_nodes_ext_capture.inc (ExtraPort) and material_image_export.inc.
"""
import copy
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import nodes_procedural_textures as g  # noqa: E402  shared port/entry helpers

OUTPUT = "org.cinecycles.node.material_output"
CATEGORY = "org.cinecycles.assetcategory.cyclex.vector"
BIG = g.BIG
NODES = {
    "org.cinecycles.node.displacement": ("Displacement [Cyclex]", [
        g.e("space", "Space", [("object", "Object Space"), ("world", "World Space")]),
        g.f("height", "Height", 0.0, -BIG, BIG, 0, 1),
        g.f("midlevel", "Midlevel", 0.5, -BIG, BIG, 0, 1),
        g.f("scale", "Scale (cm)", 10.0, -BIG, BIG, 0, 100),
        g.vec("normal", "Normal (unconnected: shading normal)"),
        g.out("displacement", "vector", "Displacement"),
    ]),
    "org.cinecycles.node.vector_displacement": ("Vector Displacement [Cyclex]", [
        g.e("space", "Space", [("tangent", "Tangent Space"), ("object", "Object Space"), ("world", "World Space")]),
        g.col("vector", "Vector", (0.0, 0.0, 0.0)),
        g.f("midlevel", "Midlevel", 0.0, -BIG, BIG, 0, 1),
        g.f("scale", "Scale (cm)", 10.0, -BIG, BIG, 0, 100),
        g.out("displacement", "vector", "Displacement"),
    ]),
}
OUTPUT_PORT = g.vec("displacement", "Displacement")
REMOVED = ("displacement_midlevel", "displacement_scale")


def build(template, node_id, kind):
    title, ports = NODES[node_id]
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
        if kind == "data": body.append(g.data_entry(port))
        elif kind == "ui": body.append(g.ui_entry(port))
        else: body += g.string_entries(port)
    value["_description"] = head + body
    if kind == "ui":
        fast = value["_info"]["_impl"]["_fastData"]
        for i in range(0, len(fast) - 1, 2):
            if fast[i] == "net.maxon.description.ui.info.menucategory":
                fast[i + 1]["content"] = CATEGORY
    return value


def items(text, start, end):
    """(item_start, item_end) of every element of the block's _description list."""
    key = '"_description": ['
    k = text.find(key, start, end)
    if k < 0:
        sys.exit("Material Output block has no _description")
    pos, dec, out = k + len(key), json.JSONDecoder(), []
    while True:
        while text[pos] in " \n,":
            pos += 1
        if text[pos] == "]":
            return out
        _, stop = dec.raw_decode(text, pos)
        out.append((pos, stop))
        pos = stop


def edit_output(work, start, end, kind):
    """Rewrite the Material Output displacement entries inside [start, end)."""
    changed = 0
    for a, b in reversed(items(work, start, end)):
        item = json.loads(work[a:b])
        name = g.identifier(item)
        if name in REMOVED:
            prefix = work.rfind(",", 0, a)
            work = work[:prefix] + work[b:]
            changed += 1
        elif name == "displacement":
            if kind == "data": new = g.data_entry(OUTPUT_PORT)
            elif kind == "ui": new = g.ui_entry(OUTPUT_PORT)
            else: new = g.string_entries(OUTPUT_PORT)[0]
            column = a - work.rfind("\n", 0, a) - 1
            text = json.dumps(new, indent=2, ensure_ascii=False).replace("\n", "\n" + " " * column)
            if text != work[a:b]:
                work = work[:a] + text + work[b:]
                changed += 1
    return work, changed


def process(path):
    text = open(path, "rb").read().decode("utf-8")
    nl = "\r\n" if "\r\n" in text else "\n"
    work = text.replace("\r\n", "\n")
    for node_id in NODES:  # idempotence: drop previously generated blocks
        for k, _start, end in reversed(g.spans(work, node_id)):
            work = work[:work.rfind(",", 0, k)] + work[end:]
    templates = g.spans(work, g.TEMPLATE)
    outputs = g.spans(work, OUTPUT)
    if not templates or len(templates) != len(outputs):
        sys.exit("%s: expected one Voronoi template per Material Output block" % path)
    kinds = {}
    for _k, start, end in templates:
        value = json.loads(work[start:end])
        if g.dump(value) != work[start:end]:
            sys.exit("refusing %s: Voronoi block is not canonically formatted" % path)
        kinds[g.kind_of(value["_description"])] = value
    for _k, start, end in reversed(outputs):
        kind = g.kind_of(json.loads(work[start:end])["_description"])
        if kind not in kinds:
            sys.exit("%s: no %s Voronoi template" % (path, kind))
        added = ""
        for node_id in NODES:
            added += ",\n" + " " * g.INDENT + '"%s",\n' % node_id + " " * g.INDENT + g.dump(build(kinds[kind], node_id, kind))
        work = work[:end] + added + work[end:]
        work, changed = edit_output(work, start, end, kind)
        print("%s: %s output entries changed %d, displacement nodes added" % (os.path.basename(path), kind, changed))
    json.loads(work)  # whole file must stay valid JSON
    open(path, "wb").write(work.replace("\n", nl).encode("utf-8"))


def main():
    for name in sorted(os.listdir(g.ROOT)):
        if name.endswith(".json"):
            process(os.path.join(g.ROOT, name))


if __name__ == "__main__":
    main()
