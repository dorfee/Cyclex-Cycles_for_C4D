# Preview panel host checks — NOT RUN

Run only after explicit approval to update our plugin and an agreed host session. Build/unit/native-worker results do not satisfy this checklist.

- Verify actual loaded new DLL path and SHA. Open Cinecycles Status without rendering; check panel controls and C4D responsiveness.
- Dock/undock/resize; aspect ratio preserved. RestoreLayout should reopen without auto-rendering or modifying documents.
- Use a separate saved fixture: perspective camera, one diffuse mesh, one Omni. CPU, 160 pixels wide, 8 samples. Verify nonblack, nonconstant frame and unchanged editor document/renderer.
- Compare worker capture with panel orientation/camera/light/color. Check Basic and OCIO separately; a matching raw buffer is not a color-appearance pass.
- Stop an expensive render; UI stays responsive, owned worker disappears, subsequent render succeeds.
- Close panel during render; no stale job, callback, clone or UI reference. Reopen and rerender.
- Switch/close editor document during a running render: snapshot completes without retaining original document pointers. User scene edits must not be discarded.
- Exercise missing worker and unsupported material/camera/light errors without crashes or silent Standard/CPU fallback.
- Verify app exit cancellation separately; no automatic app restart or crash recovery. Stop on host crash and preserve report without changing Cinema files.


## .30 regression matrix — prepared, not executed

User performs visual checks. Any automated/host/unit launch needs separate approval.

1. Start .30 IPR, create a new document, return, then close the source document.
   Stop is asynchronous; Start/Reload recover, status says document changed, no old frame is accepted.
2. Switch while starting, applying deltas, converting the last frame, validating and waiting for Reload.
   Repeat Stop, close Preview before/after transport join, reopen and explicitly Start.
3. Fail initial camera capture and worker startup; terminate a worker manually during rendering if approved.
   No permanent disabled controls. The message names capture reason or cleanup stage; no forced resource free.
4. Create B and C from Material Manager Create. Native Cinecycles Add adds C to the selected material,
   not a second card. Repeat Add, Undo/Redo, save/reopen and add the space while IPR is running.
5. Start without any camera object using editor Perspective. Test two Render Views, explicit scene camera,
   Stage mode, portrait/landscape resolutions and camera-only navigation. Camera rejection names values.
6. Cloner modes Instance, Render Instance, Multi-Instance × Omni, Area Rectangle, Area Disc.
   Test count 0/1/4, transform effectors, moved Cloner/parent, scaled/rotated light, Null group with two lights,
   brightness/color/shape changes, hide/disable/delete and count re-expansion without growing historical IDs.
7. Multiple source hierarchies: verify evaluated reference availability. If unavailable,
   require explicit diagnostic; no modulo/normalized MODATA_CLONE guessing. Blend/time/color are separate.
8. Old and new Symmetry: inspect emitted light count, native cache availability, area normal and mirror.
   An absent light cache must report reflection-adapter TODO, not a false support claim.
9. Validate Scene State after light deltas; IDs and values equal a fresh capture. No mesh vertex/normal changes
   on light-only edits, no full reload or new revision for unchanged Draw. Regression-check .29 signed Tiles.
10. Tile Off and foreign materials remain explicit placeholders until their separate adapters are implemented.

Expected new CSV names: document_switch, stop_requested, transport_finished,
preparation_finished, cleanup_finished, controls_ready.

## .31 additions — prepared, NOT RUN

- Reproduce camera navigation/switching after Start in the crash .30 scene.
  Startup markers 59–62 occur only on Start/Reload, not on navigation.
- Repeat native Add with an existing B surface and an existing C surface; preserve
  graph nodes, material card, names and assignments. Verify Undo/Redo separately.
- An unsupported scene/Stage camera produces exact type/name/source and available
  controls. It must not call native CameraObject getters or select another camera silently.
- Active View fallback label and camera generation must identify the resolved view.
- Late-start failure after transport publication retains ThreadRef and scene until
  asynchronous completion; no early resource release or permanent busy.
- Natural transport completion while converting the final image must show that
  image before cleanup; SDK cancellation of preparation must release controls and
  report failure instead of waiting forever or claiming Snapshot ready.
