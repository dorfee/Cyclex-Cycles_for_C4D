"""Run inside the GUI host through MCP/Script Manager; uses only detached documents.

Call verify_settings(directory) with a writable disposable log directory.
Does not render, create Redshift objects, or change the active document.
"""
import json
from pathlib import Path
import c4d

RENDERER = 1987654322
DEFAULTS = {1001: 256, 1002: 64, 1003: 50, 1004: 12}


def verify_settings(directory):
    active = c4d.documents.GetActiveDocument()
    previous = (active.GetDocumentName(), active.GetDocumentPath(), active.GetChanged(),
                active.GetActiveRenderData()[c4d.RDATA_RENDERENGINE]) if active else None
    post = c4d.documents.BaseVideoPost(RENDERER)
    assert post is not None, "VideoPost allocation failed"
    assert {key: post[key] for key in DEFAULTS} == DEFAULTS, "Wrong fresh defaults"
    description = post.GetDescription(c4d.DESCFLAGS_DESC_0)
    described = {desc_id[0].id for _, desc_id, _ in description}
    assert set(DEFAULTS).issubset(described), "Missing native settings resources"
    assert 1005 in described, "Missing prototype status"
    changed = {1001: 513, 1002: 17, 1003: 33, 1004: 7}
    for key, value in changed.items():
        post[key] = value
    cloned = post.GetClone(c4d.COPYFLAGS_0)
    assert cloned is not None
    assert {key: cloned[key] for key in changed} == changed, "Clone overwrote settings"
    document = c4d.documents.BaseDocument()
    data = document.GetActiveRenderData()
    data[c4d.RDATA_RENDERENGINE] = RENDERER
    data.InsertVideoPost(post)
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    scene = directory / "settings-roundtrip.c4d"
    assert c4d.documents.SaveDocument(document, str(scene),
        c4d.SAVEDOCUMENTFLAGS_DONTADDTORECENTLIST, c4d.FORMAT_C4DEXPORT)
    loaded = c4d.documents.LoadDocument(str(scene),
        c4d.SCENEFILTER_OBJECTS | c4d.SCENEFILTER_MATERIALS, None)
    assert loaded is not None, "Load failed"
    loaded_data = loaded.GetActiveRenderData()
    assert loaded_data[c4d.RDATA_RENDERENGINE] == RENDERER
    loaded_post = loaded_data.GetFirstVideoPost()
    assert loaded_post is not None and loaded_post.GetType() == RENDERER
    assert {key: loaded_post[key] for key in changed} == changed, "Scene lost settings"
    current = c4d.documents.GetActiveDocument()
    now = (current.GetDocumentName(), current.GetDocumentPath(), current.GetChanged(),
           current.GetActiveRenderData()[c4d.RDATA_RENDERENGINE]) if current else None
    assert current == active and now == previous, "Active document unexpectedly changed"
    result = {"host_version": c4d.GetC4DVersion(), "defaults": DEFAULTS,
              "description_loaded": True, "clone_preserved": changed,
              "scene_roundtrip": True, "active_document_unchanged": True,
              "plugin_file": str(c4d.plugins.FindPlugin(RENDERER).GetFilename())}
    (directory / "settings-result.json").write_text(
        json.dumps(result, indent=2), encoding="utf-8")
    print(json.dumps(result))
    return result
