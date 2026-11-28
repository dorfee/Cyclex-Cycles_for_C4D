# SPDX-License-Identifier: GPL-3.0-or-later
"""Cyclex Attribute and Color Attribute nodes (menu category Input, like UV Map) in
plugin/res/nodes/*.json.

Creates org.cinecycles.node.attribute (Vertex Color or Vertex Map tag by name) and
org.cinecycles.node.color_attribute (Vertex Color tag, first one when the name is empty)
from the canonical Voronoi block. Port ids must match plugin/source/material_nodes_ext_capture.inc
(ExtraPort) and material_image_export.inc.

Edits nothing else; the new blocks follow the Voronoi template. Idempotent.
"""
import copy
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import nodes_procedural_textures as g  # noqa: E402  shared port/entry helpers
import nodes_batch13 as b13  # noqa: E402  string/shader-aware port entry helpers

CATEGORY = "org.cinecycles.assetcategory.cyclex.input"


def st(pid, label):
    return (pid, "string", label, {})


NODES = {
    "org.cinecycles.node.attribute": ("Attribute [Cyclex]", [
        st("attribute_name", "Name (Vertex Color or Vertex Map tag; empty: first Vertex Color)"),
        g.out("color", "color", "Color"),
        g.out("vector", "vector", "Vector"),
        g.out("fac", "float", "Fac"),
        g.out("alpha", "float", "Alpha"),
    ]),
    "org.cinecycles.node.color_attribute": ("Color Attribute [Cyclex]", [
        st("attribute_name", "Name (Vertex Color tag; empty: first)"),
        g.out("color", "color", "Color"),
        g.out("alpha", "float", "Alpha"),
    ]),
}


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
        if kind == "data": body.append(b13.data_entry(port))
        elif kind == "ui": body.append(b13.ui_entry(port))
        else: body += g.string_entries(port)
    value["_description"] = head + body
    if kind == "ui":
        fast = value["_info"]["_impl"]["_fastData"]
        for i in range(0, len(fast) - 1, 2):
            if fast[i] == "net.maxon.description.ui.info.menucategory":
                fast[i + 1]["content"] = CATEGORY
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
        print("%s: %s attribute nodes added (%d)" % (os.path.basename(path), kind, len(NODES)))
    json.loads(work)  # whole file must stay valid JSON
    open(path, "wb").write(work.replace("\n", nl).encode("utf-8"))


def main():
    for name in sorted(os.listdir(g.ROOT)):
        if name.endswith(".json"):
            process(os.path.join(g.ROOT, name))


if __name__ == "__main__":
    main()
