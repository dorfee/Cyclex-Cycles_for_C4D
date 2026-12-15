# Known issues and limitations

Source: the original Cyclex repository, commit ca96e6b. Entries were collected from its stability, materials-viewport, STATE and AGENTS files; nothing was re-verified in this repository, and no builds or tests were run here.
User observations are kept separate from agent runs. Statuses: "open", "cause found", "fixed in source, not built", "fix installed, not accepted". Existence of code does not mean acceptance.

## Stability

- **S1, CUDA illegal address (P0).** Error at copy_from_device after integrator_shade_surface / prefix_sum (user trace, 2026-10-31). Status: open, cause not found; proximity to the Area size change does not prove the cause. Do not introduce auto-restart or a hidden backend fallback.
- **S2, Stop / Session::wait hang (P0).** After User Stop → the cancel thread did not return from session_wait (user observation, 2026-10-31). Link to TDR and the nvlddmkm driver is not proven; the worker stack was not saved. Status: open. A cached partial dump on cancel stall >1 s exists in the source; its completeness and the exit on hang are not accepted.
- **S3, Asset Browser execute-null crash (P0).** c0000005 in tool_system / c4d_assetbrowser (user dump, 2026-10-31). Cyclex is not in the original fault stack; early state corruption by the integration is not ruled out. Status: open; the exact action and asset are not identified.
- **S4, RenderView: crash on the gear button and after restart (P0).** User observation, 2026-11-02: crash when pressing Settings and "IPR does not start" after restart. Native report: c0000005 at Cinema4D.exe+0x33DC3; no direct Cyclex frames. Repeated 2026-11-02 22:01 on the same build with the same fault site. Status: cause not established; replacing the buttons and splitting the UI did not remove the repro. The new Test panel works according to the user's manual report, but this is not acceptance of S4.
- **Project Color Management: ACCESS_VIOLATION (user observation, 2026-11-19).** Probable cause (not proven): SetObject from MSG_DESCRIPTION_COMMAND. Status: fixed in source (the button now queues only SetMode); verification not marked.
- **Final stays on Preparing for ~120 s with an empty generator (user observation, 2026-11-26).** Cause found: the offline generator without a cache held waitingCache, and the render copy was not recomputed. Status: fixed, built, not installed.
- **Final: stop at render.main_thread (user observation, 2026-11-16, LAMP_3line).** Status: fixed, built, not installed; acceptance — R1.
- **Missing asset stopped IPR (CyclexV5 log, undated in source).** "Image asset not found", then "No asset found for Url" stopped IPR; a repeated Start refused at the initial capture. Status: fixed in source (any resource failure other than OutOfMemory is now a warning and a constant), not built; the Maxon error class is not established.
- **Cloner Instance 20 000 × 39k triangles: capture 613 s and "Initial state publication did not finish".** Cause not established (presumably memory: identical meshes are not merged). Status: open.
- **Feedback repeats camera up to 3030 and reflective-layer (D1).** Cause of the crash not established; JSONL size does not prove data loss. Status: open; host/performance acceptance of D1 not done.
- **Old r7 / cache / material crashes (2026-10-25).** Not declared fixed by the new build. Status: not confirmed.
- **Closing PV and Cinema, two Final runs, Final after IPR, documents/Undo, teardown/VRAM, network failures.** Not accepted; they require acceptance before a stable release is declared. Status: open.
- **Scene larger than the snapshot limit (user observation, 2026-11-04).** A 1.87 M-polygon document gave "Delta transport state is invalid" with a 256 MB limit. The limit was raised to 1 GiB, staged sending is in the source; a compact shading record is a separate task. Status: fixed in source, not built.

## IPR and viewport

- **Freeze after releasing a camera orbit with Motion resolution = Progressive (user observation, 2026-12-06, build 2026.12.06-1407).** Full preview feels better but still "jelly" compared with the reference renderer. Agent trace analysis (Cyclex-IPR-65360-350653125): one main-thread silence of 2885 ms after a release, while the worker kept delivering and colour-preparing 5 frames that were never committed; no Cyclex main-thread event covers the gap, so the blocking call is not identified. Full-preview trace of the same session: largest main-thread gap 220 ms. Agent trace 2026-12-06 16:38 (build 1628, LUT accepted): colour P50/P95 34/53 ms, frame→commit P95 148 ms; with Full preview every drag (orbit and zoom alike) runs at ~5 frames/s because each 1280×720 frame takes ~130–190 ms on the GPU, while Automatic gave ~15 frames/s. The user works in the editor view (viewport IPR), whose texture was drawn with TEMPORARY and so re-uploaded (~11 MB float) at every view redraw; plain scene redraw without IPR measured 3–53 ms. Status in source (not built): Motion resolution default back to Automatic; viewport IPR texture cached per bitmap (SetDirty on each new frame); trace kinds viewport_ipr_draw_us / viewport_ipr_prepare_us; RenderView panel draws navigation frames with the fast system filter. Progressive freeze cause still open.
- **Camera stutters, especially Alt+RMB (user observation, 2026-12-01).** Start of motion after a pause >300 ms: p50 about 150 ms. Status: fixed in source (full quality after 1.5 s with the mouse held, DropFullFrames and others), not built. The On Release / Manual policies do not yet act in PollMotion.
- **IPR region: mirrored frame and "Invalid output tile bounds" (user observation, worker 2026-12-01).** Cause found: Tile::offset was subtracted from the region position. Status: fixed in source, not built; the same line serves Team Render single frame.
- **Denoise stays noisy after re-enabling (user observation, 2026-11-16).** Cause found: with Denoise OFF, Combined was downgraded to NOISY and saved. Status: fixed in source, not built; acceptance — I8.
- **Viewport color: 8-bit texture clips white near 208 (VP1, 2026-12-01).** A float texture gave an agent measurement of the grid; the bottom border row reads 222 instead of 255; cause not established. Status: open, IPR frame not checked.
- **Viewport: Triplanar gave a white object.** Cause found: Snapshot rejects MappingTyped / VectorTransform. Status: fixed in source, not built.
- **SpecialEvent during modal dragging not verified.** Status: risk, open.
- **Clone changes without growth of dirty counters are visible only on audit, up to 15 s.** Status: known limitation, open.
- **Esc during scene read: cancel took effect after 8.8 s (build 192654-003).** Memory-related failure, clearing the status line, and Esc in another application are not confirmed. Status: partly confirmed.

## Materials and textures

- **M9, black Base Color after detaching Gradient Texture (user observation, 2026-11-08).** Cause found: changing the shader in used_shaders did not invalidate the device shader ID (worker, delta_scene.h). Status: fixed in source, not built; its role in the symptom is not confirmed. TODO: M9.
- **M1, Cyclex materials initially white without textures (user observation, undated in source).** A TakeOutput path was found that declared final before Compute; in the described case it is not proven. Status: fixed in source, not built; first texture load not accepted. TODO: M1.
- **M2, part of IPR is lighter (user observation, undated in source).** The RS viewport is correct; IPR with RS and with converted materials is lighter, Hydrangea looks normal. Cause not established; fixes for RS space transfer and the Linear profile are in source, not built. TODO: M2.
- **M3, Corn Plant magenta (user observation, 2026-10-31).** Binding with MissingUv, selected_uv_ordinal = -1; where the UV is lost from source / cache is not localized. Status: open; UV provenance diagnostics are in source, not built. TODO: M3.
- **Ramp with no connected inputs — magenta (user observation, 2026-11-27).** No static cause found; the switch was simplified. Status: fixed in source, not built; if it persists, the cause line from the Cinema console is needed.
- **Sponge on a subdivided mesh with UV — magenta MissingUv (user observation, 2026-11-26).** Cause found: UV in subd_attributes was not considered. Status: fixed in source, not built. ID: G3b.
- **Aixterior Rock after RS conversion: "Material exceeds 255 translated nodes".** Cause found: 5 Triplanar nodes of ~55 nodes each. Status: fixed in source (projection reuse), not built.
- **Aixterior Rock black in the shaderball: "Stale or unknown material socket delta".** Cause found: a leftover Emission field of the neutral descriptor. Status: fixed in source, not built.
- **Material ball with relative image paths — magenta (user observation, 2026-11-19).** Status: fixed in source (the owner document's folder), not built.
- **Fresnel / Layer Weight / Glass: hard edges (user observation, 2026-11-27).** Cause found: vertex order (a,c,b) produced inverted faces. Status: fixed in source, not built; soft-edge check, Backfacing = 0 outside and Displacement are needed.
- **Attribute / Color Attribute with an empty name.** Attribute takes the first Vertex Color (source). Static cause of the Color Attribute failure not found. Status: Attribute — fixed in source; Color Attribute — open.
- **Preview of some nodes in Node Editor; Dicing Rate "seems not to work" (user observation, 2026-11-27).** The preview list was extended in source. Status: partial; Dicing Rate — open.
- **Office / Funny Face: projections.** Visual acceptance of axis / offset / tiling and projected Normal / Bump is not closed; assignment by index or name is not inferred. Status: open. TODO: M4.
- **Spatial and Camera Mapping tag projections: magenta.** Frontal, the seam around the axis, and the render are not checked numerically. Status: open. Reference: HV7.
- **Phong / Normal Tag, nonuniform and negative scale, hard edges, UV seam shading.** Fixes exist; a combined parity/Undo acceptance is needed. Status: open. TODO: M4.
- **Missing asset PSD (LENS_IMG).** Instead of a capture failure, a constant fallback with a warning is used; resource-ready does not mean the asset was found. Status: behavior (source).
- **Node approximations.** Sprite, RaySwitch, complex procedurals, Color Layer and nested classic conversions may be approximations; the full C4D Layers composition is not implemented. Status: limitation, not full support.
- **Color profiles.** ACES2065-1 and other unsupported profiles are converted by the converter to Auto with a warning; an unknown explicit profile is an approximation. Status: limitation.
- **Viewport approximates nodes.** Glass, Metallic, Toon, Translucent and Noise/Voronoi on CPU do not equal Cycles. Status: approximation.
- **Triplanar 1:1 with RS not verified.** RS does not render in C4D 2027 (log: Maxon App 2024.1.1 < 2024.5). Status: not verified.
- **The Standard Render converter does not transfer:** displacement, UV Context, coat / sheen / SSS, Color Adjust, camera exposure and bokeh, Light / Camera tag values; lamp brightness is approximated. Undo does not restore external references to replaced cameras and lamps. Status: limitation, reported by the converter.
- **Standard converter, In place: an old node material after RemoveGraph did not accept channels (agent observation via MCP, black render).** Fix in source: materials are replaced with new ones. Status: fixed in source, not built.

## Lights, cameras, volumes, Hair/particles

- **Cyclex node space: "initialization failed: illegalargument" (user observation, 2026-11-02).** Cause not established; fixes to the tag description resources are installed, runtime acceptance not performed. Status: fix installed, not accepted; the groups of all three tags and the CYCLE values need checking.
- **RS Area Spread, Portal, ray scale, Color Mode Temperature (agent check via MCP, 2026-12-03).** In the built package 2026.12.03-1509 RS Spread is ignored (always π) and Color Mode Temperature is ignored (Color is used). Re-done plugin-only in source 2026-12-03: Spread, Portal size/spread, Temperature; ray contribution scales and Bi-Directional give warnings only. Status: fixed in source, built 2026-12-03 (RTX 40 package 2156), not installed. TODO: L4.
- **Light brightness vs Redshift (agent measurement via MCP, C4D 2026.4, 2026-12-03).** In built packages: RS Area (rect/disc/sphere) Image units are 31.9× too bright; RS Infinite is almost black (the Area-only RS Normalize=0 is passed to the Cycles Sun); RS Point/Spot get 7.9× brighter when that hidden Normalize is on; RS Watts/Lumens ignore the RS 683 lm/W constant; RS Point/Spot show a 10 cm sphere in camera. RS Point/Spot Image and Dome already matched. Status: fixed, built and installed 2026-12-03 (RTX 40 package 2231); agent re-measurement within 0.5 % for all measured cases. Still open: RS IES, RS Physical Sun, shader emission. TODO: L7, L8.
- **Cinema Omni/Spot/Area brightness and Falloff vs Redshift (agent measurement via MCP, C4D 2026.4, 2026-12-03).** RS renders them non-physically: Omni/Spot irradiance (10/π)·b·cos with Falloff None (no 1/r²), ×(1−d/R) for Linear, and Inverse Square / Clamped / Step all as 1/d² with (R[cm]/d[m])² (= Cycles point 40·b·R² W); Area: Inverse Square family = radiance b (R ignored), None/Linear without 1/r² at radiance b/1000. Installed Cyclex ignores Falloff (always physical, Relative ×100). Status: fixed (LightDesc bytes 36/40 carry falloff mode and radius; worker uses Cycles Light Falloff Constant and Ray Length; Omni/Spot radius 0 with Constant/Linear), built and installed as RTX 40 package 2300; agent re-measurement within 1.3 % on the card (9 cases). Remaining: Spot cone penumbra is softer in RS than in Cyclex; RS draws the Area emitter seen from behind although Show in Render is off. Not measured: Area sphere/disc shapes, Area size other than 200 cm, Photometric light. TODO: L7.
- **Include/Exclude, Light Linking, Tex1, Back Plate, Bi-Directional, mesh emitters.** Not implemented; warnings are issued for some. Status: not supported. TODO: L5.
- **RS Sun & Sky.** Orssky is converted to the Cycles Sky Texture; the linked RS Sun remains a Cycles Sun, and the sky disc is off. Status: approximation, source not built.
- **Sun & Sky stutters (user observation, 2026-11-27).** Status: open.
- **RS Dome HDRI: "EXR does not load" (user report, 2026-11-03).** The log showed the asset loaded; the studio HDRI is nearly black. Status: not confirmed; a check with a regular HDRI is needed.
- **Light units and projections are partly approximate.** Status: approximation; host/NET acceptance open.
- **Volume: velocity / motion blur not connected.** Deferred by user decision. Status: not implemented.
- **Volume: volumes inside Cloner / Instance, NET / Team Render, macOS not connected.** On macOS the worker without OpenVDB fails with "Worker lacks VolumeDesc=1". Status: not implemented.
- **Volume Set with two density grids: the second is skipped (warning).** Status: behavior, known.
- **Volume density converted to cm (object scale 0.01).** Existing volume materials become about 100 times denser. Status: behavior change in source; acceptance not marked.
- **Pyro Output: IPR with "On (Export)" consumed simulation VRAM.** Fixed by switching the channels to On for IPR; Final checked by the agent via MCP (frames 41, 51). Status: fix installed, IPR not checked live; the reliable path via VDB cache is not verified.
- **Hair with Curves: crash at render start (user observation, 2026-11-12).** Cause found: SplineObject::GetLineObject on nullptr for Ohair. Status: fix installed; agent Final without errors, IPR and the Curves checkbox not verified.
- **Fur object: crash "Curves: generator cache is not ready" (user observation, 2026-11-12).** Status: Fur does not render fully, gives one warning; Fur emulation — TODO H3.
- **Fur: Length Variation, Randomize, Comb, Density — approximations; growth on the first mesh; Comb / Density by shader, Hair Material textures, Feathers not done.** Status: approximation / not implemented.
- **Hair: loss of color with Hair Material on the parent (agent MCP measurement, build 222756).** Cause found: inheritance of the parent's material. Status: fixed in source, not built.
- **Hair: disabled Hair was rendered (user observation, build 222756).** Latest record: fixed in source, not built.
- **Hair Material: Percent does not equal Cinema's random selection; Selection requires a Hair Selection tag; Clump and Shader assignments are skipped; thickness shader, variation, back color, lighting and specular are not read.** Status: approximation / not implemented.
- **Hair Cloning without Set Roots: clones take root UV (0,0).** Cause found; fix in source, not built. Display → Hair Polygons does not create geometry in the cache.
- **Hair and Curves: motion blur not implemented; limits 4 194 304 strands, 16 777 216 keys, 512 MiB.** Status: not implemented. Reference: ROADMAP G3 / R8.
- **Principled Hair in Huang mode with Aspect Ratio not 1.** May require a vertex normal, which curves do not have. Status: risk, not verified.
- **Particles: particle color, fisheye and Hair tag effects do not work (user observation, 2026-11-27).** Status: open.
- **Particles: Custom Objects and typed User Data not implemented.** Status: not implemented.
- **Cloner: Flat on a nested Cloner — UnresolvedAxis magenta (user observation, 2026-12-01).** Status: open; Flat behavior on Cloner is being clarified.

## Render, AOV, saving, Team Render

- **Final render stalls at 0% after a scene change (agent runs via MCP, 2026-12-06, build 2026.12.06-1628).** `start_render` with the Cyclex render data: capture completes (`render.capture frame=0 capture_ms=16`), then no progress for 30–65 s while the worker uses ~0.3 core; stop + restart usually finishes in ~1 s with the correct image, once it stalled three times in a row (IES light, after changing the IES profile and Multiplier). Earlier agent runs saw the same with Area lights. RS renders of the same scene are not affected.
  Cause (worker traces and fault reports of five stalled runs, 2026-12-06): the scene held a hidden RS Portal and no Dome. The plugin sent the portal (strength 0, Portal flag kept); Cycles samples a portal through the World background light, which does not exist without a Dome, and the OptiX kernel faults at sample 1 ("Illegal address in CUDA queue copy_from_device (integrator_shade_background …)"). The worker then blocked in the Session destructor on the faulted context, so `done` was never published and the client never got the error: a silent stall until Stop. Fixed in build 2026.12.06-1919 (agent run 2026-12-06: the same scene renders in 1.4 s, no device fault): (1) the worker drops a portal that has no lit Dome or is disabled (dark light, warning "Portal ignored"); (2) after a device fault the worker abandons the Session instead of destroying it, so the error reaches the client.
- **Magenta on Downtown Office (agent check 2026-12-06, build 2026.12.06-1919).** Not broken textures: deliberate placeholders (`worker.binding … status=ParametersPending`) for Material Tags with Tile off + Flat projection (Picture ×3, Control Panel, Mini PC Button: decals over a lower tag), Seamless on (Office Desk 03 doors) and Side Back (Magazine - Thin). Needs tag layering, TODO M15. Layering prepared in source (M15), not built.
- **Final render of a large scene failed after ~2 min of scene preparation (agent check 2026-12-06, Downtown Office, build 2026.12.06-1919).** "Final worker failed, result=7": the worker was building BVH for mesh 1016/1079 and sent nothing for 120 s, the client silence timeout. Fixed in source, not built: while a revision has no frame yet the worker sends a "Worker busy: <stage>" Info diagnostic every 10 s (diagnostic kind Progress), which resets the timeout and shows the stage in the journal.
- **IPR stop/restart during a long BVH build reports TransportFailed (agent check 2026-12-06).** Cycles cannot interrupt a BVH build; after the 2 s cancel window the client ends the worker and the journal shows an Error although nothing is lost. Open: report it as Info when the worker was cancelled mid-preparation.
- **Stale RS IES profile dropped the whole light (agent runs via MCP, 2026-12-06, build 2026.12.06-1919).** An RS light switched from IES to Dome kept its IES profile parameter; the reader rejected the Dome ("IES profile requires a Point or Spot emitter") and the scene rendered without World light. The source renderer ignores the profile on non-IES types. Fixed in source, not built: the native IES value is read only from the RS IES type.
- **RS Portal brightness (agent measurement, 2026-12-06).** An RS portal adds light (≈ the Dome's own contribution through the window per unit Multiplier); a Cycles portal only guides sampling, so Cyclex is ~2× darker than RS with a portal and equal without one. Orientation matches (+Z into the room). See RS_TO_CYCLES_CALIBRATION.md.
  Emulated in source, not built: by default a portal also emits the World seen through it × Multiplier (a second area light in the window, hidden from the camera); Cyclex Light tag → Sampling Override → Portal Behaviour chooses "Adds World light (native portal)" (default) or "Guides sampling only (Cycles portal)". Built 2026.12.06-1919, installed, agent-measured 2026-12-06 in the calibration room: Multiplier 1 floor/far wall 0.0969/0.0636 vs RS 0.0957/0.0640, Multiplier 2 0.1457/0.0970 vs 0.1446/0.0964 (within 1.5%); "Guides sampling only" 0.0486/0.0323 = Dome only, as intended.
- **RS IES 3.81× too bright (agent measurement, 2026-12-06).** One profile; distribution matches, scale does not. Needs a second profile before a correction. See RS_TO_CYCLES_CALIBRATION.md.

- **AOV: file `Funny_aov_1.0001` instead of the name from the field (user observation, 2026-11-10).** Fix in source (MultipassBitmap::SetName); render acceptance of the previous version did not pass. Status: fix not accepted; real suffix / channel names not confirmed.
- **AOV in IPR: only connected passes are shown (source, build 002932).** Per-pass Z Near/Far from Save Here are not applied; every progressive update copies all planes. Status: fix installed per build, not verified in IPR.
- **AOV Multi-Pass: requires Post Effects in the Cinema list; Team Render refuses; File is written after the final render.** Status: not accepted. Reference: R6.
- **AOV: Multi-Part EXR, Auto-Crop, Compression / Storage, AOV Manager, Batch Only and the remaining passes are not done.** Status: not implemented. Reference: R6.
- **Save Here EXR: no tone mapping (user observation, 2026-11-11).** Cause not established; displayProfile fix in source, not verified. Status: open.
- **Save Here: IPR is darker than the file and PV (user observation, 2026-11-19).** Suspicion: IPR by default takes the Redshift OCIO config, while the project is ACES 2.0. Default Look = Document in source, not built. Status: cause not established.
- **Save Here EXR without chromaticities (user observation, 2026-11-19).** EXR tag installed; not checked by the agent, and the subfolder path was also not checked by the agent. Status: fix installed, not accepted.
- **Alpha: native alpha association, Straight Alpha, PNG16 and EXR not confirmed.** Reference: I2 (gate).
- **Save Here: Region, NET, post layers and dithering not connected.** Reference: R5. Status: not implemented.
- **Final frame in IPR: view transform is baked in; double transform not verified.** Status: fixed in source, not built.
- **Team Render: verification on two machines not accepted.** Status: open.
- **Scene Converter: Undo / Redo, copying RenderData branches and RS mappings require host acceptance.** Status: open.

## Platforms and delivery

- **The `macos` branch lags behind the main line in verification.** About 60 main-line commits after 2026-11-10 (nodes, V2 volumes, Hair/Fur, motion blur, AOV/Light Groups, instances, IPR/VP1) were never compiled or run on a Mac. Status: open, TODO RP4; groups are listed in TODO "macOS: lag behind the main line".
- **Plugin and worker are delivered only as a pair.** New fields and levels (CurveDesc=2, MaterialNodes, VolumeDesc=1, Curves limits) are rejected by an old worker. Status: delivery limitation.
- **The old manual_build.ps1 did not install the Cycles kernels** (after rebuilding, kernel_sm_89 cubins were copied by hand, 2026-11-12). The new `scripts/build.ps1` builds the `install` target, so the kernels must reach `build/cycles-install` and the package. Status: not verified (RP0).
- **openvdb.dll must sit next to cyclex_worker.exe.** Without it Volume does not work; `scripts/build.ps1` places it into `worker\`. Status: delivery limitation.
- **Agent MCP checks ran in C4D 2026.4 and 2027.0; user acceptance is on the user's versions.** No confirmation on all target versions (2026.3 / 2027). Status: open.
- **macOS: Viewport IPR and the editor probe are registered on macOS since 2026-12-15 (source; not built or verified on a Mac yet).** Check: menu entries, image position and size on Retina displays (points vs pixels in the safe frame), Metal `DrawTexture` with float bitmaps. Status: not verified.
- **macOS: PV color is wrong (user observation, 2026-11-06).** Matching the Redshift config (2026-11-07) is a workaround; the common cause is not established. Status: cause not found.
- **macOS: material balls with OptiX in Shaderball.c4d did not render.** Fix in source (switch to Metal), not built.
- **macOS: worker without OpenVDB and OpenSubdiv.** Status: not implemented on Mac.
- **macOS: first compilation of Metal kernels takes about 90 s (user observation, 2026-11-06).** Status: observation.
- **macOS: Surface ← color (Emission) and Solo not checked in Cinema.** Status: open.
- **Windows: CPU and OptiX; Metal and OIDN only on macOS.** Device 2 on the Windows worker gives an explicit refusal. Status: limitation.

## Accepted limitations

Limitations accepted by the user; they are not defects to be fixed in the current queue.

- **RS-only black viewport with Cyclex selected.** Accepted by the user (AGENTS.md). Do not bring Bridge V1 / V1a back into active work without a new assignment.
- **SP1, Live IPR latency.** Observe→queued p95 about 100 ms (target <50 ms), frame→commit p95 about 176 ms (target <150 ms). Branch closed by user decision (2026-11-12); the user considered a comparison with U-Render unnecessary.
- **Velocity / motion blur for volumes deferred by user decision.** Status: accepted as deferred.
