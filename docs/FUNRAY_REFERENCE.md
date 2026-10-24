# FunRay reference review — 2026-10-23

Requested repository: https://github.com/leo-hayesvdme3811/funray-cinema4d-renders
Its current recursive tree contains .github/update-log, LICENSE, README.md and
index.html, no renderer source. Its description of a 2026 plugin is not evidence
of an SDK2026 port. No download page scripts or plugin binaries were executed.

Original author/source located through https://www.plugins4d.com/Product/FunRay/:
https://github.com/kentbarber/rtow4d
Reviewed commit: 722c7f15107524383ff5cb9fd53cba0d6d1044a2.
Author describes an unoptimized experiment for R25/S26, with shutdown issues.
Reviewed integration files carry MIT permission notices, copyright 2022
GameLogicDesign Limited. Preserve notices if adapting; bundled RTOW has its own
notices. No code imported in this review.

## What the implementation actually does

- rtow/raytracer.h: DirtyObject stores BaseLink for source, generated original
  and material, separate dirty counters, and references to render objects.
- rtow/raytracer.cpp::UpdateObjects checks MATRIX/DATA and original CACHE.
  Spheres update center/radius directly. Cubes, planes, cylinders and changed
  generated originals request SetupScene. Material DATA changes also rebuild
  the scene; the code explicitly leaves direct material updates as a TODO.
- ProgressiveJob creates tile jobs for each sample, waits for that group,
  checks camera dirty state, and sleeps 60 ms. RaytraceProgressiveTile checks
  camera/time/cancellation during pixel work and exits obsolete work early.
  Restart resets the sample counter and accumulation, optionally rebuilds scene.
- source/tiledimage.cpp and raytracerarea.cpp: tiles have dirty counters;
  DrawMsg updates the bitmap only from dirty tiles. Current implementation calls
  SetPixelCnt per pixel; not a template for our bulk OCIO row conversion.
- source/raytracerdialog.cpp: asynchronous GeDialog, native job cancellation,
  ObservableFinished dispatches UI state via ExecuteOnMainThread(DONT_WAIT).
- source/funraymaterial.cpp: classic MaterialData, not a modern node space.
  MATPREVIEW_* hooks, updatecount and RegisterMaterialPlugin integrate previews
  and creation. Preview uses RenderDocument and a separate simple surface model;
  it is not proof of matching custom-renderer shading in the material swatch.
- AddMaterial translates a small set of types and image filenames to RTOW
  materials. No general Cinema node-graph translator or Cycles shader compiler.

## Adaptation priorities for Cinecycles

1. Durable source-object/material bindings with independent dirty counters;
   combine with Blender/Cycles sync rather than merging all change categories.
2. Compact updates for camera/material/light/object transforms across IPC,
   retaining the worker scene; .09 still sends full serialized snapshots.
3. Dirty image regions if profiling shows transfer/display dominates. Make
   publication immutable/versioned and keep bulk color conversion on main thread.
   Benefit may be limited when each progressive sample changes the entire image.
4. Reuse material-preview integration patterns when implementing Cycles swatches;
   adapt to our node space and render the preview through Cycles, not the fallback
   Cinema surface shader. This source does not solve arbitrary shader nodes.

Do not transplant its scheduler or direct SDK reads in render jobs. Cinecycles
keeps all document access in an allowed main-thread context and passes only bytes
to its external Cycles worker. Existing Cycles scheduling, shading, BVH and
threading are more capable. Retain revision checks and first-frame backpressure:
FunRay's quick cancellation alone does not prevent sample starvation.

No build, host test, dependency checkout, plugin replacement or source adaptation
was performed. .09 remains a prepared, unbuilt candidate.
