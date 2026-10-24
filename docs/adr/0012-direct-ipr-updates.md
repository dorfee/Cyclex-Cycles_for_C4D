# 0012 — Direct IPR updates during viewport drag

Status: user's baseline local-20261024-174648-239 installed and traced on
2026-10-24. Main-thread Draw requests reach the panel during camera drag, but
fresh bitmap commits still depend on Timer and stop during the measured camera
motion. Direct camera transport remains unimplemented. Latest evidence and
the remaining UI backpressure are in ../IPR_BASELINE_20261024_71728.md.

## Verified bottlenecks in the current bridge

- Installed .13 `PreviewEditorProbe::Draw` logs callbacks and requests a panel
  redraw. It does not read/publish a camera snapshot. `PreviewDialog::Timer`
  observes dirty state, calls `Begin`, and transport `Next` only accepts a
  complete snapshot from `_queued`. A modal tool that suppresses dialog timer
  callbacks still suppresses worker updates. The hook is diagnostic today.
- `_restart` is retained after a throttled or deferred capture, so the current
  timer path normally has a trailing update *when the timer resumes*. It has
  no independent trailing handoff during a modal drag.
- `scene_export.cpp` combines all exported objects into one mesh with vertices
  transformed to world coordinates. The snapshot's one `transform` is identity.
  `RefreshPreviewSnapshot` rewrites the affected vertex ranges and corner
  normals. The worker compares the full vertex and shading arrays and calls
  `Mesh::tag_update`; `Object::set_tfm` is therefore not the live object-move
  path. A matrix-only update for arbitrary objects would currently be wrong.
- .13 redraw requests filter to the Render BaseDraw, main thread and held
  mouse, then throttle to 100 ms. The newly prepared observation code compares
  the exported camera values at most once per 16 ms and
  traces a distinct camera generation; it still sends no render revisions.
- The worker publishes float frames, but `Publish` converts them into
  `BaseBitmap` rows and calls `GeUserArea::Redraw` from the dialog timer. The
  SceneHook Draw callback paints a Cinema viewport, not the separate IPR
  `GeUserArea`; it cannot directly blit into that panel. The .13 trace proves
  actual panel DrawMsg callbacks do run after main-thread Redraw requests.
  However, `Publish` is still explicitly gated by `!editorMoving` in Timer,
  so those in-drag paints reuse the last committed bitmap.

## Implementation sequence

1. Add a fixed-size, latest-wins value mailbox for camera updates. Draw copies
   only the selected editor/scene camera's matrix and monotonic generation into
   it, then signals a Windows event. No C4D pointers, allocations, logging or
   scene traversal cross into the transport thread. The transport thread
   waits on that event with its own timeout so a final, trailing generation is
   sent even without another Draw/Timer call. It consumes the latest generation
   and sends a compact protocol packet to the
   existing Cycles worker. Keep the current full-snapshot route for
   geometry/material changes and offline rendering. Track the exact BaseDraw
   bound to the IPR: a scene camera and each viewport's editor camera have
   different identities. Rebind when the user switches the render view.
2. Give the worker a camera-update command that changes its retained Snapshot
   and Cycles camera, tags it updated, resets the existing Session at a small
   interaction resolution, and unpauses. Revision and acknowledgement numbers
   must be monotonic. The host transport may coalesce requests every 30–100 ms
   but must always send the last generation after motion stops. Never require
   a new dialog timer tick to send that final state. A new change can replace a
   queued one only after at least one low-resolution sample or a bounded
   minimum interval; it cannot cancel the first sample forever. Once motion
   settles, send the last camera again at full resolution and let that revision
   converge to the requested sample count.
3. Introduce a per-object local-space geometry schema with stable object IDs,
   mesh ownership/ranges, material assignments and object transforms. In the
   worker retain one Cycles Object per ID; a `DIRTYFLAGS::MATRIX` update calls
   `Object::set_tfm` and `tag_update` without rewriting mesh positions. Point,
   topology, deformation and generator changes enter a separate full-evaluation
   branch. Preserve the existing Phong/corner-normal and mirrored-winding
   rules. Until this schema exists, object dragging is not a matrix-only path.
   This large change must not gate camera-only updates. If object dragging is
   needed sooner, an intermediate protocol may send only changed world-space
   vertex and corner-normal ranges to the retained worker mesh; measure this
   against the local-space redesign before choosing it.
4. Apply the same ID/value mailbox to light transforms after the camera path
   works. Keep light type, size and emission changes on the regular parameter
   path; topology/dependency changes trigger full recapture.
5. Retain the demonstrated main-thread Redraw path, and also advance bounded
   pixel conversion/publication while dragging. A new raw float frame does not
   replace the BaseBitmap by itself. Main-thread Draw can schedule one bounded
   publication slice with a reentrancy guard; all bitmap/color APIs stay on
   the main thread. Measure its cost before selecting the conversion budget.
   If a slice exceeds the UI budget, reduce interaction resolution first.
6. Instrument Draw, mailbox publish/consume, IPC send/ack, worker reset,
   progressive frame, UI redraw request and actual `GeUserArea::DrawMsg` with
   monotonic timestamps and revision IDs. Compare events while mouse is held.
   If the panel's paint messages stop during drag, an optional viewport overlay
   can use SceneHook Draw; the docked IPR panel needs a separate verified paint
   mechanism. Never invoke `GeUserArea::Redraw` or C4D bitmap APIs from the
   transport/Cycles worker thread.

The SDK 2026.3 declares `GeUserArea::Redraw(Bool threaded = false)` and states
that `threaded` must be true when the caller is not C4D's main thread. A
SceneHook Draw may be threaded or non-threaded, so a redraw request from it is
**not** part of the behavior-neutral diagnostic build. Test it separately
with `GeIsMainThread()` and the correct argument, and observe whether it causes
`DrawMsg` during drag. The SDK also exposes `maxon::ViewportRenderRef` through
the BaseDraw viewport path; its public plugin integration and suitability for
Cinecycles still need investigation before choosing it over an overlay.

## Acceptance before release

- With a held camera drag, at least one mailbox consume, worker reset and
  progressive frame precede mouse release; the final camera matrix is sent
  after motion stops without an extra scene edit.
- For the later object-transform slice: moving a supported polygon object
  produces no mesh position upload or `Mesh::tag_update`; geometry/deformer
  edits still produce a correct frame. This does not gate the camera slice.
- Repeated Draw callbacks at the same matrix produce one revision. Stop,
  document close and plugin shutdown cannot dereference stale host pointers.
- The IPR panel shows intermediate frames during drag, or the UI limit is
  explicitly reported and the feature remains experimental. Require at least
  two panel `DrawMsg` callbacks (or overlay draws) carrying newly committed
  frame sequence IDs for updated camera revisions between press and release;
  repeated paints of the old bitmap do not count. Measure
  Draw-to-visible-update latency against a stated target
  (initial target 150 ms for the lightweight camera path). Show all visual
  test frames to the user; request permission before any build or host test.

## Behavior-neutral timing build

The first diagnostic build keeps the .10 capture/defer/display decisions and
adds a bounded in-memory trace. Each `SceneHookData::Draw`, dialog timer tick,
native editor-move notification and actual panel `DrawMsg` records a monotonic
millisecond timestamp, thread ID and button state. `GetInputState` uses
`BFM_INPUT_DONTDEQUEUE` only on the C4D main thread; other Draw invocations
record Win32 button state and `sdk_buttons=-1`. The Draw hook logs all BaseDraw
identities plus whether each is the current Render View. Stop/close saves a
CSV in the OS temp folder. It does not call `Redraw` or submit new work.

## .12 host trace, 2026-10-24

Read `Cinecycles-IPR-106128-354343781.csv` directly. Kind legend is exact:
1 = SceneHook Draw, 2 = PreviewDialog Timer, 3 = PreviewArea DrawMsg, 4 =
EVMSG_ASYNCEDITORMOVE in CoreMessage. Over 100.047 seconds the trace contains
2095 Draw, 2713 Timer, 40 DrawMsg and 334 native editor-move calls. Of the
Draw calls, 555 (26.5%) occurred off the C4D main thread. All 2095 were for
the Render View in this test; it does not test viewport switching. Main-thread
Draw recorded the SDK mouse mask, while off-thread SDK state was -1.

Using changes in the Draw rows' Win32 button mask, the parser finds 14 held
segments totalling 9.56 seconds. There are zero DrawMsg calls within them;
only 12 Timer calls, while Draw keeps firing (often many calls per millisecond).
Different grouping of short releases yields fewer, longer drag periods, but
does not change the zero-DrawMsg result. Kind 4 is the main-thread C4D native
editor-move notification, usually about every 16 ms during movement; it only
updates `_lastEditorMove` in the current plugin and never captures a scene.

The direct mailbox path remains necessary for worker freshness, but the panel
paint path is an independent proven bottleneck. Do not infer that a faster
worker alone will produce visible in-drag frames.

## .13 redraw experiment, installed and measured

The next diagnostic DLL records kind 5 = panel `Redraw(false)` request, 6 =
complete scene payload queued, 7 = transport Next consumes queued payload,
8 = host receives a progressive frame, 9 = host progress callback (sample in
`detail`), 10/11 = IPC StartRender send start/done. The separate diagnostic
worker writes `Cinecycles-worker-<pid>.csv` in the OS temp directory with
`sync_begin`, `sync_done`, actual `session.reset`, `start` and frame milestones.
Both clocks use Windows `GetTickCount64`. There is no lightweight mailbox yet,
so no mailbox event is fabricated; kind 6 is explicitly a complete snapshot.

Only a main-thread Draw for the bound Render View can request panel redraw;
the request is limited to once per 100 ms while a button is held. Off-main
Draw performs no document/BaseDraw access at all and records `selected=-1`.
This is an experimental UI change, not a render-path fix. Compare kind 5 with
kind 3 in the next host trace; if requests happen but DrawMsg still does not,
use the viewport overlay/native viewport-render path rather than assuming the
GeUserArea can paint during modal navigation.

## .13 paired host/worker trace results

Read the supplied `Cinecycles-IPR-123064-355025312.csv` and the matching
`Cinecycles-worker-106228.csv` in the user's Temp folder. Their monotonic time
ranges and all 16 render revision IDs match. The host trace spans 82.172 s,
4800 rows, dropped=0. Exact callback counts (not inferred drag intervals):

| Kind | Meaning | All | Win32 button mask nonzero |
| --- | --- | ---: | ---: |
| 1 | View Draw | 1710 | 1540 |
| 2 | Dialog Timer | 2209 | 112 |
| 3 | Actual panel DrawMsg | 102 | 68 |
| 4 | EVMSG_ASYNCEDITORMOVE | 324 | 314 |
| 5 | Redraw(false) request from Draw | 66 | 66 |
| 6 | Complete snapshot queued, AFTER capture/export | 16 | 0 |
| 7 | Host transport Next consumes that snapshot | 15 | 0 |
| 8 | Host receives a float frame; not bitmap/display | 163 | 35 |
| 9 | Host sample-progress callback | 163 | 35 |
| 10 | Host begins START_RENDER send | 16 | 1 |
| 11 | Host completes START_RENDER send | 16 | 1 |

Of Draw callbacks, 165 were off-main. All actual panel paints were main-thread.
Button-held rows outside navigation also include UI clicks/other operations;
do not equate all 112 held Timer rows with the user's nine viewport drags.
Release edges are sampled, not exact input events. Matching each request to
the next DrawMsg gives 0/31/78 ms min/median/max; this establishes paint
delivery, not arrival of fresh pixels. Installed .13 does not record the
displayed bitmap's revision or sequence. Its `Publish` gate proves that new
float frames received during drag are not converted in that interval.

For revisions 2-16 (first launch excluded), matched-stage latency in ms:

| Interval | Min | Median | Max |
| --- | ---: | ---: | ---: |
| Complete queue -> transport Next | 47 | 125 | 188 |
| Next -> START_RENDER send begin | 78 | 93 | 156 |
| START_RENDER send begin -> send end | 0 | 0 | 0 |
| Send end -> worker sync_begin | 219 | 281 | 313 |
| Worker sync_begin -> sync_done | 31 | 47 | 235 |
| Worker reset marker -> first worker frame publication | 46 | 47 | 141 |
| Worker publication -> host frame received | 0 | 15 | 16 |
| Complete queue -> first host frame | 531 | 594 | 859 |

Zero means below GetTickCount64 resolution (roughly 16 ms here). Kind 10/11
are NOT Cycles reset/ack events. Worker `reset` is logged after the actual
Session::reset call. Send-to-sync includes worker receive, mapping, full
snapshot decode/validation, pass allocation, thread scheduling and device
setup; this trace cannot attribute those 219-313 ms to one of them. Similarly,
queue-to-Next includes cancellation/draining of the previous revision, not
just a mailbox copy. The observed first-frame latency after reset is short;
do not infer an intrinsic 0.5-0.9 s Cycles camera-render cost from queue times.

No fixed one-second timeout exists in Begin/Next. Timer requires `!editorMoving`
(mouse released AND 180 ms since last native editor-move), `_hasFrame`, and
80 ms since latest detected change OR 150 ms since the first pending change.
The 80/150/180 windows can overlap. Begin then captures/serializes synchronously
before kind 6. User's final timing line clone=16/export=640 proves a full
capture for that last revision (656 ms before payload queuing); it does not
measure every revision. These gates, timer starvation and export explain the
likely ~1 s delay; precise per-drag decomposition needs capture begin/end.
The initial `_hasFrame` gate can further extend the first interaction delay.

`SyncScene` compares all vertex/triangle/shading arrays even for a camera-only
full snapshot. It calls Mesh::tag_update only when they differ, so it is not
correct to claim every camera change rebuilds the mesh/BVH. A dedicated camera
command must bypass both full decode and full array comparisons. Reuse pinned
Blender session.cpp::view_draw's separate sync_view/reset and nonblocking scene
lock principle, using the already retained native Cycles Session.

## Additional trace source prepared after .13 (not built)

- CSV adds kind_name so numeric legends no longer have to be guessed.
- Main-thread Draw observes the actual Stage/Render View/editor camera through
  the existing LuxC4D-derived selection and wire conversion helpers. A changed
  matrix/FOV/projection, source camera or view advances camera_generation;
  camera_fingerprint identifies the 56-byte value state. This is independent
  of a render revision and does not claim to have sent that camera to worker.
- Kind 12 camera_observed, 13 capture_begin, 14 snapshot_ready (detail=1 when
  geometry-cache refresh succeeded, otherwise 0), 15 bitmap_commit,
  16/17 publish_slice_begin/end (detail=row index).
- Kind 3 now carries the actual bitmap revision and frame_sequence; kind 8
  records a transport receive sequence which follows pixels through commit.
- Kind 9 uses the actual transport revision, fixing .13's misleading use of
  `_wantedRevision` when an older in-flight frame reports progress. Existing
  clients' non-revision Progress callback remains supported.
- Worker adds start_received, decode_begin/done, render_thread_enter,
  reset_begin and mesh_uploaded/mesh_reused. Existing reset is the end marker.

This source work adds observability only. No new build/test is authorized yet;
installed .13 is unchanged. The next functional slice is steps 1-2 plus fresh
bitmap publication (step 5), followed by the user's approved visual test.

## User-built baseline after .13

The user subsequently built and installed local-20261024-174648-239 with the
global editorMoving/180 ms Timer gates removed. Host trace 71728 includes the
additional observation fields above. See ../IPR_BASELINE_20261024_71728.md:
camera motion still has no Timer or bitmap commits; _hasFrame prevents a new
capture until the previous bitmap is ready; received frame to bitmap is over
one second at the median. A camera-only command by itself will not solve that
presentation dependency. Use worker progress for bounded reset backpressure,
provide a Timer-independent main-thread publication path, and budget slices
with a high-resolution clock rather than GetTickCount64. The initial .13
findings above are historical and must not be mistaken for the current gates.
