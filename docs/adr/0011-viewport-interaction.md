# 0011 — Keep Cinema viewport input ahead of IPR work

Status: .10 built and installed for user host review; host behavior unverified.

The .09 host report is that dragging the mouse freezes Cinema's own viewport;
IPR then spends time on the update after release. Code inspection found a
specific synchronous path: PreviewDialog::CoreMessage called Timer directly on
EVMSG_ASYNCEDITORMOVE / EVMSG_CHANGE / EVMSG_UPDATEBASEDRAW. Timer can invoke
Begin (GetClone, Hierarchy::Run or a full snapshot copy) and Publish (bitmap
color conversion). Thus those operations could run inside the editor's input
notification, before Cinema finishes processing the drag.

CoreMessage now records only the latest native editor-move time. The existing
16 ms dialog timer polls document dirtiness; it defers Begin and Publish while
any mouse button is held and for 180 ms after a native editor-move event so
they do not run during a continuous drag. Worker
launch uses BELOW_NORMAL_PRIORITY_CLASS for progressive renders, preserving
CPU scheduling priority for Cinema input and drawing. Offline renders retain
normal process priority. The worker and its Cycles Session are otherwise
unchanged. This deliberately trades some IPR freshness during a drag for an
interactive Cinema viewport. The final edit is captured once events quiet.

This does not solve all latency: .09 still serializes and sends a full scene
snapshot; unsupported generators still require main-thread clone/evaluation.
Compact host-to-worker deltas are the next architectural step. It also cannot
guarantee that C4D's modal tools deliver timer events while the mouse is down.
Measure the effect in host before calling it responsive.

Reference review:

- RhinoCycles, pinned local E:/VIBECODE/RhinoCycles, commit
  454a5b30fa78effff33c44e0ba0464074ff71a20, Apache-2.0.
  RenderEngines/ViewportRenderEngine.cs: its render loop checks queued changes,
  synchronizes and resets the persistent Session. Database/ChangeDatabase.cs
  splits camera/light/shader/object changes and BVH-relevant mesh changes.
  Database/ObjectDatabase.cs uses concurrent queues/dictionaries for changes.
  This is a design reference only; Rhino's ChangeQueue is a host API that C4D
  does not provide. No source copied.
- CyclesForMaya, commit b6b86fb605d941185420203b570faf934cb595f1,
  MIT. Its Python driver writes scene XML/geometry, launches an external process
  and displays the result in Maya. No live IPR synchronization to reuse for this
  problem. No source copied.
- FunRay review in ../FUNRAY_REFERENCE.md: native dirty counters and quick
  cancellation, but per-sample work and shutdown limitations. Its approach is
  not a substitute for this C4D callback fix.

Validation: SDK2026.3 Release plugin compiled; shared native tests 3/3 passed.
Next, user performs C4D 2027 drag tests with IPR on/off,
same scene and device, capturing video or timings plus before/after frames.
Specifically test camera and object drag, material edit, Stop, scene close, and
generator fallback. Show all visual test outputs in chat. The earlier .09
installed plugin and worker are saved in build/backups/before-build-2026.10.23.10-20261023.

## .11 source candidate (2026-10-24; not built or installed)

User host feedback on .10 confirmed that waiting for mouse release itself causes
the observed lag. The dialog no longer gates capture or frame publication on a
held button. Camera motion is observed from a hidden SceneHookData::Draw, using
the active BaseDraw's scene/editor camera matrix. The hook stores plain values
in a locked probe and does no export, UI drawing, logging or worker calls.
CoreMessage still records notification times without doing capture.

The main-thread timer reads the probe, coalesces changes at an 80 ms maximum
capture rate, and logs timestamps/counts for Draw, camera changes,
CoreMessage, timer, capture, first frame and samples after interaction. An
existing cached scene can refresh while the mouse is down. If its dirty checks
invalidate the cache, full scene clone/export is deferred until mouse release
to protect editor input. This is a source candidate: the hook frequency and
timer behavior during C4D 2027's modal drag must be measured in host. If the
timer is suppressed, observation alone cannot send revisions or refresh the
GeUserArea; a future compact transport update and display path independent of
the dialog timer are required. Do not report true live-drag behavior yet.
Code review before compilation found that the current worker protocol still
accepts complete snapshots only and the scene bridge bakes object matrices
into a single mesh. The .11 probe is **not ready to build as a responsiveness
fix**; see 0012-direct-ipr-updates.md for the required transport, object and
display changes.
