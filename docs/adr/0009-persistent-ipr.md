# 0009 — Persistent IPR with acknowledged scene revisions

Status: source candidate 2026.10.23.08; NOT built, tested or installed.

## Decision

Keep a single named-pipe connection/process for Live IPR. Negotiate feature bit
`1 << 10` together with progressive output and all existing snapshot features.
An older worker is refused before START_RENDER. Offline rendering remains one-shot.

Reuse the pinned Cycles Session and its device/scene. The render-control thread
owns all Cycles mutations; no host/UI thread waits for scene synchronization.
Unlike Blender's in-process mutex synchronization, this bridge serializes revisions
at a joined render boundary. Session::reset/start schedules the next revision.
Persistent mode uses background=false/headless=false, the stock interactive
RenderScheduler, with resolution-divider disabled to preserve full-frame IPC.
OutputDriver's final tile marks completion. Progress cancellation plus the native
pause notification wakes the interactive wait-for-work loop; Session::wait parks
it before a subsequent reset. Do not call device cancellation for a scene edit.

Camera/light changes retain geometry. Unchanged material graphs stay in place;
changed graphs reuse their Shader object. Mesh edits reuse Mesh/Object, preserve
corner normals and use Cycles tag_update(rebuild=false) when topology/vertex count
are unchanged. A changed material count or light count/type recreates Session as
a conservative fallback; process stays alive. No unbounded accumulation of orphan
shaders. Native C4D objects are still merged into the existing world-space mesh.

## Transport and ownership

- START_RENDER may repeat only after the previous terminal response and all frame
  ACKs; revision increases strictly. Frame sequence increases across the connection.
- Persistent clients ACK final frames too. A Cancel racing a terminal response is
  ignored for that completed revision. Error code 9 is a cancellation terminal,
  accepted by the client only after it requested replacement.
- The client drains and ACKs old frames before starting a newer revision. Mapping
  storage stays immutable until ACK. Mapped snapshots retain their handle until
  the revision is finished; payload pointers stay valid until Next succeeds again.
- Main-thread capture swaps an owned byte array into a single-slot mailbox. The
  transport thread owns the consumed array. No SDK pointers cross threads or IPC.
- Frames carry revision checks before/after the private copy. Late pixels cannot
  overwrite a newer requested revision or a resized image. Display conversion
  remains sliced, on the main thread.
- The dialog keeps the last completed bitmap. It waits for a displayed first
  frame before submitting the next captured revision, avoiding sample starvation.
  Edits meanwhile coalesce into the latest document state rather than a queue.
- Idle IPR has no fixed 120-second session timeout. Active render/transfer deadlines
  remain. Stop/close cancels the transport; disconnect releases the owned worker
  job with the existing bounded cleanup. No other process is terminated.

## Host notifications and limits

Reuse Maxon asynctest CoreMessage/CheckCoreMessage with public EVMSG_ASYNCEDITORMOVE,
EVMSG_CHANGE and EVMSG_UPDATEBASEDRAW, plus a 16ms timer. Capture only when
GeIsMainThreadAndNoDrawThread is true, with reentry guards. Dirty checks include
the editor/render camera. Poll at 50ms; coalesce for 50ms quiet or 100ms maximum
since first edit, subject to first-frame backpressure.

These notifications are an integration path, not proof of delivery inside every
C4D modal drag. Full document clone/evaluation/export still runs on the main thread
and can dominate large scenes. Per-object transform/camera-only IPC, capture caching,
dynamic preview resolution and GPU DisplayDriver sharing remain later work.
Do not claim Blender-level FPS or host responsiveness until measured in C4D.

## Pending validation (requires user's build/test permission)

Focused native client mode --persistent: successive revisions, cancellation,
resize, Stop and handle lifetime; --persistent-unsupported against .07.
test_persistent_ipr.py: one Session across completed/cancelled/changed revisions,
final ACK, resize and idle Stop; compare the edited image to a fresh offline render.
Run CPU first, then OptiX for device lifetime. User tests modal dragging, Stop,
scene switch/close and unchanged Clay/Phong/Area/material rendering in C4D 2027.

References: pinned Blender intern/cycles/blender/session.cpp::synchronize/view_draw;
Cycles session/session.cpp, integrator/render_scheduler.cpp, scene/mesh.cpp;
SDK2026.3 c4d_general.h, ge_prepass.h and example.main/source/gui/asynctest.cpp.
