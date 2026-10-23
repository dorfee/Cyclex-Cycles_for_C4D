"""Manual/host probe for the new DLL, NOT run by fast unit checks.

Use only in an explicitly authorized host session after loading the freshly
built DLL. Creates a detached test document; never replaces the editor document.
Set CINECYCLES_EXPECTED_PLUGIN_PATH and CINECYCLES_BRIDGE_REPORT_DIR before host
startup, alongside CINECYCLES_WORKER_DIR. No host process is started here.
"""
import hashlib
import json
import os
from pathlib import Path
import c4d


def main():
    expected = Path(os.environ['CINECYCLES_EXPECTED_PLUGIN_PATH']).resolve()
    output = Path(os.environ['CINECYCLES_BRIDGE_REPORT_DIR']).resolve()
    output.mkdir(parents=True, exist_ok=False)
    plugin = c4d.plugins.FindPlugin(1987654322, c4d.PLUGINTYPE_VIDEOPOST)
    assert plugin is not None, 'Renderer is not registered'
    loaded = Path(plugin.GetFilename()).resolve()
    assert loaded == expected, f'Wrong module: {loaded}'
    worker = Path(os.environ['CINECYCLES_WORKER_DIR'])/'cinecycles_worker.exe'
    assert worker.is_file(), 'Worker executable missing'
    active = c4d.documents.GetActiveDocument()
    report = {'status':'ERROR','scope':'c4d_worker_bridge','c4d_version':c4d.GetC4DVersion(),
              'plugin':str(loaded),'dll_sha256':hashlib.sha256(loaded.read_bytes()).hexdigest()}
    try:
        doc = c4d.documents.BaseDocument()
        doc[c4d.DOCUMENT_COLOR_MANAGEMENT] = c4d.DOCUMENT_COLOR_MANAGEMENT_BASIC
        rd = doc.GetActiveRenderData()
        rd[c4d.RDATA_RENDERENGINE] = 1987654322
        rd[c4d.RDATA_XRES] = 160
        rd[c4d.RDATA_YRES] = 100
        rd[c4d.RDATA_PIXELASPECT] = 1.0
        vp = c4d.BaseVideoPost(1987654322)
        rd.InsertVideoPost(vp)
        vp[1001] = 8
        vp[1006] = 0
        camera = c4d.BaseObject(c4d.Ocamera)
        camera.SetAbsPos(c4d.Vector(0,0,-400))
        doc.InsertObject(camera)
        stage = c4d.BaseObject(c4d.Ostage)
        stage[c4d.STAGEOBJECT_CLINK] = camera
        doc.InsertObject(stage)
        mesh = c4d.PolygonObject(4,1)
        mesh.SetAllPoints([c4d.Vector(-100,-100,0),c4d.Vector(-100,100,0),
                           c4d.Vector(100,100,0),c4d.Vector(100,-100,0)])
        mesh.SetPolygon(0,c4d.CPolygon(0,1,2,3))
        mesh.Message(c4d.MSG_UPDATE)
        doc.InsertObject(mesh)
        light = c4d.BaseObject(c4d.Olight)
        light[c4d.LIGHT_TYPE] = c4d.LIGHT_TYPE_OMNI
        light.SetAbsPos(c4d.Vector(-200,200,-300))
        doc.InsertObject(light)
        image = c4d.bitmaps.MultipassBitmap(160,100,c4d.COLORMODE_RGBf)
        result = c4d.documents.RenderDocument(doc,rd.GetData(),image,c4d.RENDERFLAGS_EXTERNAL)
        report['render_result'] = int(result)
        assert result == c4d.RENDERRESULT_OK, result
        values = [sum(image.GetPixel(x,y)) for y in range(0,100,5) for x in range(0,160,5)]
        assert max(values)>0 and max(values)>min(values), 'Black/constant host output'
        saved = image.Save(str(output/'host-frame.png'),c4d.FILTER_PNG)
        report['save_result'] = int(saved)
        assert saved == c4d.IMAGERESULT_OK, saved
        assert c4d.documents.GetActiveDocument() is active, 'Editor document changed'
        report['status'] = 'PASS'
    except BaseException as error:
        report['error'] = repr(error)
        raise
    finally:
        (output/'result.json').write_text(json.dumps(report,indent=2),encoding='utf-8')


if __name__ == '__main__':
    main()
