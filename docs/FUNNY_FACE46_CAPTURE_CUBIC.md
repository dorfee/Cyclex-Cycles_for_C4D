# Funny Face .46: Final capture and Cubic binding

Обновление выпуска: .46.1 **собрана и установлена** по отдельной команде пользователя.
[Отчёт/откат](BUILD_2026_10_31_46_1.md). Runtime/визуальная приёмка не выполнялась.
Ниже сохранён исходный checkpoint диагностики и подготовки.

2026-10-31. Installed plugin remains `2026.10.31.46-render-settings-net`.
Prepared source plugin: `2026.10.31.46.1-capture-cubic`. Worker source/build ID and
wire protocol are unchanged. No compilation, test, new render or install in this work.

## Read-only MCP evidence

Cinema 2027 session `16fc1daba943`, one document `Funny Face cy.c4d`, Cinecycles
renderer, 150 objects and 10 channel materials. Typed MCP status reported no native
render, preview job or queue render. No `exec_python` was used: that adapter calls
StopAllThreads before user Python. Only typed listing/parameter tools were used.

`AnimatedObjects ---- +/Right/Flipper ---- +/RotateAnim_GRP/Arm1` is a Cube.
Its actual TextureTag material link resolves to **Wood**, GUID
`fcaa149f974013013410a7049c1c9000`. Projection is **Cubic=3**, Both sides,
Tile=true, Seamless=false, Mix=false, zero offsets, unit tiles. This agrees with
the reported worker object231/binding232/material160, tag/effective flags=2.
[Compact MCP evidence](diagnostics/FUNNY_FACE46_MCP.json).

## Established cause of magenta

`BindingFields` marks every non-UVW projection ProjectionPending=2. Worker
`BindingShader` has only a Flat=2 adapter that can clear that bit. Cubic=3 keeps
effective flags=2, causing the final shader to become the explicit magenta fallback.
The material link is intact. The light.translation Info messages do not report
failure and are not the cause of this binding fallback.

## Final capture: established defect and limit of evidence

`CaptureFinalScene` in .46 retries pending images but fails immediately on
pendingGeometry/deferredMaterials. `CheckRoot` can mark a generator without a cache
as pending even for consumed control inputs, spline profiles and disabled/hidden
generator roots in the render copy. The old error reports neither counters nor
entity names. **The exact root responsible for the user's earlier render-copy
failure is not established by this inspection.** No new render was run to recreate it.

## Prepared .46.1 source

- Final classifies cache-free spline/control/inactive roots separately and retries
  unresolved render-copy roots/materials in bounded main-thread slices. Each slice
  retains the public draw barrier. It does not evaluate the editor document.
- Pending Info and timeout Error include counts, entity IDs and object paths/material
  names. The worker is still started only after complete capture; cancel/120s bound
  remain in place. Permanently missing required geometry still fails explicitly.
- Cubic uses public SDK **GenerateUVW** on an uninserted TextureTag clone. Original
  UV tags, material links, polygon numbering and document data are not changed.
  A private unnamed UV map is appended after native ordinals; only the worker-side
  binding is normalized to UVW. Explicit named UV maps retain their native indices.
- SDK conversion uses the published opmg/texture-owner-mg contract in the equivalent
  mesh-local frame. Clone offset/length/tiles are neutralized so the existing worker
  transform applies them exactly once. UV corner export uses existing TriangleSource
  indices and native UV orientation, without a new V flip.
- The separate native `Use UVW for Bump` channel routing is not implemented by
  this adapter. An addressed Warning explicitly marks Bump/Normal UV approximation
  when that tag option is on; color/roughness/opacity keep the generated mapping.
- Projection maps are cached by geometry, tag state, relative axis and map ordinal;
  unchanged UV bytes are not republished. Draw does not call GenerateUVW or inspect
  graph/tag buffers; inherited projection motion refreshes on a safe data poll.
- Fixed the explicit Float32 assignment underlying the .46 C4244 sample warning.

## Acceptance still required

Source reading/diff only. SDK generation, axis/offset/tiling, normal/bump and Cubic
seams need compilation plus user-authorized host acceptance. Check Arm1 with original
rotation/scale, a moved inherited tag and changed geometry; repeated unchanged data
poll/Draw should create no UV revision. Final should name any residual blocking root.
No claim that all procedural projections or all generator states are supported.

## Reuse / source

- SDK 2026.3 `c4d_baseobject.h:3046-3054`, GenerateUVW, and `c4d_basetag.h`,
  UVWTag ownership/read API. [Maxon UVWTag manual](https://developers.maxon.net/docs/cpp/2026_2_0/page_manual_uvwtag.html).
- SDK CheckCache is restricted to generator GetVirtualObjects, so it is deliberately
  not called by capture. No invented cache validation or forced ExecutePasses.
- Existing Cinecycles/LuxC4D evaluated geometry and TriangleSource exporter,
  UV bundle/worker binding, async material reader and Maxon main queue are reused.
