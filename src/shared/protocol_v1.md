# Cyclex wire envelope v1

Actual encoding and permitted values — [protocol_v1.h](protocol_v1.h),
scene delta — [scene_delta_wire.h](scene_delta_wire.h). Historical rationale —
ADR0001; current extensions and limits —
SDK/wire. This is not a plan of future messages.

## Envelope and checks

- Little-endian, header24B, control payload≤16MiB, session ID64/request ID32.
  Handshake8B: min/max version16 + feature mask32; versions/capabilities are checked
  before any computation. BuildInfo reports the actual independent build IDs/named capabilities.
- No pointers, SDK/Maxon/std containers, compiler layout or sizeof(struct) on the wire.
  Lengths/arithmetic/enum/reserved/UTF-8 are validated before allocation/read.
- Error prefix8B: code16/recoverable8/reserved8/text-length32; UTF-8≤1024B.
  The codec does not allocate memory. The header decoder requires an exact size, known
  magic/version/type and a valid payload.

## Message groups

Hello/HelloAck; StartRender/UpdateScene/UpdateSettings; Cancel/Stop;
Progress/FrameReady/FrameAck/Error; LoadScene/SceneDelta/SceneApplied;
ValidateScene/SceneValidated; BuildInfo/Diagnostic/DenoiseFrame;
PreviewControl/PreviewControlApplied.
Numbers come from the enum, not from this documentation line.

Epoch/base/scene/render revision and the SceneApplied ACK are actually used in the current
delta route; they are not a local UI-only intent. The presence of a MessageType definition
does not prove support for a specific entry point/backend. Transport code is
core/worker_client.h and worker/main.cpp; MaterialDesc/RenderSettings/
LightDesc/ParticleSetDesc have their own shared contracts/capability checks.
Motion: Object 9, Particle 16, Curves/Volumes 17, Camera 7 (N×48 matrices), Mesh 6 (sample points; Mesh 4/5 = binding map/meta), `motion_wire.h`.
Light Groups / Puzzle Matte: Settings field 5 (`extra_passes.h`), Object field 8 and Light field 16
(hash of the group name); format 3 planes after AOV, require kDepthFeature.
Camera field 3 = projection 0..6 (`camera_lens::Projection`), field 8 = lens 40 B (ortho scale,
fisheye FOV/lens, latitude/longitude, near/far clip), field 9 = FOV pre/post shutter (Final); all under kFeatureCamera.
G1: Object field 10 = U64 id of the owner of the Mesh fields (own id = owns); an instance without chains, owner present.
Light linking: Object field 12 = receiver light set + blocker shadow set (U32 each, 0..63), Light field 17 = light/shadow set membership (U64 each, all ones = no linking); `scene_delta_wire.h`.
Mapped scene has a separate limit of 256MiB; it must not be confused with the control payload.
New formats/outputs require agreement on both sides; the previous envelope is preserved.

## PreviewControl v1 (source prepared)

Named capability `PreviewControl=1` in BuildInfo. The 32-bit feature mask is occupied,
retired bit16 is not reused. Without the exact token the client does not send the new
messages; the other IPR/Final/NET routes do not require this option.

Request21 and Applied22 have payload24B: epoch U64 + connection-wide sequence U64
(1..2^63−1) + paused U32(0/1) + reserved U32=0. The format is defined by preview_control.h;
header24B/envelope1 and MaterialDesc6 are unchanged. Request uses request ID3;
Applied uses the ID of the current render request, like other observations during the frame stream.
Epoch/sequence/state/reserved are validated; a retired ACK/command does not cancel a new
intent; a state conflict on the same sequence is rejected.

Persistent incremental IPR only. The native worker render thread applies the public
Session::set_pause; the control thread publishes the ACK from an atomic snapshot. When idle,
the ACK confirms the stored policy for the next work. This is not a GPU drain barrier:
the current work chunk/compilation may still complete. Details on ownership/timeouts and UI — IPR.

Actual delivery/acceptance — STATE,
actions/checks — TODO. Builds/tests are not run from this document.

## MaterialNodes v1 (source prepared)

Optional named BuildInfo token `MaterialNodes=1` uses exact whitespace-delimited
matching, not a reused feature bit. The client checks graph-bearing revisions before
submission, including a new material during persistent IPR. A missing token gives
UnsupportedFeature; no silent downgrade to flat legacy material. Existing graphs
remain compatible with the previous worker. Particle capability is independent.

MaterialDesc stays 6; IDs 1–21 and socket stride 32 are unchanged. Node IDs 22–29 add
Extended Principled (31 values), Translucent, Glass, Metallic, Toon, Noise, Voronoi,
ColorRamp. The first 17 Extended PBR values delegate to the original schema/validator.
New nodes are rejected in legacy MaterialDesc5. ValueType 7 is a fixed 256×RGBA
Float32 table (4096B plus value header 16B); generation/reserved/finite RGB and
alpha 0..1 are validated. Ramp tables are stored parameters, never linkable sockets.
No SDK gradient object, Cycles arrays or pointer enters IPC. Parameter edits use
the existing absolute-value delta fields; the actual schema is material_graph_wire.h/
material_nodes_ext_wire.inc. Units/defaults and deliberate mode limits are in
materials.
Not built/tested/installed by this source preparation.

## CurveDesc v1 (source prepared)

Named token `CurveDesc=2` (geometry v2, optional UV/colour blocks; see reference/geometry.md), Kind8, fields 0..4: presence, geometry, material, transform,
properties. Boundaries/layout are defined in curve_desc_wire.inc; no native Hair/
Spline objects enter IPC. Every revision is gated before submission; old scenes
without opted-in curves do not require this token. The decoder/model validates geometry
and cross-field resources before native application. Tombstones retire buffered
payloads, while in-flight ACK references keep their existing lifetime guarantees.
MaterialDesc6/ParticleSetDesc1/envelope1 are unchanged. Details/limitations:
geometry.
Prepared only; no compatibility/render PASS claimed.
