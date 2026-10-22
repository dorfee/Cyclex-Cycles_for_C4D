"""Native API smoke tests. Run with c4dpy; never substitute a mocked c4d module.

c4dpy initializes Cinema 4D and registers plugins BEFORE executing this file.
Changing module search paths here would be too late; the parent runner sets them.
No Script Manager globals (doc/op), GUI calls, or EventAdd event loop are needed.
"""
import argparse
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest

import c4d


STATUS_ID = 1987654321  # Temporary dev IDs; keep aligned with plugin_ids.h.
RENDERER_ID = 1987654322
CONFIG = None


def configure_renderer(doc, engine):
    data = doc.GetActiveRenderData()
    if data is None:
        raise RuntimeError("BaseDocument has no RenderData")
    data[c4d.RDATA_RENDERENGINE] = engine
    if engine == RENDERER_ID:
        post = c4d.documents.BaseVideoPost(RENDERER_ID)
        if post is None:
            raise RuntimeError("Cinecycles VideoPost allocation failed")
        data.InsertVideoPost(post)
    return data


def save_scene(doc, path):
    if not c4d.documents.SaveDocument(
        doc, str(path), c4d.SAVEDOCUMENTFLAGS_DONTADDTORECENTLIST,
        c4d.FORMAT_C4DEXPORT,
    ):
        raise RuntimeError("Could not save scene: " + str(path))


class C4DTestCase(unittest.TestCase):
    """A fresh detached document per test, owned only by the test process."""

    @classmethod
    def setUpClass(cls):
        if not c4d.GeGetCinemaInfo(c4d.CINEMAINFO_FORBID_GUI):
            raise RuntimeError("Expected a headless Cinema 4D runtime")
        if c4d.GetC4DVersion() < 2026300:
            raise RuntimeError("Requires Cinema 4D 2026.3 or later")

    def setUp(self):
        # No assumption that c4dpy has an active document. Do not insert this
        # document into the editor list or disturb an existing document.
        self.doc = c4d.documents.BaseDocument()
        self.assertIsNotNone(self.doc)
        self.temp = tempfile.TemporaryDirectory(prefix="cinecycles-test-")
        self.addCleanup(self.temp.cleanup)

    def tearDown(self):
        self.doc = None  # Release the detached Python-owned document.


class PluginTests(C4DTestCase):
    def test_native_runtime(self):
        self.assertEqual(c4d.GeGetVersionType(), c4d.VERSIONTYPE_CPYTHON)
        self.assertIsNotNone(self.doc.GetActiveRenderData())

    def test_plugin_registration_and_binary_origin(self):
        expected = Path(CONFIG.plugin_file).resolve(strict=True)
        for plugin_id, kind in (
            (STATUS_ID, c4d.PLUGINTYPE_COMMAND),
            (RENDERER_ID, c4d.PLUGINTYPE_VIDEOPOST),
        ):
            with self.subTest(plugin_id=plugin_id):
                plugin = c4d.plugins.FindPlugin(plugin_id, kind)
                self.assertIsNotNone(plugin, "Plugin ID was not registered")
                if plugin is None:
                    continue
                actual = Path(plugin.GetFilename()).resolve(strict=True)
                self.assertTrue(os.path.samefile(actual, expected),
                                "Another installation shadows the requested DLL: " + str(actual))
                if plugin_id == RENDERER_ID:
                    self.assertTrue(plugin.GetInfo() & c4d.PLUGINFLAG_VIDEOPOST_ISRENDERER)

    def test_videopost_scene_roundtrip(self):
        configure_renderer(self.doc, RENDERER_ID)
        path = Path(self.temp.name) / "roundtrip.c4d"
        save_scene(self.doc, path)
        loaded = c4d.documents.LoadDocument(
            str(path), c4d.SCENEFILTER_OBJECTS | c4d.SCENEFILTER_MATERIALS, None)
        self.assertIsNotNone(loaded)
        try:
            data = loaded.GetActiveRenderData()
            self.assertEqual(data[c4d.RDATA_RENDERENGINE], RENDERER_ID)
            self.assertEqual(data.GetFirstVideoPost().GetType(), RENDERER_ID)
        finally:
            loaded = None

        for scene in CONFIG.scene:
            with self.subTest(scene=scene):
                loaded = c4d.documents.LoadDocument(
                    str(scene), c4d.SCENEFILTER_OBJECTS | c4d.SCENEFILTER_MATERIALS, None)
                self.assertIsNotNone(loaded, "Unable to load input scene")
                loaded = None


def prepare_fixtures(directory):
    """Generated in the run directory; never overwrite caller-supplied scenes."""
    directory.mkdir(parents=True, exist_ok=True)
    fixtures = []
    for name, engine, refusal in (
        ("standard_smoke", c4d.RDATA_RENDERENGINE_STANDARD, False),
        ("cinecycles_refusal", RENDERER_ID, True),
    ):
        doc = c4d.documents.BaseDocument()
        try:
            doc.InsertObject(c4d.BaseObject(c4d.Ocube))
            data = configure_renderer(doc, engine)
            data[c4d.RDATA_XRES] = 32
            data[c4d.RDATA_YRES] = 32
            data[c4d.RDATA_FRAMESEQUENCE] = c4d.RDATA_FRAMESEQUENCE_CURRENTFRAME
            data[c4d.RDATA_SAVEIMAGE] = True
            data[c4d.RDATA_FORMAT] = c4d.FILTER_TIF
            data[c4d.RDATA_PATH] = str(directory / name)
            path = directory / (name + ".c4d")
            save_scene(doc, path)
            fixtures.append({"path": str(path), "expect_refusal": refusal})
        finally:
            doc = None
    return fixtures


def main():
    global CONFIG
    print("CINECYCLES_HEADLESS_TESTS_STARTED", flush=True)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--plugin-file", required=True)
    parser.add_argument("--result-json", type=Path, required=True)
    parser.add_argument("--fixture-dir", type=Path)
    parser.add_argument("--scene", action="append", default=[], type=Path)
    CONFIG = parser.parse_args()
    result = unittest.TextTestRunner(stream=sys.stdout, verbosity=2).run(
        unittest.defaultTestLoader.loadTestsFromTestCase(PluginTests))
    report = {"complete": True, "host_version": c4d.GetC4DVersion(),
              "tests_run": result.testsRun, "failures": len(result.failures),
              "errors": len(result.errors), "skipped": len(result.skipped),
              "successful": result.wasSuccessful() and result.testsRun > 0,
              "fixtures": []}
    if report["successful"] and CONFIG.fixture_dir:
        report["fixtures"] = prepare_fixtures(CONFIG.fixture_dir)
    CONFIG.result_json.write_text(json.dumps(report, indent=2), encoding="utf-8")
    return 0 if report["successful"] else 1


if __name__ == "__main__":
    sys.exit(main())
