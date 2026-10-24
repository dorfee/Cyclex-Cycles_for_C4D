# 0013 — Camera-only revisions and in-drag presentation

Status: rejected by host testing, superseded by PLAN-15. Historical .14 design.
Active source is restored to .13 plus the bounded PLAN-15 foundation changes.
Do not treat the camera guard/full-export fallback described below as current.
Installed .14 binaries were replaced by .15-foundation DLL plus preserved .13 worker
on 2026-10-25 after explicit authorization; see PLAN-15-CHECKPOINT-1.md.

Backed up source plus installed Cinecycles resources/worker before edits under
build/backups/before-direct-camera-ipr-20261024-221542. The user's local gate-fix
baseline is preserved in that archive. Do not change the Cinema installation.

Protocol v1 gains optional feature 2048 and UpdateCamera=12, exactly 96 bytes.
Offsets are defined in shared/camera_update.h: common render prefix (revision,
width/height/samples/device), base full-scene revision at 24, payload version=1
at 32, flags at 36, 3x4 Float32 matrix at 40, FOV at 88, projection at 92.
Flags: 1 interactive, 2 move the exporter's synthetic camera-following light.
The latter preserves the existing no-native-light fallback; authored lights
are never translated by a normal camera update. Values, flags, dimensions,
base/revision and unchanged device/full settings are checked before use.

Reuse the existing serial cancel/drain/ACK barrier. Host keeps one pending full
payload and one fixed-size latest camera slot under the existing lock, with
one arbiter: pending full scenes go first; obsolete camera bases are discarded.
The transport owns revision activation and independently coalesces cameras and
sends a full-resolution settle after motion stops. Its event/timeout loop does
not need Timer or CoreMessage. No unbounded queue or extra transport is added.
Old workers negotiate no feature 2048 and retain the full-snapshot fallback.

UpdateCamera is sent only after the preceding render has stopped and its frame
has been ACKed by the transport (which copies independently of main-thread UI).
The worker control loop never touches Cycles nodes: the next render thread
applies SyncCamera to the retained Session/SceneState after the previous thread
has joined. This deliberately reuses the established ownership barrier rather
than introducing concurrent writes to scene->camera. A stalled pipe still has
the existing cancellation/deadline cleanup. Frame mappings remain valid until
their exact revision/sequence ACK; supersession never frees a live view.

New observations replace the pending camera; they do not instantly invalidate
an applied revision's first image. The wanted/display revision advances when
transport activates the replacement. Reset backpressure is bounded by transport
frame progress/time, not bitmap conversion (_hasFrame). Once activated, older
conversions cannot commit. A retained last bitmap may remain visible meanwhile.

Main-thread Draw observes the selected render camera and a bounded non-camera
dirty signature (no polygon export). Unknown camera dependencies/expressions,
view/document/time/settings/geometry/light/material changes use the full path,
which waits until mouse interaction stops. Interaction commands use a smaller
buffer; their actual dimensions follow each frame into the host pixel mailbox.
After a quiet interval, transport sends the same camera at requested resolution.

Both Timer and selected main-thread Draw pump a short, reentrancy-protected
presentation slice. QueryPerformanceCounter measures its budget. No C4D bitmap,
color or document API is called by the transport. Reuse native Cycles camera,
reset/start/scene caching and the pinned Blender view_draw separation; no new
renderer, BSDF, viewport toolkit or upstream modification.

Before release: codec/invalid-value tests, native old-feature fallback, repeated
camera supersession, ACK/cancel/Stop, resize/full-scene after cameras, persistent
regressions, and user-visible in-drag intermediate frame evidence. Ask the user
before builds/tests and before replacing installed files.
