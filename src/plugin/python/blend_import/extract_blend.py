# SPDX-License-Identifier: GPL-3.0-or-later
# Import *.blend (early): runs inside the application that opens .blend files, in background mode:
#   <app> -b <file.blend> --factory-startup --python extract_blend.py -- <output folder>
# Writes <output>/scene.glb (render-visible geometry, modifiers applied, instances made real,
# one material slot per primitive) and <output>/scene.json (render settings, camera, world colour
# and the full node tree of every used material). Nothing is saved back to the .blend file.
import bpy, json, os, sys


def value(v):
    if isinstance(v, (bool, int, float, str)) or v is None:
        return v
    try:
        return [float(x) for x in v]
    except TypeError:
        return None


def attr(owner, name, default=None):
    return value(getattr(owner, name, default))


def render_settings(scene):
    c = scene.cycles
    keys = ("device", "samples", "use_adaptive_sampling", "adaptive_threshold", "adaptive_min_samples", "time_limit",
            "use_denoising", "seed", "use_animated_seed", "sampling_pattern", "scrambling_distance", "min_light_bounces",
            "min_transparent_bounces", "max_bounces", "diffuse_bounces", "glossy_bounces", "transmission_bounces",
            "transparent_max_bounces", "volume_bounces", "sample_clamp_direct", "sample_clamp_indirect", "blur_glossy",
            "caustics_reflective", "caustics_refractive", "use_light_tree", "light_sampling_threshold", "film_exposure",
            "pixel_filter_type", "filter_width", "use_auto_tile", "tile_size", "volume_step_rate", "volume_max_steps",
            "debug_use_spatial_splits", "debug_use_compact_bvh", "debug_use_hair_bvh", "dicing_rate",
            "offscreen_dicing_scale", "max_subdivisions", "preview_samples", "use_preview_adaptive_sampling",
            "preview_adaptive_threshold", "use_preview_denoising", "preview_dicing_rate", "use_fast_gi", "ao_bounces_render")
    out = {k: attr(c, k) for k in keys if hasattr(c, k)}
    r = scene.render
    out.update({"film_transparent": r.film_transparent, "use_motion_blur": r.use_motion_blur,
                "resolution": [r.resolution_x, r.resolution_y, r.resolution_percentage], "fps": r.fps / r.fps_base,
                "frame": scene.frame_current})
    v = scene.view_settings
    out["color"] = {"display": scene.display_settings.display_device, "view": v.view_transform, "look": v.look,
                    "exposure": v.exposure, "gamma": v.gamma}
    return out


def camera(scene):
    ob = scene.camera
    if not ob:
        return None
    d = ob.data
    dof = d.dof
    return {"object": ob.name, "data": d.name, "type": d.type, "lens": d.lens, "sensor_width": d.sensor_width,
            "sensor_height": d.sensor_height, "sensor_fit": d.sensor_fit, "shift": [d.shift_x, d.shift_y],
            "clip": [d.clip_start, d.clip_end], "location": list(ob.matrix_world.translation),
            "dof": {"use": dof.use_dof, "distance": dof.focus_distance, "fstop": dof.aperture_fstop,
                    "blades": dof.aperture_blades, "rotation": dof.aperture_rotation, "ratio": dof.aperture_ratio,
                    "focus_object": dof.focus_object.name if dof.focus_object else None}}


def world(scene):
    w = scene.world
    if not w:
        return None
    out = {"name": w.name, "color": None, "strength": 1.0, "notes": []}
    if not w.use_nodes:
        out["color"] = list(w.color)
        return out
    nodes = w.node_tree.nodes
    background = next((n for n in nodes if n.type == "BACKGROUND"), None)
    if not background:
        out["notes"].append("no Background node")
        return out
    color, strength = background.inputs["Color"], background.inputs["Strength"]
    out["strength"] = strength.default_value
    if color.is_linked:
        source = color.links[0].from_node
        if source.type == "RGB":
            out["color"] = list(source.outputs[0].default_value)[:3]
        else:
            out["notes"].append("world colour comes from " + source.type + " (not converted yet)")
    else:
        out["color"] = list(color.default_value)[:3]
    return out


def material(m):
    nodes = {}
    for n in m.node_tree.nodes:
        if n.type in ("FRAME", "REROUTE"):
            continue
        props = {}
        for k in ("distribution", "blend_type", "interpolation", "projection", "extension", "space", "noise_dimensions",
                  "noise_type", "falloff", "target", "normalize", "data_type", "clamp_factor", "uv_map"):
            if hasattr(n, k):
                props[k] = attr(n, k)
        if n.type == "TEX_IMAGE" and n.image:
            props["image"] = bpy.path.abspath(n.image.filepath, library=n.image.library)
            props["cs"] = n.image.colorspace_settings.name
            props["alpha_mode"] = n.image.alpha_mode
        inputs = {}
        for i in n.inputs:
            if i.enabled:
                inputs[i.identifier] = {"name": i.name, "v": value(getattr(i, "default_value", None)), "linked": i.is_linked}
        nodes[n.name] = {"type": n.type, "props": props, "in": inputs}
    links = [[l.from_node.name, l.from_socket.identifier, l.from_socket.name, l.to_node.name, l.to_socket.identifier,
              l.to_socket.name] for l in m.node_tree.links if l.is_valid and not l.is_muted]
    return {"disp": getattr(m, "displacement_method", "BUMP"), "nodes": nodes, "links": links}


def prepare_geometry(scene):
    # Background session only: realise instances so every copy becomes its own object.
    bpy.ops.object.select_all(action="DESELECT")
    for ob in scene.objects:
        if ob.instance_type == "COLLECTION" and ob.instance_collection:
            ob.select_set(True)
    if any(ob.select_get() for ob in scene.objects):
        bpy.context.view_layer.objects.active = next(ob for ob in scene.objects if ob.select_get())
        bpy.ops.object.duplicates_make_real(use_base_parent=True, use_hierarchy=True)


def main():
    out_dir = sys.argv[sys.argv.index("--") + 1]
    os.makedirs(out_dir, exist_ok=True)
    scene = bpy.context.scene
    used = {}
    for ob in scene.objects:
        if ob.type == "MESH" and not ob.hide_render:
            for slot in ob.material_slots:
                if slot.material and slot.material.node_tree:
                    used[slot.material.name] = slot.material
    data = {"version": 1, "source": bpy.data.filepath, "render": render_settings(scene), "camera": camera(scene),
            "world": world(scene), "materials": {name: material(m) for name, m in used.items()}}
    prepare_geometry(scene)
    glb = os.path.join(out_dir, "scene.glb")
    bpy.ops.export_scene.gltf(filepath=glb, export_format="GLB", use_renderable=True, export_apply=True,
                              export_cameras=True, export_lights=False, export_materials="EXPORT",
                              export_image_format="NONE", export_yup=True)
    data["geometry"] = "scene.glb"
    with open(os.path.join(out_dir, "scene.json"), "w", encoding="utf-8") as f:
        json.dump(data, f, indent=1)
    print("CYCLEX_BLEND_EXTRACT_OK", glb)


main()
