# Work queue

Single queue of IDs, priorities and acceptance criteria. Scope and order — [ROADMAP](ROADMAP.md), known defects — [KNOWN_ISSUES](KNOWN_ISSUES.md).
Priority in the tables of a section is given in the ID; if not given, the section priority applies.
Each build, install and any specific automatic, host or render run requires a separate explicit user command; the tables and scenarios do not authorize them by themselves.

## State

- Source moved from the Cyclex repository, commit `ca96e6b`. The statuses "source / not built / installed / observed by user" below refer to the original repository.
- Windows builds are universal only (`BUILD_ALL_RTX.bat`, every NVIDIA GPU); single-GPU scripts and packages were removed 2026-12-16.
- Build with `BUILD_ALL_RTX.bat` on a separate user command.

## P0 — new repository

| ID | Action | Criterion |
|---|---|---|
| RP0 P0 | First full build via `BUILD_ALL_RTX.bat` (calls `scripts/build.ps1`; universal only since 2026-12-16) | Package `dist\Cyclex-<date>-win-rtx`: `Cyclex.xdl64`, `res`, worker with `cyclex_worker.exe`, DLLs and kernels. Built 2026-12-03 (agent run, exit 0): `Cyclex-2026.12.03-1509-win-rtx40-sm_89`, 101 MB, `kernel_sm_89.cubin.zst` + OptiX PTX. Not installed, not tested. RTX 30: built 2026-12-03 (agent run, exit 0): `Cyclex-2026.12.03-1558-win-rtx30-sm_86`, 101 MB, `kernel_sm_86.cubin.zst` only; first run of the new `-CudaArch` packaging. Not installed, not tested. RTX 50: built 2026-12-03 via `BUILD_ALL_RTX50.bat` arguments (agent run, exit 0): `Cyclex-2026.12.03-1643-win-rtx50-sm_120`, 102 MB, `kernel_sm_120.cubin.zst` + OptiX PTX. Not installed, not tested |
| RP1 P0 | Run unit tests from `tests/` | ctest green. Not run. |
| RP2 P0 | Install package in Cinema 2026.3 and 2027; smoke check IPR and Final on a simple test scene | Plugin and worker install as a pair; IPR updates the frame, Final writes the result, no errors in Feedback. Not done. |
| B4 P0 (was P3) | Move new versions to Cyclex License 1.0 (draft in `licenses/`) | Rewrite adaptations from LuxC4D (GPL-3.0) and replace Blender icons (GPL-2.0) per `licenses/PROVENANCE.md`; lawyer reviewed the text; LICENSE replaced. Released versions remain GPL |
| RP3 P1 | First mac build (branch `macos`): `scripts/macos/preflight.sh` → `BUILD_ALL_macOS.command` → `scripts/macos/install.sh` | Package `dist/Cyclex-macos-<date>/Cyclex` (`Cyclex.xlib`, `res`, `worker` with `cyclex_worker` + `lib` + `source`) + `Install.command` + `.zip`; plugin deployment target macOS 14.0; worker found only beside the plugin (no fixed paths, as on Windows); installs on another Apple Silicon Mac after removing the quarantine; Cinema 2026/2027 on Apple Silicon loads the plugin, IPR on CPU and Metal. Scripts ported from original `tools/*_macos.sh` to the new layout. 2026-12-03: built on the Mac (clang fixes), package installed and checked by the user in Cinema 4D 2026 (user observation) |
| RP4 P1 | Bring to the Mac everything implemented on the main line after the last macOS work (2026-11-10) | See "macOS: lag behind the main line". Each group compiles with clang on a Mac and is checked in Cinema 4D on CPU and Metal. Merge new `main` commits regularly: `git merge main` into `macos` |

## macOS: lag behind the main line

Last macOS work: 2026-11-10 (Ramp, Metal shader balls). Last known Mac build: 2026-11-06/07; the 2026-11-09/10 changes were never built on a Mac.
Since then the main line got about 60 commits, built and checked by the agent in Cinema 4D on Windows only. Their code is already in this branch, but **it was never compiled with clang or run in Cinema 4D on a Mac**. Expect build errors and Windows-only code outside `src/core/platform`.

| Group (dates on the main line) | What was done | What the Mac needs |
|---|---|---|
| Material nodes (11-10…11-28) | Displacement method; Math/Vector Math; Fresnel/Layer Weight/Light Path/Geometry/Object Info; procedural Checker/Wave/Magic/Brick/White Noise/Gabor, full Noise/Voronoi; Wireframe; Triplanar; per-BSDF shader balls; Vertex Color; face winding fix | Build, shader balls and IPR on Metal |
| Volumes V1/V2 (11-10…11-13) | Principled Volume / Scatter / Absorption, Volume Builder/Fog → NanoVDB → Cycles VDB, Pyro Output, Volume Attribute, tag Volume group | The Mac worker is built **without OpenVDB/NanoVDB**: enable them in `scripts/macos/build.sh` (if present in `lib/macos_arm64`) or verify the explicit "Worker lacks VolumeDesc=1" refusal |
| Hair / Fur / Curves (11-12, 12-02) | Hair Material, Principled Hair, Cloner splines, Fur, Hair and Fur with Cinema styling | Build, IPR and Final on Metal |
| Subdivision / displacement (G3) | Catmull-Clark via OpenSubdiv, true displacement | The Mac worker is built **without OpenSubdiv**: enable it or verify the refusal |
| Motion blur (11-17) | Shutter sampling, camera/object/deformation motion, Motion Vector AOV | Build, Final on Metal |
| AOV, Light Groups, Puzzle Matte (11-10…11-17) | Z-Depth in Save Here, AOVs in IPR, Light Groups (+Remainder), Puzzle Matte | Build, IPR/Final |
| Cameras and instances (11-17, 12-01) | Camera projections/clipping, G1 shared-geometry instances, Multi-Instance, shared clones, parallel mesh export | Build; memory and speed on unified memory |
| Final render (11-16…11-17) | Main-thread wait, staged transport >1 GiB, skipping invisible meshes, releasing blobs | Check on Darwin shm/IPC (`src/core/platform/darwin`) |
| Cyclex IPR / RenderView (11-11…12-01) | Inspector, IPR Test with all tabs, Final frame, Copy with alpha, Region, low-latency navigation, load progress with Esc | Build, DPI/Retina, clipboard copy on macOS |
| VP1 viewport IPR (12-01) | IPR directly in the Cinema 4D viewport | Registration enabled on macOS 2026-12-15 (source, not built); check on the Mac: view panel menu, image placement on Retina, navigation |
| SP1 scene events (11-12) | Event-driven updates, idle audit | Build |
| Save Here (11-19) | Relative folders, EXR chromaticities | POSIX paths, saving on the Mac |
| Render Settings (11-17) | Use Default Light | Build |

Order: first a clean worker + plugin build (RP3), then one group at a time; record Mac results in this section and in KNOWN_ISSUES.

## P1 — fix and accept current implementation

| ID | Action | Criterion |
|---|---|---|
| M12 | Accept standalone Triplanar (source) | Image Texture → Triplanar.Image → material; XYZ/Same Image, Scale/Offset/Rotation, World/Object/Reference, missing/singular errors. Reference Object is an object link with picker (port `reference_link`, see CX8) |
| I2 | Accept RGBA/alpha, stage 1 | Eight scenarios below; Save > Alpha Channel gives transparent background in IPR/PV/file/Team; Float32 before encoding; no checker and no association errors. Not passed |
| I1 | Accept two IPR and PV profiles | Five scenarios below; lifecycle/CM/Undo without stale frame and second worker |
| M9 | Accept black Base Color fix when disconnecting Gradient Texture (source) | In live IPR, disconnecting the last texture returns the set color without Reload; Undo/Redo; shared material between two objects. Not built. Cause — KNOWN_ISSUES |
| M14 P1 | Accept classic Texture Mixing Add/Subtract (source 2026-12-04, not built) | Color channel and Reflectance Layer Mask with a bitmap, Mix Strength 0.5: Add = color + texture·strength, Subtract = color − texture·strength (native MULTIPLY_ADD, no Normal fallback, no Feedback warning); IPR and converter give the same result. Check that Subtract below zero matches C4D (the field is not clamped); record the result |
| M15 P1 | Material Tag layering: Tile off (decal), Side Front/Back, Seamless (mirrored tiles) | A tag with Tile off covers only its projected 0..1 square and the tag below shows elsewhere; Side Front/Back shows the tag below on the other side; Seamless mirrors every other tile. Downtown Office (Picture, Control Panel, Mini PC Button, Magazine - Thin, Office Desk 03 doors) renders without magenta and matches the source render. Prepared in source (binding wire v4, not built): a slot is a tag stack (top tag + slot beneath, at most 8); the worker mixes layers with Mix Shader by coverage (Tile off: tag coordinates inside 0..1; Side: Geometry Backfacing) and sets image extension Mirror for Seamless. Mix Textures stays a magenta placeholder. Scene Converter keeps Material Tags as authored and reports Tile off / Side / Seamless / Mix counts and RS portals (emulated by default; Standard Render target: portal approximation noted). |
| M1 | Accept source fix for early final; localize initial texture load | Empty provider poll is not final; textures without foreign object and Reload; correct invalidation and release |
| M2 | Accept source-space handling; explain IPR brightening | sRGB/Raw/Linear Rec.709 preserved; unsupported profile reported specifically. Cause found (source): repeated sRGB encoding; acceptance not performed |
| M3 | Accept UV provenance; fix Corn Plant MissingUv | Path source → Cloner/cache → binding/UV proven; no magenta and no loss of assignments |
| A0 | Accept fix for empty tag descriptions | Three layouts/choices/bounds and Undo; numeric IDs preserved |
| A1 | Accept native drop/category/names | Authoring scenarios below; EN/RU; compatibility with older scenes |
| A2 | Accept Scene Converter: native layout + Source/Auto (source) | Tabs and audit; Source sRGB/Linear/Raw, Auto, Non-Color; Analyze makes no changes; Convert with Undo. Known: Convert attaches Cyclex Object (Volume) to each untagged Pyro Output |
| T1 | Accept Camera/Light/Object Override and icons | Source/OFF → seed/ON → OFF/ON, inheritance, animation, Undo; IPR/Final; three icons |
| L1 | Accept native/RS Spot/Sun/Dome/IES | Units, projection, resources, generated lights; CPU/OptiX/NET; no re-sending geometry |
| L4 | Accept RS lighting: Spread, Portal, Temperature, ray contributions, warnings. Rolled back 2026-11-19; re-done plugin-only 2026-12-03; built `Cyclex-2026.12.03-2156-win-rtx40-sm_89` (agent run, exit 0), not installed, not tested | Source 2026-12-03: RS Area Spread / Portal Spread → Cycles spread = π·value (Light tag shows it while Override is off); RS Portal uses PORTAL_SIZEX/Y; RS Color Mode Temperature / Temperature and Color (Physical and IES) → luminance-normalized Cycles blackbody tint applied after Linear(); ray contribution scales ≠ 1 and Bi-Directional → precise warnings. No wire/worker change (ray flags stay a later step). Accept: static scene with RS lights sends no light deltas in IPR; Spread 0.2 visibly narrows the beam; 2000K is orange, 6500K ≈ white at equal brightness |
| L7 P1 | Calibrate light brightness: Redshift RenderView vs Cyclex IPR | One reference scene (gray card, RS Area/Point/Spot/Sun/Dome, Image/Watts/Lumen/Radiance units, Normalize on/off, Spread 1/0.2) rendered in RS RenderView and Cyclex IPR with the same camera exposure and view transform; per-light luminance difference ≤ 5 % on the card; the `units==0 → ×100` factor and lumen/efficacy path justified or replaced. **Built and installed 2026-12-03 (RTX 40 package 2231, C4D 2026.4); agent re-measurement passed: 13 cases within 0.5 % (RS Point, Point+hidden Normalize, Spot, Rect, Rect Normalize, Disc, Sphere, Infinite, Dome, Point W @17/34 lm/W, Rect W, C4D Distant; per-pixel ratio 1.000 for Rect/Disc/Point W), Point emitter no longer visible. Not yet observed by the user.** Agent measurement via MCP in C4D 2026.4 (RS vs Cyclex Final, gray card, Raw view, centre value + per-pixel ratio): RS Point/Spot Image and Dome matched; RS Area rect/disc/sphere Image were 31.9× (=100/π) too bright in both Normalize states; RS Infinite was ~10⁴× too dark (the Area-only RS Normalize=0 reached the Cycles Sun); RS Point/Spot changed 7.9× with that hidden Normalize; 1 RS Image unit on a Point = 4π·683/LPW W (LPW 17→34 doubles RS). Source now: Point/Spot Image ×4π normalized, Area Image ×π with RS Normalize, Watts ×LPW/683 normalized, Lumens ×1/683, Infinite always normalized, C4D Distant ×π, RS Point/Spot emitter hidden from camera; cd, cd/m², W/sr/m², lm/m², lm follow the same constants unmeasured (warning). Not calibrated: RS IES, RS Physical Sun (RS adds its sky). **C4D Omni/Spot/Area measured 2026-12-03; built and installed (RTX 40 package 2300, C4D 2026.4); agent re-measurement: Omni None +1.3 %, Omni Linear R500/R300, Omni Inverse Square, Area None/Inverse Square/Linear per-pixel ratio 1.000, Spot centre +1.3 % (the Spot cone edge is softer in RS: per-pixel 0.94 over the penumbra ring); Omni/Spot with Constant/Linear falloff use radius 0 (a 10 cm sphere was 3-6 % darker); RS shows the Area emitter from behind although Show in Render is off, Cyclex does not. Unit tests not run. Not yet observed by the user.** RS Omni/Spot Falloff None = irradiance (10/π)·b·cos without 1/r² → Cycles S=40·b with Light Falloff Constant; Linear = same ×(1−d/R) (Ray Length / R, clamped); Inverse Square/Clamped/Step = physical 1/d², normalized point S=40·b·R[cm]²; Area Inverse Square family = un-normalized S=π·b (R ignored), Area None/Linear = S=π·b/1000 with Constant (+Linear ramp). Carried in LightDesc bytes 36 (falloff 0 Physical/1 Constant/2 Linear) and 40 (radius, m). Acceptance: rebuild, compare Cyclex top-down profiles with the RS references (omni none/linear/linear300/invsq, spot none/invsq, area none/invsq/linear) within 5 %. Acceptance: rebuild, rerun the same measurement. Shader balls went dark after this calibration (user 2026-12-04): `res/preview/Shaderball.c4d` uses two RS Area lights in Image units with Normalize off at Intensity 1, which the old mapping made 100/π too bright; both set to Intensity 100/π (source 2026-12-04, not built) to keep the previous ball look. **Measured 2026-12-05 on the installed build (calibrate.c4d, RS vs Cyclex Final, Raw view): Point Lumens/cd/W, Area Image/Lumens/W/nits/W·sr⁻¹·m⁻²/lm·m⁻², Spot cd all within 0.2 % (warnings dropped except Area cd). Off and fixed in source (not built): RS Spot Lumens/Watts were 33× too dark at cone 40° (RS puts the power into the cone: ×2/(1−cos(cone/2)), falloff band ignored; 90° = 6.83× confirmed); RS Infinite ignored units (Lumens act as lux: Sun strength = lux/(683·4π), 8000 lx → 0.931 W/m² measured 0.932; Watts via LPW); RS Physical Sun was multiplier 1:1, RS gives normal irradiance K·exp(−τ(m−1)) per channel, K=(173.0,159.5,147.0), τ=(0.14,0.17,0.24), m=1/sin(elevation) (fitted at 30/60/90°, default Turbidity 2/Ozone 0.35/PRG model only; others warn). Sun strength follows the object matrix: check that rotating the sun in IPR updates it.** **Built and installed 2026-12-05; agent re-measurement on that build (Final, Raw view): Spot Lumens at cone 40° and 90°, Spot Watts 3000, Infinite Lumens 8000 at 60° and 90°, Infinite Watts 40, regression Point Image/Watts and Area Nits all 1.000, Area Image 0.998; Physical Sun 30/60/90° 0.975/0.991/0.990. Not yet observed by the user.** |
| L8 P1 | Calibrate emission in shaders: RS material emission vs Cycles Emission | RS Standard/OpenPBR emission (color, weight, intensity) on a plane and a mesh light: lit card and emitter pixel value in Cyclex IPR match RS RenderView within 5 %; converter maps emission weight/intensity without a magic factor. **Measured 2026-12-05 (Final render, Raw view): RS Standard emission_weight/color match 1:1 (card 0.3002/0.3002, card-lit floor cx/rs 1.06). RS OpenPBR emission_luminance is in nits and RS emits radiance nits/683 (100 → 0.1465, 300 → 0.4393); Cyclex passed it 1:1 (683× too bright). Source fix (not built): material_reader_rs.inc scales OpenPBR emission by 1/683. Open: mesh light, IPR check after build.** **Built and installed 2026-12-05; agent re-measurement: card 1.000 for OpenPBR 100 and 300 nits and RS Standard weight 0.3 and 10; floor lit by the card 1.06 at weight 10 (the weaker cases light the floor below 0.05, under the 8-bit measuring floor). Not yet observed by the user.** |
| R1 P1 | Accept Picture Viewer/Render Settings | Output/Region/camera/color/alpha, settings migration, two Finals, cancel and close. Source: wait up to 120 s, USERBREAK on cancel. Installation and runtime not verified |
| R2 P1 | Accept Team animation/single-frame | Two or more machines; frames/tiles/assets/version/retry/cancel/denoise/VRAM |
| P1 | Accept PointCloud fixes | Counts/channels/tombstones/late ACK; matrix/material/rays; IPR/Final/.47 |

## P1 — heavy IPR scenes

Save the scene before each run; after the block — Stop in IPR.

| ID | Action | Criterion |
|---|---|---|
| HV1 | Check Instance mode | 500 → 5k → 20k clones: start, status line, Esc, memory refusal; different objects, Vertex Color and deformation are not merged |
| HV2 | Check geometry export | Phong, Normal tag, scale −1, degenerate polygons: IPR and Final as before |
| HV3 | Measure deformation of ~1 million polygons | Trace of animated Bend before deciding on Phong and writing into worker |
| HV4 | Check regression | Reload, Stop during loading, Picture Viewer after IPR, document switch; Validate |
| HV5 | Nested Cloner with Flat on inner | No UnresolvedAxis magenta; Flat on inner and outer; Instance and Multi-Instance |
| HV6 | UVW material on the Cloner itself | Multi-Instance goes as array (fast), look unchanged |
| HV7 | Accept tag projections in shader (source, not built) | Flat/Cubic etc. from tag outside mesh: single projection for all clones without separate mesh per clone |
| HV8 | Merge identical meshes between objects | Editing or deleting the owner detaches the rest; no foreign mesh and no stale ACK |
| HV9 | Instance array for Final | Motion blur and Team Render do not lose clones; Final memory lower |
| HV10 | Live Update while dragging | On Release and Manual act in PollMotion; selected object always live |

### Hair/Fur, projections and service meshes

Save the scene before starting; plugin and worker install as a pair; Stop after each item.

| ID | What to check | Acceptance |
|---|---|---|
| HF1 | Basic fur: Sphere + Fur, default Hair Material | Fur visible, color and thickness as in Cinema |
| HF2 | Styling Frizz, Curl, Clump, Kink in IPR | Fur and Hair shape changes immediately |
| HF3 | Fur: Variation, Randomize, Density, Comb (vertex maps) one at a time | Frizz preserved (ApplyMaterials); warning on approach |
| HF4 | 100k and 1M strands | Time, Esc, memory; limits give a message, not a crash |
| HF5 | Deformer and source animation | Strands follow; styling does not jump |
| HF6 | Fur on polygon selection; Fur without source | Only selection; without source a warning, render proceeds |
| HF7 | Hair without Cyclex Object tag | Renders with styling; tag only refines |
| HF8 | Cyclex material on Hair/Fur; Hair Material transparency | Tag on the object itself applies; Strand Colour, Alpha |
| HF9 | Hide, delete, Undo; disable and enable Hair, Fur | Disappears and returns |
| HF10 | Hair inside a mesh with material (Hairstyle Man; Simple Giraffe) | Color from Hair Material, parent material not inherited; IPR and Final |
| HF11 | Cloning: Clone 0 and 3, Set Roots, Root/Tip/Scale/Variation | Color and thickness identical, shape changes; Color texture repeats |
| HF12 | Root/Tip thickness, curve and Variation, Clone 0 and 3 | As in Cinema render |
| HF13 | Two Hair Materials, second via Hair Selection | Each on its own strands, including clones |
| HF14 | Color and thickness during IPR | Updates, Cinema does not crash; Hair Material not re-read every 2 s |
| HF15 | Final (Picture Viewer) for Hair and Fur | As IPR; service meshes `__hair_dummy_ignore__` not visible |
| HF16 | Hair brightness vs Standard (Hairstyle Man) | Separate light from Principled Hair; in Cyclex Final hair is darker |
| PJ1–PJ2 | Simple Giraffe Spherical; Sphere and Cube: Spherical, Cylindrical, Flat, Cubic, Frontal, Shrink, axis rotated | No magenta; matches Cinema |
| PJ3–PJ4 | Spherical/Cylindrical Offset U 20%, Tiles 2, negative Tiles; Flat and Cubic on Cloner (Instance, Multi-Instance) | Seam as in Cinema; image identical, Multi-Instance fast |
| PJ5–PJ7 | Cloner motion with projection; tag on primitive inside Cloner; Normal Map with Flat, Cubic, Spherical | Texture travels with Cloner (assess smoothness); clones have own texture, mesh shared; relief not inverted |
| PJ8 | Frontal when camera rotates | IPR and Final identical |
| DG1 | Figure out `__hair_dummy_ignore__` | In Final read as meshes with Material tag (source not confirmed); exclude from capture |
| DG2 | IPR error on restart (`cuModuleGetGlobal kernel_params: Invalid handle`) | Cause found 2026-12-16 (agent, fault report of Carousel_v02.c4d, build 1432): a cancel during the first `Scene::update` of a new Session (stage "Updating Shaders") returns before kernels load, then `Session::run_update_for_next_iteration` → `Scene::update_camera_resolution` → `const_copy_to` on an empty CUDA module (Cycles behaviour, not modified). Source 2026-12-16, not built, not built on macOS: the worker passes a cancel on only after the Session reached "Updating Background" or a sample (trace `cancel_deferred_until_kernels`). Accept: quickly restart IPR / edit during the first "Updating Shaders" of a heavy scene, no device fault; Stop of a first render waits at most for kernel loading |

## P2–P3 — render work

| ID | Action | Criterion |
|---|---|---|
| L5 P2 | Missing RS lights → Cycles (Dome Tex1, Back Plate, Bi-Directional, Area Mesh/Cylinder, Sun Saturation, Horizon) | Include/Exclude → Light/Shadow Linking (unique sets ≤63; object id needed in the wire); Back Plate as camera-only background; legacy snapshot path without Portal |
| I3 P2 | Accept native tabs, stage 2 (source) | Tabs and Cyclex without Prototype; only connected controls; values of old scenes preserved |
| I4 P2 | Accept shared Look/corrections toggle, stage 3 (source) | One settings set and processor per document; Linear/sRGB/OCIO; one conversion; alpha unchanged |
| R5 P2 | Accept Save Here, stage 4 (installed in source; source fixes) | Saving to `<project>/renhrere/0000.exr`; IPR→EXR with OCIO view; PNG8/16, EXR16/32, Separate Alpha; alpha association gate open |
| R6 P2 | Connect AOV after basic Saver | IPR view of AOV in channel menu, IPR restart on set change; Source: 21 passes, native Cinema AOV. Not connected: ID, cryptomatte, motion, shadow catcher, light groups |
| I6 P2 | HTML inspector spike | Closed: DPI and layout unacceptable (user observation); native UI chosen |
| I7 P2 | RenderView v2 and Post-FX pins | Stage 1 installed; accept DPI, dock, Look→frame p95 <100 ms at 1920²; stage 2 — Look chain in Render Settings, 3D LUT, "to file" pin |
| I9 P1 | Accept RenderView v4 | Menu Cyclex/Add/Material; References Over/Under/Wipe, Snapshot A/B; Add Save Here + Undo; show/hide during IPR; build and host not run |
| I8 P2 | Accept single Render Settings profile + IPR only (installed) | Final quality gives IPR = Final; Final/PV/Team unchanged. Denoise OFF→ON→OFF→ON during IPR, Pause→Denoise→Resume, Undo — source 2026-11-16, not verified |
| M5 P1 | Accept black new material fix | Add → Cyclex Material on selected cube in live IPR immediately gives gray 0.8 without Reload; same for Particle/pointcloud |
| A3 P2 | Accept Add buttons, tag tabs, node sliders | Add: Material, Camera from view, Area/Dome RS and native fallback; Emission/Shape tabs in tags; sliders 0.001; UV by default |
| A4 P2 | Sequences in Image Texture (Animation group) | Built, not installed. Mode Off/Once/Loop/Ping-Pong, Timing, Range, Loops, Start Offset; Start=End — auto range by folder; changes on timeline scrub |
| L6 P1 | Accept RS Sun & Sky → Cycles Sky Texture (source) | Dome source with kSky → Sky Texture (Hosek/Preetham/Clear Sky); sun = linked RS Sun or Altitude/Azimuth; sky and direction checked against RS. User 2026-11-27: works, but stutters — find what IPR sends on edit. ID repeats with L2 P2 |
| L2 P2 | Check RS Dome with HDRI | Ordinary street HDRI visible in background and lights; rotation/flip/mirror ball; asset:// URL and local EXR |
| I5 P2 | Accept prepared Pause/resume Test | Native pause + latest request/ACK; same worker/Session/samples; safe Stop |
| M4 P2 | Materials, projections, C4D Layers | Livery/Monstera/Office; nested shaders; projected Normal/Bump; selection/tag-stack; native↔converted parity |
| D1 P2 | Accept Feedback, polling/readiness and material schedule | Adjacent counts/order/severity correct; healthy materials not re-transmitted more often than 30 s; no IO spin/starvation |
| D2 P2 | Measure IPR interactivity | Metrics below; P0 more important than FPS. Source: budget 6 ms/poll for heavy animated roots; scene with heavy simulation does not hang. Live Update policies (Live / On Release / Manual) |
| P2 P2 | Accept Color/Alpha/preset; implement typed User Data | Explicit command, Undo, EN/RU; Color/Alpha in IPR/Final. Scalar/Color/Vector User Data not implemented. User 2026-11-27: particle color not transmitted; IPR Add menu has no particle material |
| P3 P2 | Custom Objects and cache/Cloner audit | Native prototypes; Cloner conflict resolved consistently; Download On/Auto/Off and render-copy; no silent spheres |
| R3 P2 | Distributed frame-wide Time Limit | Shared frame budget; until implemented, reject only this option |
| R4 P2 | Stereo / native Multi-Pass, scripts/CLI/Queue | Separate safe capture, capability and acceptance; no silent substitution of Combined |

## P2 — parsertest hypothesis

Scope and boundaries — ROADMAP (parsertest section). Builds and host runs — on a separate command.

| ID | Action | Done when |
|---|---|---|
| SP0 | Analysis of U-Render and current IncrementalScene | Source analysis recorded (live update by EXECUTIONFLAGS, raw data hash, instances, viewport via Draw). D2 baseline not captured |
| SP1 | Develop SceneDescription + diff behind a flag | Description filled by existing reader; diff gives same delta keys; incremental == full capture; old path default |
| SP2 | Split Mesh (prototype) and Instance | One geometry upload; matrix-only without resending vertices; delete/Undo/negative scale; basis of G1 |
| SP3 | Reconcile with worker by manifest | After reconnect/new epoch only missing items sent; no stale ACK and no epoch mixing |
| SP4 | Live update policies by category | Off / After Edit / On for Transforms, Camera, Lights, Materials, Geometry, Instances, Settings; After Edit does not lose edits before ACK |
| VP1 | Design IPR in C4D viewport (after SP0) | Frame output mechanism from public SDK; Draw does not read scene; one worker with RenderView. Source: prototype, color and grid geometry PASS from one observation; render at viewport size — source, not built |
| SP-gate | Decide go/no-go | D2 not worse than baseline, less geometry resending, IncrementalScene not more complex; otherwise branch closed without merge |

## P2–P3 — Blender/Cycles extension

Reconciliation and dependencies — ROADMAP (Blender/Cycles section). This queue does not authorize builds or tests.

| ID | Action | Criterion / status |
|---|---|---|
| BX1 P3 | Reverse scene converter: Redshift (C4D) scene → Blender Cycles (idea, recorded 2026-12-05) | Lights and emission use the measured constants in `docs/RS_TO_CYCLES_CALIBRATION.md` (RS Point/Spot/Area/Infinite/Dome/Physical Sun in every unit, C4D native lights with falloff modes, RS Standard/OpenPBR emission), the same values Cyclex applies. First verify the Blender light `energy`/`normalize` → Cycles strength mapping per light type; then a test scene opened in Blender matches the RS render within 5 % on the grey card. Open before it: RS IES, RS Area cd, Sun with non-default atmosphere, exposure/view transform mapping |
| M6 P2 | Accept source-only Ramp/Noise/Voronoi; continue utilities | Gradient→RGBRamp, Noise 3D fBM, Voronoi 3D F1 and capability. No build. Math/Fresnel and other modes — future |
| M7 P2 | Accept source-only extended Principled | 14 additional inputs, type22/31 sockets; neutral → old type1/17; old worker rejects before computation. Thin Wall not connected |
| M8 P3 | Accept source-only Translucent/Glass/Metallic/Toon | Assets and native factories; IPR/Final/CPU/OptiX not verified. Refraction/Glossy/Holdout — future separate nodes |
| M13 P3 | Separate Glossy/Refraction/Sheen/Holdout closures + Ray Portal BSDF | After M8. Ray Portal separate from Light Portal; old worker rejects before computation. ID repeats M9 P1 — distinguish by section |
| M10 P2 | Advanced Graph utilities: Light Path, Geometry, Math, Vector Math, Fresnel/Layer Weight, Object Info | Math (41 modes) and Vector Math (30) — source+build 2026-11-10, not accepted in host. Fresnel/Light Path/Geometry/Object Info — source+build; no CPU preview for them |
| M11 P3 | OSL Script node. **Deferred (user 2026-12-04): do not touch until GPU features are done; GPU work goes first** | Isolated pipeline with OSL (CPU only, OSL capability); compile errors in Feedback; with OptiX explicit refusal, no CPU fallback. Node: preset list or user `.osl` file; ports generated from shader parameters. Presets: an Apache-2.0 OSL shader collection (about 60 shaders; pattern/color ones should run, ones that use renderer-specific closures, texture, trace or attribute calls need checking; files without a license are excluded), downloaded with a pinned version by `fetch_deps`, not committed; recorded in PROVENANCE |
| N7 P1 | Accept source-only texture node previews | Image, Gradient→Ramp, Color Ramp, Mix Color, Normal Map, Bump etc. — Solo preview via CPU evaluator. User 2026-11-27: not all nodes have a preview; check which ones lack it |
| N8 P1 | Accept source-only CPU Noise/Voronoi | Port of pinned Cycles kernels into evaluator; preview and viewport instead of constant; by rows on all cores. At detail 15 editor does not hang, cancel works |
| N12 P1 | Accept source-only procedural textures (MaterialNodes=11) | 8 nodes: Noise 1D–4D, Voronoi, Wave, Brick, Gabor; IPR/Final vs Blender; old Noise/Voronoi scenes — same look. Source, not built |
| N9 P1 | Accept source-only ball material preview (Cycles) | Shaderball rendered by separate process, one render at a time, delay 300 ms; error → swatch. User 2026-11-27: balls fine |
| N10 P1 | Instant CPU ball (level 0), source-only | Thumbnails in fractions of a second; metal, gloss, texture recognizable; no Material Manager freezes. Normal map not considered |
| N11 P1 | Persistent preview-worker for ball (level 1) + cache | One session, closes after 30 s idle; cache keyed by graph fingerprint; yields GPU during IPR. Source 2026-11-09/17: active scene priority. Goal: thumbnail ≤0.3 s after warm-up |
| N13 P3 | Cyclex classic shaders for C4D slots (Displacer, Fields) | Postponed. Cyclex submenu: Noise, Voronoi, Checker, Wave etc. Requires new plugin IDs and resources |
| N14 P3 | Other Cycles nodes | Priorities inside: Attribute/Color Attribute (empty name — first Vertex Color; User 2026-11-27: Vertex Color works), RGB Curves high, others medium/low. OSL, Raycast — on request |
| G3b P1 | Accept displacement nodes and adaptive subdivision (MaterialNodes=12) | User 2026-11-27: Displacement OK, magenta on subdivided mesh with UV OK, Dicing Rate "seems not to work" — investigate. Source: IPR and Final, Object Tag Subdivision |
| G3 P3 | True displacement + adaptive subdivision | G3a source+build 2026-11-10: Bump/True/Both in Material Output; True re-fills mesh from model without accumulation. G3b — see above. Memory and time on control scenes |
| LL1 P2 | Light Linking / Shadow Linking (Cycles 3.2+) | No receiver_light_set/light_set_membership/blocker_shadow_set in worker; need UI, field in delta protocol with capability, Final reconciliation with Blender. Hidden meshes not exported in Final |
| G1 P2 | Shared geometry and native mesh instances | Stage 1 source, not built. Repeat polygon visit = instance: Mesh/UV not sent, one ccl::Mesh. Not done: dedup between roots, Cloner in Instance mode |
| C1 P2 | Camera projections and clipping | Source, not built. Perspective, Ortho, Equirectangular, Fisheye, Mirror Ball, Cylindrical; Near/Far → Cycles. User 2026-11-27: fisheye camera to be fixed |
| R7 P2 | Cryptomatte Object/Material/Asset | Part of stage 5 after R6: stable names from C4D; multilayer EXR with manifest; compatibility with Nuke/AE; does not pass Look and denoise |
| R8 P2 | Motion blur (transform/deformation/camera) + Motion Vector AOV | Source 2026-11-17, not built. Final: N captures at shutter moments → Object/Camera motion; IPR without blur. Not connected: per-object steps, light motion. Acceptance: rotating cube, deformer, camera, Rolling Shutter, Vector in EXR |
| R9 P3 | MP4 video after frame sequence (Save Here → File) | Checkbox (default off); encoding with built-in Cinema encoder, no ffmpeg; on error frames intact with warning. Not started |
| R10 P2 | Light Groups + Puzzle Matte (IPR and Final) | Source 2026-11-17, not built. Light Group in light tag → `LG_<name>`; Puzzle Matte 8 slots by Pass Index; acceptance: 2+ groups and matte in IPR and Final, sum ≈ Combined. Team not connected |
| R11 P1 | Final render start-up and tail (warm final worker, frame conversion on all cores, worker priority) | Source 2026-12-16, not built, not built on macOS. Measured before (agent run, bmw27, RTX 4080 Laptop, 1225 samples, adaptive, Light Tree off): 16.5 s, of which Cycles path tracing 13.8 s; Cyclex own overhead ~1.2 s (capture 0.25, worker spawn 0.1, device/kernels/BVH 0.36, last frame + OCIO + Picture Viewer 0.47). Changes: (1) a local Picture Viewer render goes to one warm worker that stays 20 s after the last render; the next render or animation frame sends only changed fields (delta of two complete captures); a vanished field of a kept entity, another AOV/Light Group set, a staged capture or Team Render use a new worker; any warm failure renders that frame again in a one-shot worker. (2) OCIO linear → rendering space applied as a 3×3 matrix (probed against OCIO, else per-pixel serial) and the frame converted on all cores before the row writes. (3) final workers keep normal process priority (was below normal). (4) persistent final routes publish early frames every 200 ms like one-shot finals (50 ms only for IPR). (5) Light Tree is off by default (bmw27: 16.7 s off vs 22.9 s on, same noise and brightness) and has its own IPR value: Render Settings "IPR only" group and an IPR window checkbox (IPR id 3324; "Preview with Final settings" uses the Final value). Agent run 2026-12-16, build 2026.12.16-1724 (bmw27, 1225 samples, adaptive, Light Tree off): first F12 15.05 s (was 16.3-17.1 s), warm second F12 14.3 s with first frame at 0.61 s (was 1.33 s), `worker=warm worker (scene delta)`; warm and cold images equal (mean 21.3102 both, max 1/255 on one sampled pixel); the worker ends after 20 s idle as designed. Found: a Light Tree toggle sent as a delta to a reused scene was ignored (off render bit-identical to on, 19.4 s) because the light manager was not tagged; fixed in the worker (also covers the live IPR toggle). Agent run 2026-12-16, build 2026.12.16-1744: Light Tree on (new process) 20.9 s, then off on the warm worker 14.0 s with first frame at 0.33 s; the warm off image equals a cold off render (max 1/255) and differs from the on image. IPR window: the Light Tree checkbox shows the scene value; toggling it live re-renders (100 spp: on 4.0 s, off 3.2 s, on again 4.0 s) and leaves the Final value unchanged. Not built on macOS. Acceptance: same image as before (pixel difference within float rounding) on bmw27 and a scene with AOVs + Light Groups; second F12 and animation frames 2+ start without process/kernel start-up (Feedback `render.frame_timing worker=warm worker (scene delta)`); cancel during a warm render keeps the worker; IPR + warm worker do not exhaust VRAM on a heavy scene; Feedback `render.warm_worker` explains every fallback |
| BI1 P2 | Import *.blend (early): a .blend scene → geometry, Cyclex node materials, render settings, camera/DoF, world colour | Source 2026-12-16, not built, not tested, not built on macOS. Cyclex menu → "Import *.blend (early)..." (Python command `src/plugin/python/blend_import/cyclex_blend_import.pyp`, id 1987654436; packaged as `python/` by both build scripts). Runs the application that opens .blend files in background with `extract_blend.py` → `scene.glb` (render-visible meshes, modifiers applied, collection instances made real, one primitive per material slot) + `scene.json` (render/IPR settings, camera, DoF, world colour, every used material node tree); merges the glb, rebuilds each material as a Cyclex graph (glossy/diffuse/glass/transparent/emission/mix/add/layer weight/noise/texture coordinate/image/normal map/hue-saturation/displacement; colours Rec.709 → document rendering space; displacement m → cm), re-points the imported tags by material name, puts the whole-object tag first, sets render settings + IPR (viewport) values, view Standard → Un-tone-mapped, camera lens/sensor + Cyclex Camera tag DoF, world colour → Cyclex Dome Light; everything not exact is listed in the Console. Known approximations: Sheen/Velvet BSDF → Principled sheen; glass distribution; world from textures/sky; focus object. Origin: agent run 2026-12-16 converted bmw27 by hand with the same logic (scene `bmw27_blender_1to1.c4d`, outside the repository): geometry identical (104 objects, 351 720 polygons), 23/23 materials rebuilt, IPR vs source Standard view mean abs error 23.9 → 7.9 /255. Acceptance: bmw27 imports with one command and renders within noise of the source except the listed approximations; the report lists every non-exact item; macOS application path chooser works; no third-party code in the repository. |
| M16 P2 | Normal Map strength 0.01 changes a glossy highlight far more than in the source renderer | Agent run 2026-12-16, build 2026.12.16-1744, bmw27 CarShellNew (noise colour → Normal Map tangent, strength 0.01 → Glossy 0.1): hood highlight in IPR 200/178/179 with strength 0.01, 223/211/212 with strength 0, source 229/227/233. Strength reaches Cycles (socket 1 exported); suspect the link colour or tangent space path. Acceptance: strength 0.01 matches the source within noise on bmw27. |
| MI1 P2 | Warn about MoInstance with History Depth > 1 | User observation 2026-12-16 (bmw27, 4-frame render): frame 0 differed from frames 1-3 on the far car; cause was a MoInstance (History Depth 10) on a static object, one coincident copy more per frame (51 -> 204 meshes); Cyclex rendered the evaluated cache correctly; replacing it with an Instance object made the frames equal (user re-render). Warning `object.moinstance_history` added in source (Feedback + Console, once per object). Not built, not built on macOS. Acceptance: the bmw27 scene with the MoInstance shows the warning once in IPR and Final; a MoInstance with History Depth 0/1 shows none. |
| G2 P3 | Scatter on native C4D generators | After G1/P3: Cloner/Matrix/Custom Objects with density/masks/seed; no duplicate memory; public evaluated output |
| H1 P2 | Native Spline + Hair → Cycles Curves (CurveDesc=2) | Installed in original repo; Final render of Hair via MCP ok; host acceptance not run; UV/image bindings, cache and attrs not connected |
| H2 P3 | C4D Hair + Principled Hair Material | H2a–H2c source; Final via MCP ok; IPR check of the checkbox not done. User 2026-11-27: not all Hair tag effects work — make a list and finish |
| H3 P2 | Accept Cinema Fur (Ofur) and Hair styling | Source 2026-12-01. Fur on Sphere and deformable mesh; all Hair Material channels; error on one object does not stop render |
| V1 P3 | Homogeneous volume materials | Principled Volume/Scatter/Absorption + Volume output; source+build 2026-11-10; Attribute/VDB grids (V2) not connected; no acceptance |
| V2 P3 | VDB / volume grids | Installed in original repo; Volume Builder Fog rendered via MCP. IPR and acceptance not verified; ready Cycles/OpenVDB mechanisms, no new solver |
| CY1 P2 | Update pinned Cycles `a456b761` → v5.3.0 (`b3f62626`) | SHA changed in all four places (`fetch_deps.ps1`, `build.ps1`, `macos/common.sh`, `build_identity.h`) and the libraries matched; worker adapted to API changes; reference scenes compared before/after in IPR and Final (image, time, VRAM); macOS build checked. **Source 2026-12-28, not built on Windows or macOS, not tested.** Changes, expected image differences and open points: "CY1" in Acceptance scenarios |
| DL1 P3 (after CY1; shipping only after B4) | DLSS Ray Reconstruction as an IPR denoiser, using the implementation in Cycles v5.3.0 | Off by default. IPR on RTX compared with OptiX on the same scenes in motion and at rest: noise, ghosting, frame time, VRAM. Unsupported GPU/driver or missing runtime gives an exact refusal, no silent fallback. Final, Team and macOS unchanged. Structure and open decisions: "DL1" in Acceptance scenarios; license conditions: `licenses/README.md`. Not started |

## P2–P3 — ideas for extension possibilities

Recorded 2026-12-04. Ideas only: implement with stock Cycles nodes (SVM is not forked).

| ID | Action | Criterion |
|---|---|---|
| CX1 P2 | Accept the Anti-Tiling node (built 2026-12-04-1251, installed in C4D 2026.4; User 2026-12-04: works; node preview change is source only) | Node `org.cinecycles.node.antitile` (Texture category): Image input (linked Image Texture), optional UV Context, Cell Scale, Seed, Blend, Rotation/Offset/Scale Jitter. Plugin macro of stock nodes (`material_antitile_capture.inc`): 3D Voronoi F1/F2 cells (Seed = z slice), per cell offset/rotation (Separate Color of the cell color) and scale (White Noise of the cell position) into Mapping (Point); two image samples mixed by the F2−F1 distance over Blend; Blend 0 = one sample. Equal settings share one cell graph, so color/roughness/height Anti-Tiling nodes stay aligned. 3D viewport shows the unrandomized image; the Node Editor preview square evaluates the real cells (source 2026-12-04). No wire/worker change. Accept: 20×20 m plane, repetition not visible, no seams at Blend 0.15; color and roughness aligned; IPR = Final; works inside Triplanar. Known: Rotation Jitter rotates tangent-space normal maps (use 0 for Normal Map images) |
| CX9 P2 | Accept Pattern Grid and Polar Coordinates nodes (source 2026-12-04; built `Cyclex-2026.12.04-1544-win-rtx40-sm_89`, agent run, exit 0; user 2026-12-04: Polar → Pattern Grid (Hexagonal, Square, Density) → Triplanar → Alpha rendered the magenta placeholder while the viewport was right: three Triplanar axes × ~67 scalar nodes + Triplanar exceeded the 255 node budget. Source 2026-12-04, not built: 2D steps are one Vector Math node instead of one Math node per axis, constant/identity steps add no node (that graph ≈ 39 nodes per axis instead of ≈ 67); Triplanar blend weights and reference offset are Vector Math (−11 nodes per Triplanar frame); image V flips are shared per Triplanar axis; Anti-Tiling offset is one Multiply Add (−2 per coordinate set). Hexagonal cell ids are now (column, row) in halves, so Cell Random values differ from the 1544 build) | Nodes `org.cinecycles.node.pattern` (Texture) and `org.cinecycles.node.polar` (Vector): plugin macros of stock Math/Map Range/White Noise/Noise/Mix nodes (`material_pattern_capture.inc`), no wire/worker change, no Mapping node so the 3D viewport keeps working. Pattern Grid: shapes Circle/Ring/Square/Capsule/Hexagon/Diamond/Plus/Stripes/Grid Lines, Grid/Brick or Hexagonal layout, Repeat/Single/Limited tiling, Center or Corner origin, scale/aspect/offset/rotation, size/roundness/thickness/softness, invert, per-cell size/brightness jitter and density, 4D noise on size (Evolution animates); outputs Color, Mask, Distance, Cell Random/Color/Center, Cell UV. Polar: Cartesian↔Polar with center, rotation, repeat, radius scale, twist. Accept: each shape/layout/tiling on a plane, IPR = Final = viewport; animated Offset/Evolution update without graph rebuild; Polar → Pattern Grid gives radial perforation; round trip To Polar → To Cartesian returns the input |
| CX10 P1 | Accept Cyclex Toolbar and new icons (source 2026-12-04, not built) | Cinema cannot open a command palette from a plugin (checked 2026-12-04 in C4D 2026.4 via MCP: `LoadFile` returns false for the palette with and without .l4d, Python has no palette API, 12676 Load Palette... only shows a file dialog, rejected by the user). So `toolbar.cpp`: dockable dialog Cyclex Toolbar (command 1987654432, also in the Cyclex menu) with 32 px icon buttons in the order of the user's palette: IPR, IPR (Viewport) / Add Camera/Area/Spot/Sun/Sun and Sky/Dome / Object/Light/Camera tag / Standard material, Converter / Customize Palettes, Save as Startup Layout; tooltip = command name and help. Opens once on `C4DPL_PROGRAM_STARTED` (preferences flag under the same ID), later the layout restores it. Icons from `icons/`: camera (tag, Add Camera tag, Add > Cyclex Camera), Cyclex IPR, Cyclex IPR (Viewport). Accept: clean preferences → toolbar opens once, docks, survives Save as Startup Layout and restart; every button runs its command; second start does not reopen a closed toolbar |
| CX11 P1 | Import Asset and Convert (built 2026-12-05 `Cyclex-2026.12.05-1917-win-rtx40-sm_89`, not installed, not verified) | Command 1987654433 `Import Asset and Convert` (`material_converter_import.inc`, icon `cyclex_import_asset.svg/png`) in the Cyclex Toolbar after the converter, the Cyclex menu and the view panel Cyclex IPR menu. Takes the Asset Browser selection (`AssetManagerInterface::GetSelectedAssets`), downloads missing assets with Cinema's progress dialog, loads them like a double click (`LoadAssets`), selects only the materials the load added (pointer diff; a scene asset that opens as its own document converts all its materials) and runs the Scene Converter with its defaults on that selection: Cyclex target, add Cyclex space, render settings, light/camera/object tags untouched, displacement tags on. Load and conversion are two Undo steps; the report goes to Console and Feedback. Accept: material asset, object asset with RS materials, scene asset, several assets at once, not-yet-downloaded asset, no selection (status message, scene unchanged); converted materials render in Cyclex IPR; a second import does not reconvert earlier materials; the button works from all three places. Open: confirm `LoadAssets` inserts synchronously for object/scene assets (otherwise the diff finds nothing and the status says so) |
| CX2 P2 | Texture scale conventions (audit done 2026-12-04, no code change) | Audit: no path converts a size-based C4D scale today. Classic procedural shaders (Noise etc.) are reported as unsupported, not translated; Cyclex nodes use Cycles frequency semantics directly; the third-party reader passes UV scale/offset, Sprite repeats and TriPlanar scale as frequencies and folds `1 / Size` math chains in `RsNumber`. Rule for future translators (e.g. N13 classic Noise): Cycles Scale = 1 / C4D size in the same unit (cm → m via ×100 where the vector is in metres); one helper per unit kind. Close when the first classic procedural translator uses it and matches C4D feature size within 5 % |
| CX3 P2 | Accept On Release refresh while held (built 2026-12-04-1251, installed in C4D 2026.4, not verified) | Existing Live Update policies (Live / On Release / Manual for Geometry, Instances, Materials; transforms, camera, lights always live) gain `kLiveReleaseRefreshId` 3819 "On Release: Refresh While Held (ms, 0 = off)", default 1000: during a long hold the deferred categories refresh once per interval on a data pass. Accept: On Release + a 5 s deformer drag updates about every second; 0 waits for release; no edit lost after release |
| CX4 P3 | In-memory image transfer (investigated 2026-12-04, closed) | Disk images reach the worker as the original resolved path; asset/preset/ramdisk URLs go through the SDK `UrlFileCache` file; Team Render uses the downloaded asset path. The plugin writes no temporary image files and bakes no C4D shaders, so a shared-memory loader has nothing to carry. Reopen only if shader baking is added |
| CX5 P2 | Accept Layer shader and Fusion composition (built 2026-12-04-1251, installed in C4D 2026.4, not verified) | Before: only the top active Layer source was used. Now all active shader layers composite bottom to top with exact Normal / Multiply / Screen / Add / Subtract at layer opacity (shared `BlendExpression`, also used by Fusion, which supported Normal only); Invert flag applied. Other modes → Normal with a precise Feedback note; alpha flags, folder composition and non-shader layers (adjustments) stay reported. Accept: two-layer stacks per mode at 50 % in IPR vs C4D render within 2 %; converter output equals IPR |
| CX6 P2 | Accept Wire Rerouter support (source 2026-12-04, not built) | `ImageSource` follows any chain of `net.maxon.node.reroute` (in → out) to the producing port, so every Cyclex reader, IPR, converter, previews and material stamps see through rerouters; a rerouter with nothing on `in` counts as unlinked; a chain over 256 hops or a cycle is rejected with Feedback. Accept: Image → 2 rerouters → Triplanar / Standard Surface renders equal to the direct wire in IPR and Final; node previews unchanged; removing the rerouter input = unlinked default |
| CX7 P2 | Accept Triplanar Scale Coefficient and previews (source 2026-12-04, not built) | New Triplanar port `scale_coefficient` (Scale Coefficient, constant, slider 0.1–4 step 0.001, any value > 0, default 1) multiplies Scale X/Y/Z, also a linked Scale (Vector Math Multiply). Viewport stand-in now uses the first axis input with a link (X when Same Image) instead of always X; the Node Editor preview square shows X | Y | Z inputs in thirds when Same Image is off. Accept: coefficient 2 = Scale ×2 in IPR and Final; old scenes (no port) unchanged; Triplanar with only Y linked previews that image |
| CX8 P2 | Accept Triplanar Reference Object link and Reference Null (source 2026-12-04, not built) | Name lookup removed: port `reference_object` (string) replaced by `reference_link` (Uuid, constant, hidden in the graph; Attribute Manager object link with picker/drag-drop, accepts objects). The object is found by its creator marker, so renaming or duplicate names do not matter; a deleted object is reported. Command Cyclex > Materials > Cyclex: Create Triplanar Reference Null: selected Triplanar nodes of the active material (all when none selected) get a new cube Null on the first object using the material, sized to it and selected; Projection Space = Reference, Mode = Object. One undo step for the Null. Open: a button inside the node (no SDK example for node-port command buttons yet). Accept: pick/drag an object into the field and rotate it, IPR follows; rename the object, still linked; command creates the Null and the projection follows its gizmo; old scenes with a name lose the link (no legacy scenes) |

## B2 — macOS port stages

Scope and decisions — ROADMAP. First target arm64 / Cinema 2027; only RenderView moves to Mac, legacy IPR not built. Source snapshot transferred 2026-11-05; preflight on Mac not run.

| Stage | Action | Completion criterion |
|---|---|---|
| B2 P3 | Apple Silicon / Cinema 2027 port | OS adapter → CPU → Metal → OIDN → arm64 package; statuses source/build/install/runtime separately; build not accepted |
| B2.0 | Fix sources and Mac preflight | Commit + dirty receipt; chip/RAM/macOS/Xcode/Metal/SDK/CMake/Python/Cinema; pinned libs and deployment target |
| B2.1 | Isolate Windows OS adapter | Windows IPC/ACK/mailbox preserved; shared targets without windows.h; checks only on separate commands |
| B2.2 | Darwin transport/OS glue, native CPU build | Launch, HELLO, scene load, RGBA, ACK; partial I/O, timeout, cancel, EOF, child reap; paths with spaces and Cyrillic characters |
| B2.3 | Accept local CPU IPR/Picture Viewer | Camera/light/materials/geometry, Pause/Resume/Stop/Reload; two Finals; checker does not reach file |
| B2.4 | Connect and accept Metal | Device/MetalRT/kernel status, BackendMetal=1; refusal without GPU, no CPU fallback; CPU/Metal color and alpha compared |
| B2.5 | Connect and accept OIDN | DenoiseOIDN=1; clean/noisy fixtures; alpha unchanged; error visible, no silent disable |
| B2.6 | Full runtime and reproducible Mac build | arm64 .xlib, worker, dylibs, Metal resources, res, licenses, manifest, dSYM; package works outside build trees; pair install/rollback |

## P3 — delivery

| ID | Action | Criterion |
|---|---|---|
| B1 P3 | Accept source receipts; continue reproducible Windows build | Helper source-only: archive/hash/worker ID/input guards. Remaining: clean checkout, matching PDB, installer/rollback, presets; CI separately |
| B3 P3 | Prepare public release | Maxon-issued IDs and compatible migration; licensing; signing; full runtime package |
| DR1 P1 | Send Diagnostics: About Cyclex → user-confirmed anonymous report to `https://cyclex.tech/api/report` (source 2026-12-16; universal Windows build 2026.12.16-1432-win-rtx OK (menu command added), not installed, not built on macOS; receiver deployed on cyclex.tech 2026-12-16) | Report = hardware/OS from `Application::GetMachineInfo()` (no computer/user name or machine ID), package lines of `VERSION.txt`, plugin build, Cycles SHA, Cinema 4D version, newest `Cyclex-IPR-*.csv` (last 2 MB, view pointer zeroed); no scene, names or paths. The user sees the content before sending and gets an ID `CX-…` in the clipboard. Receiver, nginx include and `PULL_REPORTS.bat` live in the website repository (`report-service/`), not deployed. Check: Windows and macOS builds; send with and without a trace; server stores `<day>/<ID>.json`; pull copies it to `E:\VIBECODE\Cyclex-reports`; behaviour without network (error message, Cinema 4D not hung) |
| B5 P2 | CPU kernels for every x86-64 CPU | Windows builds use `WITH_CYCLES_NATIVE_ONLY`, so the CPU kernel gets the build machine's `/arch` (`/arch:AVX2` on the current build PC). Build with runtime kernel selection (SSE4.2 / AVX2) instead, or refuse CPU rendering with a clear message on a CPU without AVX2; never build a release on a machine with AVX-512 while native-only stays on |
| UH1 P2 | Create user help (`docs/user/help/`, HTML, `*.en.html` + `*.ru.html` with the same content) | One page per area (Render Settings, IPR window, materials and nodes, lights, tags, Scene Converter, AOV/Multi-Pass, Save Here, install); index page with language switcher; reachable from the plugin (Help button or menu). Pages match the current UI labels and say what is unverified. Started 2026-12-08: draft `color-output.*.html` (IPR colour, Save Here colour/presets/paths, Cinema Save buffer space); not yet checked against the installed build |

## Acceptance scenarios

Common to all routes: deletion, document switch and Stop; compatibility of worker and older scenes; no stale ACK and no extra geometry sending. Specific runs and numeric baselines are agreed separately; no PASS is claimed for these scenarios.

### I2 (alpha)
- Alpha 0 / 0.5 / 1 and texture cutout: Float32 without 8-bit step; RGB and alpha of one epoch/generation.
- Transparent Background + HDRI: A=0 on background, environment keeps lighting; edges on white and black without halos.
- Cinema PNG8/PNG16/EXR × Straight Alpha ON/OFF separately for 2026.3 and 2027; Save during frames and after Stop — whole publication.

### I1 (IPR/PV)
- Two windows and RestoreLayout with one observer and worker; second Start rejected before cleanup; dock/resize/show-hide during IPR and loading.
- RGB/Alpha/BW, under/over, opacity, cover/contain/stretch, missing/oversized/ICC; paths with spaces and Cyrillic characters.
- CM from IPR and Render Settings, Undo/Redo, AgX/ACES, display/view OFF; IPR↔PV color parity; last frame after Stop without stale generation.

### A0–A2 (authoring, converter)
- A0: three descriptions/choices/bounds; values after Undo, save/load.
- A1: PNG/JPEG/EXR drop on canvas; several stills with spaces and Cyrillic characters; UDIM — warning; old scene after reopen without changes to IDs and links.
- A2: Analyze does not change scene; Convert — one Undo group and rollback; hidden and nested objects; existing Override; renderer OFF/ON; compact dock/DPI.

### T1
- Source/OFF → seed/ON → OFF/ON, inheritance, animation, Undo; lens fit landscape/portrait; Override atomically replaces ancestor state.
- Icons of three tags; edits without unchanged geometry; .47 scenes preserve animated/native source behavior.

### L1 (light)
- CPU/OptiX Point/Spot/Area/Sphere/Sun/Dome/Portal/IES; cone, blend, Sun angle and EV checked against an independent model; no hidden energy compensation.
- Multiple Domes, HDRI rotation, mirror ball; missing/invalid IO; Stop/cancel/close during loading.
- Old worker rejects extended revision with a specific error; Team ≥2 hosts; Override OFF / first ON / Undo / .47.

### M1–M4 (materials, UV)
- M1: first TakeOutput before Compute does not complete request; last iteration and terminal failure complete; cancel and close without leaks.
- M2/M4: RS image spaces sRGB/Raw, explicit Linear Rec.709; URL and links preserved; IPR/native parity without blind gamma fix.
- M3: on Corn Plant compare object/binding IDs and exported_uv_count; missing tag, count mismatch, non-finite maps; diagnostic packet valid UTF-8.
- M4 (Livery, Monstera, Office): nested Bitmap/Normal; Flat/Cubic offsets; GetMaterial()/ID instead of index; Undo and live edits. Not a promise of full support for intermediate nodes.

### R1, R2, R5–R6, P2, P1
- R1: settings migration, CPU/OptiX, two Finals; close PV, exit and cancel without host crash; first-error context preserved.
- R2: frame distribution and tiles without seams or gaps; retry/disconnect/cancel; no silent fallback.
- R5: Save Here — Stop before/after encoding gives no false success; temporary files removed; Beauty/Alpha pair not atomic.
- R6: Z/Normal/Emission and 21 AOVs without Post Effects; Undo/Off; EXR32 Multi-Layer ON/OFF. User confirmed the defect in name `…_aov_1.0001`: check individual files, Unicode and repeated frame.
- P2 (Color/Alpha): one Undo/Redo, no reassign in both menus; Color/Alpha from ParticleGroup in IPR/Final.
- P1 (PointCloud): counts/channels; late ACK; IPR/Final and old worker.

### D1 and I4 (Feedback, polling, Look)
- Feedback: identical code/text/context with new severity gives new entry; repeats not more than once per 1 s/entry; Export JSONL keeps counts.
- Material polling: selected + registry process material once per pass; ready maps wake waiting ones; expired material releases pending counter.
- I4: OCIO config failure or empty required profile — specific refusal before Look publication; Display OFF with unavailable config gives linear target.

### I5 (Pause/Resume)
- CPU and OptiX: pause during loading and between samples; fast Pause→Resume→Pause; duplicate/unknown ACK does not show new intent as completed.
- Camera, material, light change during pause without capture and resend; after Resume current state applied.
- Stop, Reload, close, exit from pause: cancel wakes wait, cleanup frees resources; old worker without PreviewControl — Pause unavailable, IPR works.

### D2 (metrics)
- Targets, not measured results: warm observation→ACK P95 ≤150 ms; ≥5 frames/s; during drag ≥2 new frames in 2 s.
- Burst, Undo, Stop, Reload and IPC loss do not lose data before ACK; incremental scene matches independent full capture.
- Process.Responding and repeated old frame do not prove responsiveness.
- Agent trace analysis 2026-12-06 (two user IPR traces, installed build of 2026-12-05): observe→SceneApplied P95 75 ms,
  drag 10–17 frames/s; display colour P50 8 ms but P95 171–182 ms (full-resolution frames ~150–210 ms each), which drives
  frame→bitmap commit P95 205–226 ms. Prepared in source, not built: the IPR view transform is baked once per profile
  into a 65³ cube over a log2 shaper and applied with tetrahedral interpolation (`presentation::DisplayLut`); the bake is
  checked against the exact converter (≤0.5% of 4096 probes above 1/255, max ≤8/255) and falls back to it otherwise,
  journaled as `color.lut`. Save Here keeps the exact converter. Acceptance: display colour P95 ≤30 ms at full
  resolution, frame→commit P95 ≤150 ms, no visible difference against Picture Viewer.
  Build 2026.12.06-1407 (user trace 14:24, ACES 1.0 SDR-video, 1280×720): bake rejected at max 6.355/255 (0.366% above 1/255), exact path used, display colour P50/P95 180/213 ms; tolerance raised to 8/255 in source.
  Automatic navigation edge now also counts the host colour cost of the last interactive frame (ns/pixel × sent size) against the 30 ms target; before, a fast GPU grew the edge to 1280 (the full 1280×720 frame) while each drag frame spent ~180 ms in colour. Prepared in source, not built.
  Built and installed 2026.12.06-1628 (LUT accepted, max 6.355/255); user observation 2026-12-06: "better". Agent trace 17:45: frame→commit P50/P95 25/83 ms, display colour P95 22 ms, delta→first frame P95 90 ms, observe→SceneApplied P95 94 ms. Display-colour and frame→commit acceptance met on this scene; Picture Viewer comparison not done. Default Motion resolution stays Automatic (Full preview measured ~5 frames/s at 1280×720).

### N1–N6 (nodes, source)
- N1: Asset Browser — Cyclex in Nodes, 6 subcategories EN/RU. N2: Standard Surface → Output; presets Toon/Glass/Metallic/Translucent.
- N3: port groups collapse; old materials without loss. N4: Gradient → Ramp Fac; Noise follows tiling and tag projection.
- N5: Glass/Metallic in viewport approximate. N6: Noise/Image → Displacement gives Bump; old worker (MaterialNodes=1) rejects specifically.

### M6–M8 (materials, source)
- Ramp Fac from Image/Noise/Voronoi; hard stops, 1/64 knots, nonfinite and truncated payload; LUT quantization on sharp transitions.
- Principled: neutral → old type1/17; each extra → type22/31; defaults, copying, converter preserve; SSS units, anisotropy, coat normal.
- Old worker rejects new graph before computation; Stop, delete and Undo without stale frames and leaks.

### H1 (Curves)
- Curves OFF on old scenes — same look; open/closed, Bezier/B-Spline, angles, negative and nonuniform scale.
- Tag removal, document switch, Undo — retirement, VRAM plateau; malformed, NaN, truncated data — no partial ACK and out-of-bounds.
- Runtime not accepted; host acceptance not run.

### CY1 (Cycles v5.3.0, source 2026-12-28, not built)

- **Upgrade**: `fetch_deps.ps1` / `build.sh deps` move a checkout from the previous pin to the new one (refused with local changes); the build scripts remove Cycles build trees of another revision, so the first build recompiles Cycles and all kernels.
- **Worker**: object and light visibility use `PATH_RAY_VISIBILITY_OBJECT_ALL` (`PATH_RAY_VISIBILITY_ALL` no longer contains the Raycast bit); volume grid names go through `Attribute::name_volume_standard`. No other call in `src/worker` was found to need a change by reading the header differences; only a build proves it.
- **Libraries**: a shared KTX library is new beside OpenImageIO 3.1.16; `src/worker/CMakeLists.txt` installs it beside the worker. Check that the worker starts from the package on a PC without developer tools.
- **CUDA**: stays on 12.8 because CUDA 13 cannot compile `sm_61` (GTX 10xx). Cycles now asks for driver 580 or newer, but only sets a flag that the worker does not read; check an older driver before promising support for it.
- **Expected image differences** (Cycles fixes, not regressions): Motion Vector AOV no longer contains camera motion on background pixels; multi-scatter glass energy; Oren-Nayar multi-scatter albedo; thin glass roughness; fractional coat weight; textures seen through rough bounces are filtered less when Filter Glossy is below 1; sRGB matrix constants. Everything else must match within noise.
- **Compare before/after**: package `2026.12.16-1816` against the new one on the same scenes in IPR and Final: textures (sRGB, Linear, ACEScg, HDRI, grey with alpha), glass, coat, hair, VDB volume, motion blur, lights hidden from camera, objects with ray visibility off, OptiX denoiser with albedo/normal, Team Render (both sides need the same Cycles SHA). Record image difference, time and VRAM.
- **Not exposed yet**: Principled dispersion, Glass anisotropy, Integer/Boolean Math, Gaussian splats. Their defaults keep the old look.

### DL1 (DLSS, structure read from Cycles v5.3.0 source, not run)

- **Build**: `WITH_DLSS=ON` calls `find_package(DLSS)`; Cycles has no find module for it, so our build provides one that sets `DLSS_FOUND` and `DLSS_INCLUDE_DIR`. Headers only, no NVIDIA library is linked. The SDK is downloaded pinned by `fetch_deps.ps1`, never committed.
- **Runtime**: `nvngx_dlssd.dll` is searched beside the executable, in the driver and in the Cycles resource path (`path_get()`), so it can lie in our `worker` folder; NGX logs go to its cache path. The SDK guide asks for driver 580 or newer.
- **Device**: CUDA/OptiX only; the support query sets the `DENOISER_DLSS` bit, which the existing `denoise_device.denoisers` check in `src/worker/main.cpp` can use.
- **Worker** (`src/worker/render_settings.h`): `Denoiser()` is fixed per platform today; it becomes a setting. DLSS needs `set_denoiser_type(DENOISER_DLSS)`, the full pass mask through `set_denoiser_passes` (albedo, specular albedo, normal, roughness, depth, backward motion, specular motion; Cycles creates only the passes in the mask), `set_denoiser_upscale_factor` and a matching `set_denoiser_quality` (High → Quality, Balanced → Balanced, Fast → Performance; upscale 1.0 → no scaling).
- **Forced by Cycles**: adaptive sampling off, pixel jitter on, no start-resolution divider, upscale 1.0 when the scene has a shadow catcher; output below 32×32 is refused.
- **No accumulation**: the scheduler resets the accumulated samples on every update, so a still view does not converge to the Final image; it stops after the Samples setting, counted across the resets. Decide: switch to OptiX when navigation stops, or keep DLSS until the user turns it off.
- **Application ID**: Cycles hard-codes the NGX application ID issued to Blender. Cyclex must not ship with it and Cycles is not modified here: decide between an upstream option and one recorded build patch that passes our own project ID.
- **Settings**: new values go to the end of `render_settings.h` as "IPR only" (denoiser, upscale 1.0 / 1.5 / 1.72 / 2.0, the SDK modes); saved scenes keep OptiX. Protocol: new capability, never a reused bit.
- **Memory**: about 154 MB at 1080p and 579 MB at 4K (SDK guide) on top of the passes; include it in the VRAM report.

### Acceptance 2026-11-10 (M2, G3a, M10, V1)
- M2: dark sRGB texture not brighter than before in IPR and Final; Linear/Raw/ACEScg and HDRI unchanged.
- G3a: Displacement True/Both on dense mesh; Scale edit 5–10× does not accumulate; return to Bump restores mesh.
- M10 and V1: Math, Vector Math, Fresnel, Layer Weight, Light Path, Object Info; Principled Volume — fog inside cube; Emission/Blackbody glow; old scenes unchanged.

### B1, B2 (packaging and macOS)
- B1: CheckOnly does not change package and IDs; wrong pin or compiler failure — no complete=true, previous pair and latest.json intact; matching PDB checked separately.
- B2: local IPR/PV — first gate; Mac NET not declared supported until separate runs; Windows and macOS statuses kept separate.
