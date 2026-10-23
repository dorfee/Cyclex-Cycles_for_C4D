# ADR 0008: mapped scene snapshots

Status: implemented, standalone validated; host verification pending. 2026-10-23.

The prototype capped both geometry counts at 1M, estimated every polygon as two
triangles, and put all scene bytes in a 16 MiB START_RENDER payload. Imported assets
cross these bounds even though Cycles supports their geometry.

Keep protocol v1 control header and its 16 MiB payload bound. Negotiate feature
`1 << 8` in HELLO/ACK for mapped snapshots and expanded geometry counts. The C++
client uses mapping when full START_RENDER exceeds 16 MiB or either count exceeds
1M. Small snapshots preserve existing inline encoding and old-worker compatibility.
The scene schemas 1..5 and their per-schema feature checks remain unchanged.

START_RENDER keeps its 24-byte revision/dimensions/samples/device prefix. Mapped
variant then contains three little-endian u32 fields: marker 0 (not a scene schema),
snapshot byte size, ASCII name byte count; followed by that exact non-NUL-terminated
name. Prefix Local\cinecycles-scene-, numeric/hyphen suffix, 24..127 bytes; descriptor
length must match. Snapshot size is at least 156 bytes and at most 256 MiB, actual schema 1..5. All bounds and
names are checked before OpenFileMapping(FILE_MAP_READ). Missing/short mappings are
errors, not allocations from arbitrary lengths. Decoder checks 64-bit geometry,
light, material and shading extents against the bounded span before allocating.
No pointers or SDK/Cycles objects cross the process boundary.

Client creates a pagefile-backed mapping with collision rejection. It copies in
4 MiB chunks with cancellation/deadline checks, unmaps its writable view before
sending the descriptor, retains the mapping handle until Run returns. Worker maps
read-only during decoding and releases the view/handle before launching Cycles;
the decoded snapshot owns all data used by the render thread. Existing process/job,
pipe cleanup, frame mapping, frame ACK and Stop paths remain. Host or worker failure
closes scoped handles. This is same-user cooperative IPC, not an adversarial process
security boundary. No persistent mapping/files or global namespace objects.

Shared scene_limits.h contains SDK-neutral constants. The snapshot byte budget is
256 MiB; control payload stays 16 MiB. Counts are bounded by validated byte extents,
well below Cycles signed indices. Export checks actual triangle counts and emits a
budget diagnostic with geometry sizes instead of silently dropping whole objects.
Zero-area triangles alone are discarded by the .04 normal fix.

Reuse: the project's existing Win32 mapping/RAII transport (used for frames), SDK
Phong evaluation, LuxC4D hierarchy and Blender/Cycles corner-normal adapter. New
code is only protocol/host glue. No vendor source was changed.

Checks: 1,065,800-triangle schema5 real CPU frame over mapped IPC (66,097,380 bytes),
cancel after progressive frame, old-worker feature refusal, inline schema5 frame,
7 malformed/missing descriptor cases, shared unit checks >1M counts and truncation.
Host UI and user assets await manual check. Geometry instancing/deltas and persistent
sessions remain separate pending work; no general performance improvement claimed.
