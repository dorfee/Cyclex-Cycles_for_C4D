# Cinecycles wire envelope v1

Фактическое кодирование и допустимые значения — [protocol_v1.h](protocol_v1.h),
scene delta — [scene_delta_wire.h](scene_delta_wire.h). Историческое обоснование —
[ADR0001](../docs/adr/0001-worker-ipc-contract.md); актуальные расширения и limits —
[SDK/wire](../docs/reference/sdk-notes.md#wire--limits). Это не план будущих сообщений.

## Envelope и проверки

- Little-endian, header24B, control payload≤16MiB, session ID64/request ID32.
  Handshake8B: min/max version16 + feature mask32; версии/capabilities проверяются
  до вычислений. BuildInfo сообщает фактические независимые build IDs/named capabilities.
- Никаких указателей, SDK/Maxon/std containers, compiler layout или sizeof(struct)
  на wire. Длины/арифметика/enum/reserved/UTF-8 валидируются до allocation/read.
- Error prefix8B: code16/recoverable8/reserved8/text-length32; UTF-8≤1024B.
  Codec не выделяет память. Декодер header требует точный размер, известные
  magic/version/type и допустимый payload.

## Группы сообщений

Hello/HelloAck; StartRender/UpdateScene/UpdateSettings; Cancel/Stop;
Progress/FrameReady/FrameAck/Error; LoadScene/SceneDelta/SceneApplied;
ValidateScene/SceneValidated; BuildInfo/Diagnostic/DenoiseFrame;
PreviewControl/PreviewControlApplied.
Числа берутся из enum, не назначаются по этой строке документации.

Epoch/base/scene/render revision и SceneApplied ACK реально используются в
современном delta route, не являются локальным UI-only намерением. Наличие
определения MessageType не доказывает поддержку конкретного entry point/backend.
Transport код — core/worker_client.h и worker/main.cpp; MaterialDesc/RenderSettings/
LightDesc/ParticleSetDesc имеют собственные shared contracts/capability checks.
Motion: Object 9, Particle 16, Curves/Volumes 17, Camera 7 (N×48 матриц), Mesh 6 (точки сэмплов; Mesh 4/5 = binding map/meta), `motion_wire.h`.
Light Groups / Puzzle Matte: Settings field 5 (`extra_passes.h`), Object field 8 и Light field 16
(хеш имени группы); плоскости формата 3 после AOV, требуют kDepthFeature.
Camera field 3 = проекция 0..6 (`camera_lens::Projection`), field 8 = линза 40 B (ortho scale,
fisheye FOV/lens, широта/долгота, near/far clip), field 9 = FOV pre/post шаттера (Final); всё под kFeatureCamera.
G1: Object field 10 = U64 id владельца Mesh-полей (свой id = владеет); инстанс без цепочек, владелец присутствует.
Mapped scene имеет отдельный лимит256MiB, его нельзя путать с control payload.
Новые formats/outputs требуют согласования обеих сторон; прежний envelope сохраняется.

## PreviewControl v1 (source prepared)

Именованная capability `PreviewControl=1` в BuildInfo. 32-bit feature mask занят,
retired bit16 не переиспользуется. Без точного токена клиент не отправляет новые
сообщения; остальные IPR/Final/NET маршруты не требуют этой опции.

Request21 и Applied22 имеют payload24B: epoch U64 + connection-wide sequence U64
(1..2^63−1) + paused U32(0/1) + reserved U32=0. Формат задаёт preview_control.h,
header24B/envelope1 и MaterialDesc6 прежние. Request использует request ID3,
Applied — ID текущего render request, как прочие observations при frame stream.
Epoch/sequence/state/reserved проверяются; retired ACK/command не отменяет новое
намерение, конфликт состояния на том же sequence отклоняется.

Только persistent incremental IPR. Native worker render thread применяет public
Session::set_pause; control thread публикует ACK по atomic snapshot. В idle ACK
подтверждает сохранённую политику для следующей работы. Это не GPU drain barrier:
текущая порция работы/компиляция может завершиться. Подробности владения/таймаутов
и UI — [IPR](../docs/reference/ipr.md#pauseresume-renderview-test).

Фактическая поставка/приёмка — [STATE](../docs/STATE.md),
действия/проверки — [TODO](../docs/TODO.md). Сборки/тесты по этому документу не запускаются.

## MaterialNodes v1 (source prepared)

Optional named BuildInfo token `MaterialNodes=1` uses exact whitespace-delimited
matching, not a reused feature bit. Client checks graph-bearing revisions before
submission, including a new material during persistent IPR. Missing token gives
UnsupportedFeature; no silent downgrade to flat legacy material. Existing graphs
remain compatible with the previous worker. Particle capability is independent.

MaterialDesc stays6; IDs1–21 and socket stride32 are unchanged. Node IDs22–29 add
Extended Principled(31 values), Translucent, Glass, Metallic, Toon, Noise, Voronoi,
ColorRamp. First17 Extended PBR values delegate to the original schema/validator.
New nodes are rejected in legacy MaterialDesc5. ValueType7 is a fixed256×RGBA
Float32 table (4096B plus value header16B); generation/reserved/finite RGB and
alpha0..1 are validated. Ramp tables are stored parameters, never linkable sockets.
No SDK gradient object, Cycles arrays or pointer enters IPC. Parameter edits use
the existing absolute-value delta fields; actual schema is material_graph_wire.h/
material_nodes_ext_wire.inc. Units/defaults and deliberate mode limits are in
[materials](../docs/reference/materials.md#materialnodes1-подготовленные-исходники).
Not built/tested/installed by this source preparation.

## CurveDesc v1 (source prepared)

Named token `CurveDesc=2` (geometry v2, optional UV/colour blocks; see reference/geometry.md), Kind8, fields0..4: presence, geometry, material, transform,
properties. Boundaries/layout are defined in curve_desc_wire.inc; no native Hair/
Spline objects enter IPC. Every revision is gated before submission, old scenes
without opted-in curves do not require this token. Decoder/model validate geometry
and cross-field resources before native application. Tombstones retire buffered
payloads while in-flight ACK references keep their existing lifetime guarantees.
MaterialDesc6/ParticleSetDesc1/envelope1 are unchanged. Details/limitations:
[geometry](../docs/reference/geometry.md#curvedesc1-native-spline-source-prepared).
Prepared only; no compatibility/render PASS claimed.
