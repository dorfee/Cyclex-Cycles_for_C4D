# Cyclex roadmap

Future scope and stage order. Actions, priorities and acceptance criteria are in [TODO](TODO.md),
known defects in [KNOWN_ISSUES](KNOWN_ISSUES.md). A description of intent does not imply
support, a build, or permission to test.

## Principles

- Robustness and output correctness matter more than cosmetics and FPS.
- Reuse existing work: pinned Cycles (`a456b761…`), Blender as reference, Maxon SDK
  2026.3, existing project code. Do not fork the Cycles core/SVM.
- Plugin → own worker → IPC/shared memory. No pointers or SDK objects across the boundary.
- Diagnose unsupported features specifically; do not present a stub as support.
- Standard Cinema scenes, materials and assignments stay standard and convertible.

## 0. New repository and license

1. Clean build from this repository (`BUILD_ALL_RTX40.bat` or `BUILD_ALL_RTX30.bat`), unit tests, installation and smoke check.
2. Switch new versions to Cyclex License 1.0 (drafts in `licenses/cyclex/`): rewrite the
   LuxC4D adaptations, replace Blender icons/graphics, legal review.
   Released versions remain GPL-3.0-or-later.

## 1. RenderView, Look and saving

| Stage | Result | Task |
|---|---|---|
| 1 | RGBA and transparency from worker to RenderView / Picture Viewer / file | I2 |
| 2 | Render Settings: native tabs, only connected controls | I3 |
| 3 | Shared Look for RenderView and final output | I4 |
| 3b | RenderView v2 and Post-FX with "to file" pins | I7, I9 |
| 3c | One Render Settings profile + "IPR only" group | I8 |
| 4 | Cyclex Save Here for Beauty and sequences | R5 |
| 5 | AOV after the basic Saver | R6 |

- **Look**: one set of document settings and one shared handler; Linear/sRGB, tone mapping,
  exposure/gamma/saturation, OCIO from the real config. Display transform applied exactly once.
  Alpha is data, not a colour-correction object.
- **Post-FX**: chain White balance → Exposure & tone → Color wheels → View transform →
  Curves → LUT → Vignette, stored in Render Settings. A "to file" pin on each stage; if a
  display-referred stage is pinned, the view transform is baked into the file and Cinema
  gets the display profile. The whole chain is collapsed into one 3D LUT. Inspector is native.
- **Save Here**: a separate VideoPost with the familiar Cinema Save interface, using the
  SDK's ready-made encoders. Explicit toggles for Color Corrections / Tone Mapping /
  Output Transform / Post Effects; a text chain of the actual operations. Checker/HUD/zoom
  are not baked in.
- **AOV**: catalog of the pinned Cycles (light, technical, ID/masks, Cryptomatte, Light Groups),
  multilayer or separate EXR. Technical AOVs without tonemapping. An unavailable pass is
  diagnosed before rendering; everything is off by default.
- Pause/Resume — I5.

## 2. Materials and authoring

One Cyclex / Cycles backend (Blender names), shared reader for IPR and the converter.

1. Finish native/RS/Classic, C4D Layers, normal/UV/projected bindings, image chains.
2. M6 — Ramp and shared utilities; M7 — Principled extension (SSS, anisotropy, thin film);
   M8 — separate closures as needed (Translucent, Glass, Metallic, Toon …).
3. M13 — Glossy/Refraction/Sheen/Holdout/Ray Portal; M10 — Light Path/Geometry/Object Info
   and other control nodes; M11 — OSL as a separate Cycles build (CPU).
4. Triplanar (M12) — macro node after an unchanged Image Texture.
5. Authoring without extra steps: Add buttons (material/camera/light with a tag), tag tabs,
   precise port sliders. Material updates in IPR do not occupy the main thread (D1).

## 3. Geometry: Hair, Curves, instances, volumes

Order: **G1 → P3/G2** (instances, Custom Objects, scatter), **H1 → H2** (splines → hair),
**V1 → V2** (volume in mesh → VDB/grids), then G3 (true displacement/subdivision) and R8 (motion blur).

- Hair and splines are one native Cycles curve geometry; evaluated render strands are
  needed, not just guides.
- Scatter — instancing from Cinema's Cloner/Matrix/Multi-Instance/Custom Objects, without
  porting Geometry Nodes or a custom simulation. Mesh is loaded once per prototype.
- Volumes — a separate output/domain; density/temperature/flame grids via the existing
  loaders; do not write our own fluid/smoke simulation.
- New descriptors — via a coordinated schema/capabilities extension; retired bits are not
  reused; an unknown worker is not silently enabled.

## 4. Lights, cameras, Final and network

Align native/RS mapping, units and tags; accept Point/Spot/Area/Sun/IES/World (L1, L2), then
L5 (Light Linking, Dome Tex1/Back Plate, etc.). RS Perspective/DOF — separate acceptance.
Then: Picture Viewer / Region / alpha / Save → Team Render (animation and a frame on ≥2
machines) → shared time budget (R3) → Stereo/Multi-Pass and scripts/CLI/Queue (R4).

## 5. Particles

PointCloud → explicit Particle Material (Color → Base Color, Alpha → Principled Alpha) →
typed User Data Color/Scalar/Vector (P2) → Custom Objects via the shared instance registry (P3).
A missing or stale cache on a frame must be diagnosed; there is no silent replacement with spheres.

## 6. IPR performance

Heavy scenes and interactivity (D2): per-frame polling budget, Live Update policies,
Multi-Instance and shared clones. Hypothesis **parsertest** (branch in the source repository):
an SDK-independent scene description (Mesh/Instance/Material/Light/Camera with content hash),
delta = diff of descriptions. Stages SP0–SP4 with go/no-go on D2 metrics; IPC/epoch/ACK do not change.

## 7. Delivery and platforms

- Windows: reproducible build from a clean checkout (based on `scripts/build.ps1`),
  CMakePresets, a package with manifest/build IDs/hashes, an installer with a check that
  Cinema is closed, and rollback.
- Before public release: licenses of the SDK/dependencies, Maxon IDs issued with migration
  of the temporary ones, signing (B3).
- Process: one main branch, short PRs, issue/PR templates, bug form (C4D/OS/GPU/log/scene).
  CI is manual-only at first; an untrusted PR does not run on a runner with SDK/keys.
- **B2 — Apple Silicon / Cinema 4D 2027**: arm64 plugin/worker, CPU → Metal → OIDN →
  package with dylibs/rpath, signing/notarization. Build only on macOS/Xcode.
  The OS layer is already partly split out into `src/core/platform`. The Mac build is on
  branch `macos`, in `scripts/macos/` and `BUILD_ALL_macOS.command` (RP3).

## Out of scope

- Hydra migration, Cycles as a DLL inside the Cinema process, a custom ObjectData "Cycles Light".
- RS-only viewport bridge while Cyclex is selected (the black viewport is accepted by the user).
- Outdated OpenCL/branched-path defaults of old integrations.
- Static GLB/PBR import — a future product goal; scope not defined.
