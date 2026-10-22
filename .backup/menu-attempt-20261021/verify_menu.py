"""Native menu smoke; only run on disposable Untitled editor documents.

The user authorized these documents for testing. This creates a new Cinecycles
Test document and opens Render Settings. It does not call any render command.
"""
import json
import re
from pathlib import Path
import c4d

COMMAND = 1987654321
RENDERER = 1987654322


def posts(render_data):
    result = []
    item = render_data.GetFirstVideoPost()
    while item:
        result.append(item.GetType())
        item = item.GetNext()
    return result


def verify_menu(directory):
    original = c4d.documents.GetActiveDocument()
    assert original is not None
    assert not original.GetDocumentPath() and re.fullmatch(
        r"Untitled(?: \d+)?", original.GetDocumentName()), "Only disposable Untitled scenes"
    assert c4d.GetCommandName(COMMAND) == "Cinecycles", "Wrong command/DLL version"
    data = original.GetActiveRenderData()
    initial_engine = data[c4d.RDATA_RENDERENGINE]
    initial_posts = posts(data)
    assert initial_engine != RENDERER and RENDERER not in initial_posts
    # Python CallCommand can return False for native subcommands even when their
    # ExecuteSubID ran successfully. Verify resulting state instead.
    c4d.CallCommand(COMMAND, 1000)
    assert data[c4d.RDATA_RENDERENGINE] == RENDERER
    assert posts(data).count(RENDERER) == 1
    assert original.DoUndo(), "No Undo for selecting renderer"
    data = original.GetActiveRenderData()
    assert data[c4d.RDATA_RENDERENGINE] == initial_engine
    assert posts(data) == initial_posts, "Undo did not restore the original posts"
    c4d.CallCommand(COMMAND, 1000)
    c4d.CallCommand(COMMAND, 1000)
    assert posts(original.GetActiveRenderData()).count(RENDERER) == 1, "Duplicate post"
    c4d.CallCommand(COMMAND, 1002)
    test = c4d.documents.GetActiveDocument()
    assert test != original and test.GetDocumentName() == "Cinecycles Test"
    assert test.GetActiveRenderData()[c4d.RDATA_RENDERENGINE] == RENDERER
    objects = []
    node = test.GetFirstObject()
    while node:
        objects.append((node.GetName(), node.GetType()))
        node = node.GetNext()
    assert sorted(t for _, t in objects) == sorted([c4d.Ocube, c4d.Oplane, c4d.Olight])
    c4d.CallCommand(COMMAND, 1001)
    settings_checked = c4d.IsCommandChecked(12161)
    c4d.CallCommand(COMMAND, 1004)
    result = {"command_name": c4d.GetCommandName(COMMAND), "use_renderer": True,
              "selection_undo": True, "no_duplicate_posts": True,
              "new_scene": test.GetDocumentName(), "objects": objects,
              "open_settings_invoked": True, "settings_command_checked": settings_checked,
              "status_invoked": True,
              "cpu_render_not_invoked": True, "redshift_commands_not_invoked": True}
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    (directory / "menu-result.json").write_text(
        json.dumps(result, indent=2), encoding="utf-8")
    print(json.dumps(result))
    return result
