# Social_v7cy .42 — invalid object transform / source guard .43

2026-10-30, Europe/Minsk. User authorized read-only MCP inspection after epoch9
worker.error. No build/install/render/test/scene evaluation was authorized or run
in this pass. Installed binaries remain .42.

## Proven

- Epoch9 material LENS_IMG now uses per-input constant fallback; RS Standard JPG
  reference is marked connected. These reader states do not prove pixel decoding.
- Identity handshake succeeds with worker 2026.10.30.worker-materials-flat-l0,
  capabilities 0x07fef7ff. The pipeline reaches initial snapshot/start send.
- Worker rejects `kind=1 id=359 field=1`: Object matrix. Printed basis is all
  zero to six decimals, offset=(-.031049,-.041561,-.204825). The field fails
  shared ValidScalar's finite Float32/determinant contract (abs(det)>1e-12).
  An actual source scale of zero versus very small nonzero coefficients cannot
  be distinguished from that six-decimal text alone.
- Feedback JSONL repeats the same error in epochs8 and9. The error has entity0
  and no source path, so it does not identify a C4D object by name.
- CSV epoch9: capture begins, snapshot_ready, full_snapshot_queued and
  start_render_send; no first frame; transport/preparation/cleanup/controls finish.
  This is distinct from the prior asset-scheme capture failure.

## MCP read, exact limits

C4D2027 session421ab821e54b, active Social_v7cy.c4d, frame89. Read source objects
and already available generator/deformer caches, without ExecutePasses/render or
editing time. Second traversal visited198 nodes using composed cache matrices;
none failed the determinant threshold. No matrix matched the logged position
within0.1 C4D numeric units. Closest source cursor was ~2.30 units away. A first
traversal used wrapper repr for deduplication (163 nodes); that count is not a
complete scene inventory. No exact C4D identity for renderer entity359 was proven.
The render-time clone/cache, animation time, and exporter composition remain
possible sources. Do not claim a named object, scale0 or fixed source-cache bug
without the next snapshot's entity/path/frame evidence.

## Source changes prepared

- Plugin candidate2026.10.30.43-transform-tolerance, compatible with .42 worker.
- Before SurfaceNode inverse matrices, binding/geometry capture and every motion
  matrix publication, serialize exactly the receiver Float32 values and call
  the same shared ValidScalar contract. Worker validation is unchanged.
- Retire just an invalid evaluated polygon surface with the existing Object
  tombstone; do not send its invalid transform, substitute an identity matrix,
  change an authored scale, or abort the other objects/materials/camera.
- Invalidate the surface's ready geometry/UV/assignment/metadata flags. Existing
  schema discards Mesh payload on tombstones, so valid reappearance recaptures
  full state with the stable surface/binding identities. Ordinary valid transform
  motion continues through matrix-only deltas; retirement/reappearance needs the
  object rebuild. Motion traversal keeps the original stale-cache identity guard.
- Feedback object.transform includes entity, object hierarchy, evaluated cache
  path, frame and all12 serialized values; recovery is marked when the transform
  becomes valid. No scene reads/publication in Draw; no new shader/backend.
- Replace the misleading `image resource ready` text with `image resource
  resolution completed`: a completed wait may have used constant fallback.
  The existing aggregate material.capture severity is not refactored in this slice.

## Validation status / acceptance pending

Read shared scene_delta_wire.h / scene_delta_model.h tombstone and validation
contract, existing SurfaceNode and source diffs. No test/build/host PASS claimed.
User acceptance after a separately authorized plugin build/install: initial
capture containing a zero/tiny/nonfinite evaluated transform; rest of scene
renders; exact offending path/frame appears; valid->invalid->valid object
retires/reappears with complete metadata; mirrored valid transforms remain;
ordinary camera/matrix motion avoids unchanged geometry; Validate Scene State
matches independent capture. Invalid camera/protocol/memory failures stay fatal.
Exact root cause of the .42 matrix359 still requires captured source evidence.

Evidence: C:/Users/Feodor/AppData/Local/Temp/Cinecycles-IPR-49988-26557812.csv
and Cinecycles-Feedback-49988-23834234.jsonl; staging baseline/diff
E:/Documents/ChatGPT/EXE/work/transform43. No source scene or installed file changed.
