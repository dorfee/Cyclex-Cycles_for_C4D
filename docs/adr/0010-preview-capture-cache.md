# 0010 — Reuse evaluated host geometry for interactive controls

Status: source prepared for .09; not compiled or run. .08 remains installed.

The persistent worker alone did not eliminate the main-thread GetClone +
Hierarchy::Run cost. Introduce an owned PreviewSceneCache alongside the retained
clone. Initial/fallback capture uses the existing LuxC4D Hierarchy adapter. A
compatible update reads live controls on the main thread and reuses the captured
schema-6 geometry, assignment indices and Phong/NormalTag data. No live hierarchy
evaluation, SDK calls on worker threads, or mutation of the author's document.

Reuse the existing material evaluator, light Do branch, camera selector and wire
writers. Stable material slots are keyed by source identity in cached exports,
not equal values: two initially identical materials may later diverge. Shader
scope remains Cinecycles Principled uniform inputs/connected constants and native
uniform Color/Luminance. No texture or general procedural graph support added.

For supported object transforms, record ranges of evaluated vertices/triangles
and map cache owners back to source objects. Transform the original captured
world positions by current * inverse(captured); transform normals by inverse
transpose. Always start from the original capture to avoid cumulative drift.
Singular matrices or a determinant-sign change require full Phong/winding export.

Cache admission is deliberately narrow: polygon, null, camera, light, stage and
listed native primitives, with no expression tags. Unknown generators, deformers
and dependency-driven objects require full evaluation. Recheck document identity,
time, data, hierarchy/tags/render settings, object data/cache/selection/visibility,
layer render state and material-list identities before dereferencing saved
identities. Native displacement forces full export. Unmapped generated owners or
lights and hidden/excluded source lights disable reuse. Light-tag edits currently
invalidate through the conservative tag guard.

This is capture caching, not compact delta IPC: the plugin still copies/sends a
full snapshot, and the worker still decodes/compares its arrays. Large-scene copy
cost, per-object Cycles transforms, dependency-aware invalidation, and delivery
during C4D modal dragging remain open. Do not claim measured Blender-level speed.

Console `Cinecycles capture` reports cached/full, clone ms and export ms on each
submission. Existing first-frame backpressure and persistent Session are retained.
Source build ID .09 distinguishes the candidate; it does not mean installed.

## Required checks after user authorizes build/tests

- Compile plugin SDK 2026.3 and check project warnings; no worker source change
  in this slice. Keep the exact installed .08 worker identified in STATE.md.
- User-visible host comparison: original frame, camera move, Omni/Area move and
  brightness, Principled color/roughness/metallic and connected Color constant.
  Compare an updated frame against Stop + fresh Start, showing both images.
- Two initially equal materials: change only one; the other must stay unchanged.
- Move/rotate/nonuniformly scale a polygon and native sphere; verify Phong against
  fresh capture. Repeat under a transformed Null; mirror must fall back to full.
- Edit points, subdivisions, Phong, material assignment, light tag, layers, time,
  add/delete nodes, enable displacement: verify full capture or safe failure.
- Unknown generator/expression scene must report full, never silently stale data.
- Check Stop, resize, Clay toggle, scene close/switch and preview close.
- Record cached/full and clone/export timings on the same scene. No host timing
  or correctness result exists yet. The .08 standalone pixel mismatch remains
  unresolved; its harness now saves both frames/raw floats and x10 difference
  before asserting, without relaxing the .001 threshold.

Sources: pinned Blender intern/cycles/blender/sync.cpp (separate shading,
transform, geometry invalidation), existing LuxC4D traversal and SDK DIRTYFLAGS,
HDIRTYFLAGS, Matrix, tag info. The host cache/mapping is new C4D bridge code;
Blender's dependency graph itself is not ported or claimed equivalent.
