# SPDX-License-Identifier: GPL-3.0-or-later
# Cyclex > Import *.blend (early). Prototype, see docs/TODO.md (BI1).
# 1. Runs the application that opens .blend files in background mode with extract_blend.py:
#    render-visible geometry -> scene.glb, settings + material node trees -> scene.json.
# 2. Merges scene.glb into the active document (native glTF import: objects, UVs, one polygon
#    selection per material slot, materials named like the source).
# 3. Replaces every imported material by a Cyclex node graph rebuilt from the source node tree,
#    keeps per-selection assignments, and copies render settings, camera, depth of field, world
#    colour and view transform. Everything not converted is listed in the import report.
import c4d, maxon, json, os, subprocess, tempfile, time

PLUGIN_ID = 1987654436  # kCyclexImportBlendCommandId in plugin_ids.h
PREFS_ID = 1987654437   # world plugin container: path of the .blend application
VIDEOPOST = 1987654322
CAMERA_TAG = 1987654330
NEW_MATERIAL_COMMAND = 1987654350
SPACE = maxon.Id("org.cinecycles.nodespace")
HERE = os.path.dirname(__file__)

# Order of render::Field in src/shared/render_settings.h. Final id = 3100 + index, IPR = 3300 + index.
FIELDS = ("Samples Adaptive Noise MinSamples TimeLimit Seed AnimatedSeed Pattern Scrambling Subset SubsetOffset "
          "SubsetLength MinBounce TransparentMin MaxBounce DiffuseBounce GlossyBounce TransmissionBounce "
          "TransparentBounce ClampDirect ClampIndirect FilterGlossy ReflectCaustics RefractCaustics LightTree "
          "LightThreshold Direct Indirect Diffuse Glossy Transmission Emission AoBounces AoFactor AoDistance AoAdditive "
          "Denoise DenoiseStart DenoiseInputs Exposure Filter FilterWidth Transparent TransparentGlass "
          "TransparentRoughness Threads AutoTile TileSize TextureResolution TextureLimit TextureCache SpatialSplit "
          "CompactBvh UnalignedBvh CurveSubdivisions VolumeBounce VolumeStepRate VolumeMaxSteps VolumeBiased "
          "UseDefaultLight MotionBlur MotionPosition ShutterTime MotionSteps DeformationBlur CameraBlur RollingShutter "
          "RollingDuration DicingRate OffscreenDicing MaxSubdivisions").split()
F = {name: i for i, name in enumerate(FIELDS)}
FINAL_SAMPLES, PREVIEW_SAMPLES = 1001, 1002
# source render setting -> (field, converter)
SETTINGS = {
    "use_adaptive_sampling": ("Adaptive", int), "adaptive_threshold": ("Noise", float),
    "adaptive_min_samples": ("MinSamples", int), "time_limit": ("TimeLimit", float), "seed": ("Seed", int),
    "use_animated_seed": ("AnimatedSeed", int), "scrambling_distance": ("Scrambling", float),
    "min_light_bounces": ("MinBounce", int), "min_transparent_bounces": ("TransparentMin", int),
    "max_bounces": ("MaxBounce", int), "diffuse_bounces": ("DiffuseBounce", int), "glossy_bounces": ("GlossyBounce", int),
    "transmission_bounces": ("TransmissionBounce", int), "transparent_max_bounces": ("TransparentBounce", int),
    "volume_bounces": ("VolumeBounce", int), "sample_clamp_direct": ("ClampDirect", float),
    "sample_clamp_indirect": ("ClampIndirect", float), "blur_glossy": ("FilterGlossy", float),
    "caustics_reflective": ("ReflectCaustics", int), "caustics_refractive": ("RefractCaustics", int),
    "use_light_tree": ("LightTree", int), "light_sampling_threshold": ("LightThreshold", float),
    "use_denoising": ("Denoise", int), "film_exposure": ("Exposure", float), "filter_width": ("FilterWidth", float),
    "film_transparent": ("Transparent", int), "use_auto_tile": ("AutoTile", int), "tile_size": ("TileSize", int),
    "volume_step_rate": ("VolumeStepRate", float), "volume_max_steps": ("VolumeMaxSteps", int),
    "debug_use_spatial_splits": ("SpatialSplit", int), "debug_use_compact_bvh": ("CompactBvh", int),
    "debug_use_hair_bvh": ("UnalignedBvh", int), "use_motion_blur": ("MotionBlur", int),
    "dicing_rate": ("DicingRate", float), "offscreen_dicing_scale": ("OffscreenDicing", float),
    "max_subdivisions": ("MaxSubdivisions", int),
}
PATTERNS = {"AUTOMATIC": 0, "TABULATED_SOBOL": 1, "BLUE_NOISE": 2, "BLUE_NOISE_FIRST": 3, "BLUE_NOISE_ROUND": 4}
FILTERS = {"BOX": 0, "GAUSSIAN": 1, "BLACKMAN_HARRIS": 2}

# Linear Rec.709 -> ACEScg (node colour ports hold the document rendering space; ACEScg by default).
REC709_TO_ACESCG = ((0.613097, 0.339523, 0.047379), (0.070194, 0.916354, 0.013452), (0.020616, 0.109570, 0.869815))

# source node type -> (Cyclex node, {input socket: (port, kind)}, {output socket: port})
NODES = {
    "BSDF_GLOSSY": ("glossy_bsdf", {"Color": ("color", "c"), "Roughness": ("roughness", "f"), "Anisotropy": ("anisotropy", "f"), "Rotation": ("rotation", "f"), "Normal": ("normal", "v")}, {"BSDF": "shader"}),
    "BSDF_DIFFUSE": ("diffuse_bsdf", {"Color": ("color", "c"), "Roughness": ("roughness", "f"), "Normal": ("normal", "v")}, {"BSDF": "shader"}),
    "BSDF_GLASS": ("glass", {"Color": ("color", "c"), "Roughness": ("roughness", "f"), "IOR": ("ior", "f"), "Normal": ("normal", "v")}, {"BSDF": "shader"}),
    "BSDF_TRANSPARENT": ("transparent", {"Color": ("color", "c")}, {"BSDF": "shader"}),
    "BSDF_SHEEN": ("principled", {"Color": ("sheen_color", "c"), "Roughness": ("sheen_roughness", "f"), "Normal": ("normal", "v")}, {"BSDF": "shader"}),
    "EMISSION": ("emission", {"Color": ("color", "c"), "Strength": ("strength", "f")}, {"Emission": "shader"}),
    "MIX_SHADER": ("mix_shader", {"Fac": ("factor", "f"), "Shader": ("base", None), "Shader_001": ("layer", None)}, {"Shader": "shader"}),
    "ADD_SHADER": ("add_shader", {"Shader": ("shader1", None), "Shader_001": ("shader2", None)}, {"Shader": "shader"}),
    "LAYER_WEIGHT": ("layer_weight", {"Blend": ("blend", "f"), "Normal": ("normal", "v")}, {"Fresnel": "fresnel", "Facing": "facing"}),
    "TEX_NOISE": ("noise", {"Scale": ("scale", "f"), "Detail": ("detail", "f"), "Roughness": ("roughness", "f"), "Lacunarity": ("lacunarity", "f"), "Distortion": ("distortion", "f"), "W": ("w", "f"), "Vector": ("vector", "v")}, {"Color": "color", "Fac": "factor"}),
    "TEX_COORD": ("texture_coordinate", {}, {"UV": "uv", "Generated": "generated", "Object": "object", "Normal": "normal", "Camera": "camera", "Window": "window", "Reflection": "reflection"}),
    "TEX_IMAGE": ("image", {"Vector": (None, None)}, {"Color": "color", "Alpha": "alpha"}),
    "NORMAL_MAP": ("normal_map", {"Strength": ("strength", "f"), "Color": ("color", "c0")}, {"Normal": "normal"}),
    "HUE_SAT": ("hue_saturation", {"Hue": ("hue", "f"), "Saturation": ("saturation", "f"), "Value": ("value", "f"), "Fac": ("factor", "f"), "Color": ("color", "c")}, {"Color": "out_color"}),
    "DISPLACEMENT": ("displacement", {"Height": ("height", "f"), "Midlevel": ("midlevel", "f"), "Scale": ("scale", "cm"), "Normal": ("normal", "v")}, {"Displacement": "displacement"}),
    "OUTPUT_MATERIAL": ("material_output", {"Surface": ("surface", None), "Displacement": ("displacement", "v"), "Volume": ("volume", None)}, {}),
}


def acescg(c):
    return maxon.Color(*[sum(REC709_TO_ACESCG[i][j] * c[j] for j in range(3)) for i in range(3)])


def lower_id(s):
    return maxon.Id(str(s).lower())


def set_port(node, port, val):
    p = node.GetInputs().FindChild(port)
    if p is None or not p.IsValid():
        raise RuntimeError("Cyclex node " + str(node.GetId()) + " has no port " + port)
    p.SetPortValue(val)


def build_material(doc, name, source, notes):
    c4d.CallCommand(NEW_MATERIAL_COMMAND)
    mat = doc.GetFirstMaterial()
    mat.SetName(name)
    graph = mat.GetNodeMaterialReference().GetGraph(SPACE)
    with graph.BeginTransaction() as transaction:
        output = None
        for n in list(graph.GetViewRoot().GetInnerNodes(maxon.NODE_KIND.NODE, False)):
            if str(n.GetId()) == "material_output":
                output = n
            else:
                n.Remove()
        made = {}
        for key, nd in source["nodes"].items():
            typ, props = nd["type"], nd["props"]
            if typ not in NODES:
                notes.append("%s: node %s (%s) not converted" % (name, key, typ))
                continue
            cid, inputs, _ = NODES[typ]
            node = output if typ == "OUTPUT_MATERIAL" else graph.AddChild(maxon.Id(), maxon.Id("org.cinecycles.node." + cid))
            made[key] = node
            if typ == "BSDF_GLOSSY":
                set_port(node, "distribution", lower_id(props.get("distribution", "GGX")))
            if typ == "BSDF_GLASS" and props.get("distribution") not in ("GGX", "MULTI_GGX"):
                notes.append("%s: glass distribution %s uses the Cyclex glass default" % (name, props.get("distribution")))
            if typ == "BSDF_SHEEN":
                set_port(node, "base_color", maxon.Color(0, 0, 0)); set_port(node, "specular", 0.0); set_port(node, "sheen", 1.0)
                notes.append("%s: Sheen BSDF (%s) approximated by Principled sheen" % (name, props.get("distribution")))
            if typ == "TEX_NOISE":
                set_port(node, "dimensions", lower_id(props.get("noise_dimensions", "3D")))
                set_port(node, "noise_type", lower_id(props.get("noise_type", "FBM")))
                set_port(node, "normalize", bool(props.get("normalize", True)))
            if typ == "TEX_IMAGE":
                if not props.get("image"):
                    notes.append("%s: image node %s has no file" % (name, key))
                else:
                    set_port(node, "filename", maxon.Url("file:///" + props["image"].replace("\\", "/")))
                cs = {"sRGB": "srgb", "Non-Color": "non_color", "Linear Rec.709": "linear_srgb", "ACEScg": "acescg"}.get(props.get("cs"), "auto")
                set_port(node, "colorspace", maxon.Id(cs))
                set_port(node, "interpolation", lower_id(props.get("interpolation", "Linear")))
                set_port(node, "extension", lower_id(props.get("extension", "REPEAT")))
            if typ == "NORMAL_MAP":
                set_port(node, "space", lower_id(props.get("space", "TANGENT")))
            if typ == "DISPLACEMENT":
                set_port(node, "space", lower_id(props.get("space", "OBJECT")))
            if typ == "OUTPUT_MATERIAL":
                set_port(node, "displacement_method", maxon.Id({"BUMP": "bump", "DISPLACEMENT": "true", "BOTH": "both"}.get(source["disp"], "bump")))
            for socket, inp in nd["in"].items():
                if inp["linked"] or socket not in inputs:
                    continue
                port, kind = inputs[socket]
                v = inp["v"]
                if port is None or kind is None or v is None:
                    continue
                if kind == "f": set_port(node, port, float(v))
                elif kind == "cm": set_port(node, port, float(v) * 100.0)  # metres -> Cyclex cm port
                elif kind == "c": set_port(node, port, acescg(v))
                elif kind == "c0": set_port(node, port, maxon.Color(*v[:3]))
                elif kind == "v" and any(abs(x) > 1e-9 for x in v):
                    notes.append("%s: constant %s on %s not converted" % (name, socket, key))
        for fn, fs, _, tn, ts, _ in source["links"]:
            if fn not in made or tn not in made:
                continue
            ft, tt = source["nodes"][fn]["type"], source["nodes"][tn]["type"]
            if tt == "TEX_IMAGE" and ts == "Vector":
                if not (ft == "TEX_COORD" and fs == "UV"):
                    notes.append("%s: image coordinates from %s.%s not converted (uses UV)" % (name, ft, fs))
                continue
            out_port = NODES[ft][2].get(fs)
            in_port = NODES[tt][1].get(ts, (None, None))[0]
            if out_port is None or in_port is None:
                notes.append("%s: link %s.%s -> %s.%s not converted" % (name, fn, fs, tn, ts))
                continue
            made[fn].GetOutputs().FindChild(out_port).Connect(made[tn].GetInputs().FindChild(in_port))
        transaction.Commit()
    return mat


def objects(op):
    while op:
        yield op
        yield from objects(op.GetDown())
        op = op.GetNext()


def cyclex_videopost(doc):
    rd = doc.GetActiveRenderData()
    vp = rd.GetFirstVideoPost()
    while vp and vp.GetType() != VIDEOPOST:
        vp = vp.GetNext()
    if not vp:
        vp = c4d.documents.BaseVideoPost(VIDEOPOST)
        rd.InsertVideoPost(vp)
    rd[c4d.RDATA_RENDERENGINE] = VIDEOPOST
    return rd, vp


def apply_settings(doc, r, notes):
    rd, vp = cyclex_videopost(doc)
    doc.AddUndo(c4d.UNDOTYPE_CHANGE, vp)
    doc.AddUndo(c4d.UNDOTYPE_CHANGE, rd)
    for key, (field, conv) in SETTINGS.items():
        if key in r and r[key] is not None:
            vp[3100 + F[field]] = conv(r[key])
    vp[FINAL_SAMPLES] = int(r.get("samples", 4096))
    vp[3100 + F["Pattern"]] = PATTERNS.get(r.get("sampling_pattern"), 1)
    vp[3100 + F["Filter"]] = FILTERS.get(r.get("pixel_filter_type"), 2)
    if r.get("use_fast_gi"):
        vp[3100 + F["AoBounces"]] = int(r.get("ao_bounces_render", 1))
    # IPR = the source viewport settings.
    vp[PREVIEW_SAMPLES] = int(r.get("preview_samples", 1024))
    vp[3300 + F["Adaptive"]] = int(bool(r.get("use_preview_adaptive_sampling", True)))
    vp[3300 + F["Noise"]] = float(r.get("preview_adaptive_threshold", 0.1))
    vp[3300 + F["Denoise"]] = int(bool(r.get("use_preview_denoising", False)))
    vp[3300 + F["LightTree"]] = int(bool(r.get("use_light_tree", False)))
    if r.get("preview_dicing_rate"):
        vp[3300 + F["DicingRate"]] = float(r["preview_dicing_rate"])
    w, h, pct = r["resolution"]
    rd[c4d.RDATA_XRES], rd[c4d.RDATA_YRES] = float(w * pct / 100.0), float(h * pct / 100.0)
    color = r.get("color", {})
    if color.get("view") == "Standard" and doc[c4d.DOCUMENT_COLOR_MANAGEMENT] == c4d.DOCUMENT_COLOR_MANAGEMENT_OCIO:
        doc[c4d.DOCUMENT_OCIO_VIEW_TRANSFORM] = 3  # Un-tone-mapped
        doc[c4d.DOCUMENT_OCIO_VIEW_TRANSFORM_THUMBNAILS] = 3
    elif color.get("view"):
        notes.append("view transform %s kept as the document view (no equivalent chosen yet)" % color.get("view"))
    if color.get("look") not in (None, "None") or color.get("exposure") or color.get("gamma", 1.0) != 1.0:
        notes.append("display look/exposure/gamma not converted: %s" % color)


def apply_camera(doc, cam, metres, notes):
    if not cam:
        return
    target = next((o for o in objects(doc.GetFirstObject()) if o.GetType() == c4d.Ocamera and o.GetName() in (cam["object"], cam["data"])), None)
    if not target:
        target = next((o for o in objects(doc.GetFirstObject()) if o.GetType() == c4d.Ocamera), None)
    if not target:
        notes.append("camera %s not found after import" % cam["object"])
        return
    doc.AddUndo(c4d.UNDOTYPE_CHANGE, target)
    # Focal length and film gate in millimetres; Cinema stores them like scene lengths.
    target[c4d.CAMERA_FOCUS] = cam["lens"]
    target[c4d.CAMERAOBJECT_APERTURE] = cam["sensor_width"]
    bd = doc.GetActiveBaseDraw()
    if bd:
        bd.SetSceneCamera(target)
    dof = cam["dof"]
    tag = target.GetTag(CAMERA_TAG) or target.MakeTag(CAMERA_TAG)
    doc.AddUndo(c4d.UNDOTYPE_CHANGE, tag)
    tag[2201] = 1; tag[2210] = int(dof["use"]); tag[2211] = float(dof["fstop"]); tag[2212] = float(dof["distance"]) * metres
    tag[2301] = 1; tag[2310] = int(dof["blades"]); tag[2311] = float(dof["rotation"]); tag[2312] = float(dof["ratio"])
    if dof.get("focus_object"):
        notes.append("focus object %s not linked (distance used)" % dof["focus_object"])


def apply_world(doc, w, notes):
    if not w or w.get("color") is None:
        notes.extend((w or {}).get("notes", ["no world"]))
        return
    c4d.CallCommand(1987654416)  # Cyclex > Add > Cyclex Dome Light
    dome = doc.GetActiveObject()
    if not dome or dome.GetType() != 1036751:
        notes.append("world colour: Cyclex Dome Light needs a dome light with a colour (not converted)")
        return
    doc.AddUndo(c4d.UNDOTYPE_CHANGE, dome)
    dome[12003] = c4d.Vector(*[x * w.get("strength", 1.0) for x in acescg(w["color"])])


def import_blend(doc, blend, app):
    notes = []
    work = tempfile.mkdtemp(prefix="cyclex_blend_")
    script = os.path.join(HERE, "extract_blend.py")
    started = time.time()
    run = subprocess.run([app, "-b", blend, "--factory-startup", "--python", script, "--", work],
                         capture_output=True, text=True, timeout=1800, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if "CYCLEX_BLEND_EXTRACT_OK" not in run.stdout:
        raise RuntimeError("Extraction failed:\n" + (run.stdout[-2000:] + run.stderr[-2000:]))
    data = json.load(open(os.path.join(work, "scene.json"), encoding="utf-8"))
    doc.StartUndo()
    before = {m.GetName() for m in doc.GetMaterials()}
    if not c4d.documents.MergeDocument(doc, os.path.join(work, data["geometry"]), c4d.SCENEFILTER_OBJECTS | c4d.SCENEFILTER_MATERIALS):
        raise RuntimeError("Cannot import " + data["geometry"])
    imported = [m for m in doc.GetMaterials() if m.GetName() not in before]
    built = {}
    for name, source in data["materials"].items():
        built[name] = build_material(doc, name + " [Cyclex]" if name in before else name, source, notes)
    # Re-point texture tags from the imported glTF materials to the rebuilt Cyclex ones.
    by_name = {m.GetName(): m for m in imported}
    for op in objects(doc.GetFirstObject()):
        tags = [t for t in op.GetTags() if t.GetType() == c4d.Ttexture]
        for t in tags:
            m = t.GetMaterial()
            if m in imported and m.GetName() in built:
                doc.AddUndo(c4d.UNDOTYPE_CHANGE, t)
                t.SetMaterial(built[m.GetName()])
        # The tag that covers the whole object goes first, so selection tags stay visible.
        whole = [t for t in tags if not t[c4d.TEXTURETAG_RESTRICTION]]
        if whole and tags and tags[0] is not whole[0]:
            pred = tags[0].GetPred()
            whole[0].Remove()
            op.InsertTag(whole[0], pred)
    for m in imported:
        if m.GetName() in built:
            doc.AddUndo(c4d.UNDOTYPE_DELETEOBJ, m)
            m.Remove()
        else:
            notes.append("material %s kept from the glTF import (no node tree in the source)" % m.GetName())
    cam = data.get("camera")
    metres = 1.0
    camera_object = next((o for o in objects(doc.GetFirstObject()) if o.GetType() == c4d.Ocamera), None)
    if cam and camera_object:
        src = cam["location"]
        length = (src[0] ** 2 + src[1] ** 2 + src[2] ** 2) ** 0.5
        if length > 1e-6:
            metres = camera_object.GetMg().off.GetLength() / length
    apply_settings(doc, data["render"], notes)
    apply_camera(doc, cam, metres, notes)
    apply_world(doc, data.get("world"), notes)
    doc.EndUndo()
    c4d.EventAdd()
    return notes, time.time() - started, work


class ImportBlend(c4d.plugins.CommandData):
    def Execute(self, doc):
        prefs = c4d.plugins.GetWorldPluginData(PREFS_ID) or c4d.BaseContainer()
        app = prefs.GetString(1)
        if not app or not os.path.isfile(app):
            app = c4d.storage.LoadDialog(title="Select the application that opens .blend files (its executable)")
            if not app:
                return True
            prefs.SetString(1, app)
            c4d.plugins.SetWorldPluginData(PREFS_ID, prefs)
        blend = c4d.storage.LoadDialog(title="Import *.blend (early)", force_suffix="blend")
        if not blend:
            return True
        try:
            notes, seconds, work = import_blend(doc, blend, app)
        except Exception as e:
            c4d.gui.MessageDialog("Import *.blend (early) failed:\n" + str(e))
            return True
        print("[Cyclex] Import *.blend (early): %s in %.1f s, files in %s" % (os.path.basename(blend), seconds, work))
        for n in notes:
            print("[Cyclex]   not exact: " + n)
        c4d.gui.MessageDialog("Imported %s in %.1f s.\n%d item(s) not converted exactly (see the Console)." %
                              (os.path.basename(blend), seconds, len(notes)))
        return True


if __name__ == "__main__":
    c4d.plugins.RegisterCommandPlugin(PLUGIN_ID, "Import *.blend (early)...", c4d.PLUGINFLAG_HIDEPLUGINMENU, None,
                                      "Import a .blend scene: geometry, Cyclex materials, render settings, camera", ImportBlend())
