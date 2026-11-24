# SPDX-License-Identifier: GPL-3.0-or-later
"""Add the Animation group (image sequences) to org.cinecycles.node.image.

Edits only the image node block in plugin/res/nodes/*.json; every other byte
is kept. The block must round-trip unchanged through json before editing, so a
hand-formatted block is refused instead of being reformatted. Idempotent.
Port set mirrors the Redshift Texture "file" port bundle (animation, timing,
range, loops, frame start/end, frame rate, start offset).
"""
import json
import os
import sys

NODE = "org.cinecycles.node.image"
GROUP = "org.cinecycles.image.group.animation"
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "plugin", "res", "nodes")


def entry(fields):
    fast = []
    for key, value in fields:
        fast += [key, value]
    return {"referenceDataType": "net.maxon.interface.datadictionary-C",
            "_impl": {"_mode": 1, "_keyType": "net.maxon.datatype.internedid", "_fastData": fast}}


def ident(name):
    return [("net.maxon.description.base.command", {"dataType": "net.maxon.datatype.id", "content": "attribute"}),
            ("net.maxon.description.base.identifier", {"dataType": "net.maxon.datatype.internedid", "content": name})]


def enum_value(choices):
    return {"dataType": "(net.maxon.datatype.id,net.maxon.datatype.data)", "isArray": True,
            "content": [{"_0": c, "_1": {"dataType": "net.maxon.datatype.internedid", "content": c}} for c in choices]}


# (id, datatype, default, enum choices, label, enum labels, gui)
PORTS = [
    ("animation", "net.maxon.datatype.internedid", ("net.maxon.datatype.internedid", "off"),
     ["off", "once", "loop", "pingpong"], "Mode", ["Off", "Once", "Loop", "Ping-Pong"], "net.maxon.ui.enum"),
    ("timing", "net.maxon.datatype.internedid", ("net.maxon.datatype.internedid", "frame"),
     ["frame", "time", "range"], "Timing", ["Frame", "Time", "Range"], "net.maxon.ui.enum"),
    ("range_start", "int", ("int64", 0), None, "Range Start", None, "net.maxon.ui.number"),
    ("range_end", "int", ("int64", 0), None, "Range End", None, "net.maxon.ui.number"),
    ("loops", "int", ("int64", 1), None, "Loops", None, "net.maxon.ui.number"),
    ("sequence_start", "int", ("int64", 0), None, "Start Frame", None, "net.maxon.ui.number"),
    ("sequence_end", "int", ("int64", 0), None, "End Frame", None, "net.maxon.ui.number"),
    ("frame_rate", "float", ("float64", 30.0), None, "Frame Rate", None, "net.maxon.ui.number"),
    ("start_offset", "int", ("int64", 0), None, "Start Offset", None, "net.maxon.ui.number"),
]
IDS = {p[0] for p in PORTS} | {GROUP}


def identifier(item):
    fast = item.get("_impl", {}).get("_fastData", [])
    for i in range(0, len(fast) - 1, 2):
        if fast[i] == "net.maxon.description.base.identifier":
            return fast[i + 1]["content"]
    return None


def base_id(name):
    return name.split("#", 1)[0] if name else name


def data_entries():
    out = []
    for pid, dtype, default, choices, *_ in PORTS:
        fields = ident(pid) + [
            ("net.maxon.description.data.base.classification", {"dataType": "net.maxon.datatype.id", "content": "input"}),
            ("net.maxon.description.data.base.datatype", {"dataType": "net.maxon.datatype.id", "content": dtype}),
            ("net.maxon.description.data.base.defaultvalue", {"dataType": default[0], "content": default[1]})]
        if choices:
            fields.append(("net.maxon.description.data.base.enum", enum_value(choices)))
        fields += [("net.maxon.node.attribute.constantparameter", {"dataType": "bool", "content": True}),
                   ("net.maxon.node.attribute.hideportinnodegraph", {"dataType": "bool", "content": True})]
        out.append(entry(fields))
    return out


def ui_entries():
    out = [entry([("net.maxon.description.base.command", {"dataType": "net.maxon.datatype.id", "content": "group"}),
                  ("net.maxon.description.base.identifier", {"dataType": "net.maxon.datatype.internedid", "content": GROUP}),
                  ("net.maxon.description.ui.base.groupcolumns", {"dataType": "int64", "content": 1}),
                  ("net.maxon.description.ui.base.groupdefaultopen", {"dataType": "bool", "content": False}),
                  ("net.maxon.description.ui.base.showgroupinportlist", {"dataType": "bool", "content": True})])]
    for pid, *_rest in PORTS:
        gui = _rest[-1]
        out.append(entry(ident(pid) + [
            ("net.maxon.description.ui.base.groupid", {"dataType": "net.maxon.datatype.internedid", "content": GROUP}),
            ("net.maxon.description.ui.base.guitypeid", {"dataType": "net.maxon.datatype.id", "content": gui})]))
    return out


def string_entries():
    def text(name, label):
        return entry(ident(name) + [("net.maxon.description.string.base.translatedstring",
                                     {"dataType": "net.maxon.interface.string-C", "content": label})])
    group = entry([("net.maxon.description.base.command", {"dataType": "net.maxon.datatype.id", "content": "group"}),
                   ("net.maxon.description.base.identifier", {"dataType": "net.maxon.datatype.internedid", "content": GROUP}),
                   ("net.maxon.description.string.base.translatedstring",
                    {"dataType": "net.maxon.interface.string-C", "content": "Animation"})])
    out = [group]
    for pid, _d, _def, choices, label, labels, _g in PORTS:
        out.append(text(pid, label))
        for c, l in zip(choices or [], labels or []):
            out.append(text(pid + "#enum#" + c, l))
    return out


def blocks(text):
    """Yield (start, end) spans of every NODE value in the file."""
    key = '"%s",' % NODE
    pos = 0
    dec = json.JSONDecoder()
    while True:
        k = text.find(key, pos)
        if k < 0:
            return
        start = text.find("{", k)
        _, end = dec.raw_decode(text, start)
        yield start, end
        pos = end


def kind(desc):
    for item in desc:
        fast = item.get("_impl", {}).get("_fastData", [])
        keys = fast[0::2]
        if any(k.startswith("net.maxon.description.string.") for k in keys): return "string"
        if any(k.startswith("net.maxon.description.ui.base.group") for k in keys): return "ui"
        if any(k.startswith("net.maxon.description.data.base.datatype") for k in keys): return "data"
    return None


def process(path):
    raw = open(path, "rb").read()
    text = raw.decode("utf-8")
    nl = "\r\n" if "\r\n" in text else "\n"
    work = text.replace("\r\n", "\n")
    changed = 0
    for start, end in reversed(list(blocks(work))):
        original = work[start:end]
        value = json.loads(original)
        indent = 6
        dumped = json.dumps(value, indent=2, ensure_ascii=False).replace("\n", "\n" + " " * indent)
        if dumped != original:
            sys.exit("refusing %s: image block is not canonically formatted" % path)
        desc = value["_description"]
        k = kind(desc)
        desc[:] = [d for d in desc if base_id(identifier(d)) not in IDS]
        desc += {"data": data_entries, "ui": ui_entries, "string": string_entries}[k]()
        new = json.dumps(value, indent=2, ensure_ascii=False).replace("\n", "\n" + " " * indent)
        if new != original:
            work = work[:start] + new + work[end:]
            changed += 1
        print("%s: %s block %s" % (os.path.basename(path), k, "updated" if new != original else "unchanged"))
    if changed:
        open(path, "wb").write(work.replace("\n", nl).encode("utf-8"))


def main():
    for name in sorted(os.listdir(ROOT)):
        if name.endswith(".json"):
            process(os.path.join(ROOT, name))


if __name__ == "__main__":
    main()
