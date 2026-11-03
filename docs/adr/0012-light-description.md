# ADR 0012 — LightDesc v1 and one Cycles World

Status: accepted for source implementation; runtime unverified, 2026-11-02.

Use ready pinned Cycles Point/Spot/Area/Sun/Background and shader/IES nodes through
the common capture. Keep stable Light entities and fields0..11. Extend this kind
with a 48-byte versioned block at field12 and two bounded UTF-8 resource paths
(fields13/14). Do not serialize C++ structs/SDK pointers or change envelope1,
MaterialDesc6, message numbers or existing IDs. Validate before model adoption.

All 32 handshake feature bits are assigned or retired; bit16 cannot be reused.
Use the existing negotiated BuildInfo message to advertise the exact schema
capability token `LightDesc=1`, independent of build identity. It is optional for
legacy scenes, mandatory before each revision carrying new light types/fields.
Old workers are rejected locally before those scene bytes are sent. New workers
retain old light defaults. Future LightDesc versions need explicit negotiation;
substring matching (`LightDesc=10`) is forbidden. A generic named-capability
message can replace this small extension in a future protocol revision.

Cycles has one World. Keep Dome entities in the model, build an additive ready
Background shader, and share one BackgroundLight. Individual direction/image/
strength/camera masks stay in that graph. Sampling/shadow flags aggregate with
an addressed approximation; no fake huge sphere and no arbitrary last-Dome
selection. Lamp IES uses the existing Cycles parser/node, not another evaluator.

Data polling resolves source shaders/files through the existing pinned SDK URL
cache. Motion/Draw uses the last complete description; pending resources do not
publish partial lights. Generated lights use the same reader/state. Scene
mutation still occurs only after the existing Session cancel/drain barrier.
No worker auto-restart or GPU failure policy changes belong to this adapter.

[Layout, units, limitations and acceptance](../reference/light-settings.md).
