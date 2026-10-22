"""Background GPU proof using the installed Blender's real Cycles engine.

This checks the GPU environment, not the standalone worker or C4D integration.
Run with --background --factory-startup --python-exit-code 7 --python this.py
followed by -- --output-dir DIRECTORY. Never run against an interactive document.
"""
import argparse
import json
import math
import sys
import time
from pathlib import Path

import bpy
from mathutils import Vector


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    out = args.output_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    started = time.monotonic()
    prefs = bpy.context.preferences.addons["cycles"].preferences
    prefs.compute_device_type = "OPTIX"
    prefs.refresh_devices()
    selected = []
    for device in prefs.devices:
        device.use = device.type == "OPTIX"
        if device.use:
            selected.append({"name": device.name, "id": device.id, "type": device.type})
    if not selected:
        raise RuntimeError("OptiX device unavailable; CPU fallback is forbidden in this test")
    print("CINECYCLES_SELECTED_DEVICES " + json.dumps(selected), flush=True)

    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "GPU"
    scene.cycles.samples = 64
    scene.cycles.seed = 23
    scene.cycles.use_denoising = False
    scene.render.resolution_x = 800
    scene.render.resolution_y = 500
    scene.render.resolution_percentage = 100
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.16, 0.2, 0.28, 1)
    scene.world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.25
    scene.view_settings.view_transform = "AgX"

    def material(name, color, metal=0.0, rough=0.3):
        mat = bpy.data.materials.new(name)
        mat.use_nodes = True
        shader = mat.node_tree.nodes.get("Principled BSDF")
        shader.inputs["Base Color"].default_value = (*color, 1)
        shader.inputs["Metallic"].default_value = metal
        shader.inputs["Roughness"].default_value = rough
        return mat

    floor = material("Slate", (0.045, 0.06, 0.085), rough=0.38)
    copper = material("Copper", (0.8, 0.29, 0.09), metal=0.92, rough=0.22)
    teal = material("Teal ceramic", (0.025, 0.37, 0.34), rough=0.22)
    ivory = material("Ivory", (0.7, 0.69, 0.60), rough=0.35)
    bpy.ops.mesh.primitive_plane_add(size=200)
    bpy.context.object.data.materials.append(floor)
    for name, position, radius, mat in [
        ("Copper sphere", (-1.65, 0.0, 1.0), 1.0, copper),
        ("Teal sphere", (0.6, 0.45, 1.15), 1.15, teal),
        ("Ivory sphere", (2.0, -0.65, 0.55), 0.55, ivory),
    ]:
        bpy.ops.mesh.primitive_uv_sphere_add(segments=64, ring_count=32, radius=radius, location=position)
        obj = bpy.context.object
        obj.name = name
        obj.data.materials.append(mat)
        for poly in obj.data.polygons:
            poly.use_smooth = True

    def aim(obj, target):
        obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()

    for name, location, power, size, color in [
        ("Key", (-3, -4, 7), 1700, 5, (1, 0.88, 0.72)),
        ("Rim", (3, 3, 5), 2200, 3, (0.6, 0.8, 1)),
    ]:
        data = bpy.data.lights.new(name, "AREA")
        data.energy, data.shape, data.size, data.color = power, "DISK", size, color
        obj = bpy.data.objects.new(name, data)
        scene.collection.objects.link(obj)
        obj.location = location
        aim(obj, (0, 0, 0.8))
    bpy.ops.object.camera_add(location=(6.5, -11.0, 6.2))
    scene.camera = bpy.context.object
    scene.camera.data.lens = 52
    aim(scene.camera, (0, 0, 0.9))
    bpy.ops.wm.save_as_mainfile(filepath=str(out / "gpu-proof.blend"))
    scene.render.image_settings.file_format = "OPEN_EXR"
    scene.render.image_settings.color_depth = "32"
    scene.render.filepath = str(out / "gpu-proof.exr")
    bpy.ops.render.render(write_still=True)
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_depth = "8"
    bpy.data.images["Render Result"].save_render(str(out / "gpu-proof.png"), scene=scene)
    saved = bpy.data.images.load(str(out / "gpu-proof.exr"), check_existing=False)
    values = list(saved.pixels)
    rgb = [v for index, v in enumerate(values) if index % 4 != 3]
    if saved.size[:] != (800, 500) or not rgb or not all(math.isfinite(v) for v in rgb):
        raise RuntimeError("Invalid rendered image dimensions or nonfinite pixels")
    if max(rgb) - min(rgb) < 0.01 or sum(rgb) / len(rgb) <= 0.001:
        raise RuntimeError("Empty or uniform output")
    report = {
        "status": "PASS", "scope": "installed_blender_cycles_optix_only",
        "standalone_worker_verified": False, "c4d_verified": False,
        "blender_version": bpy.app.version_string,
        "blender_build_hash": bpy.app.build_hash.decode(),
        "devices": selected, "cpu_enabled": any(d.use and d.type == "CPU" for d in prefs.devices),
        "width": saved.size[0], "height": saved.size[1], "samples": scene.cycles.samples,
        "denoising": False, "linear_rgb_min": min(rgb), "linear_rgb_max": max(rgb),
        "linear_rgb_mean": sum(rgb) / len(rgb), "elapsed_seconds": time.monotonic() - started,
    }
    (out / "gpu-proof.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print("CINECYCLES_GPU_PROOF " + json.dumps(report), flush=True)


if __name__ == "__main__":
    main()
