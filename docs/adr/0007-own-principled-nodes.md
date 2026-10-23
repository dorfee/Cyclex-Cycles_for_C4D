# ADR0007 — Own Cinecycles node space and uniform Principled material

Accepted2026-10-23. Supersedes the earlier suggestion to make Redshift material
nodes the authoring foundation. Goal: Cinecycles authoring and Cycles rendering
must not depend on Redshift being installed or licensed. C4D itself remains required.

## Decision

Reuse Maxon's native Node Space and Node Editor integration examples, with own
space `org.cinecycles.nodespace` and terminal surface asset
`org.cinecycles.node.principled`. Cinecycles > Materials > Cinecycles Principled
creates an ordinary native node material with that graph, standard assignment,
document storage and Undo. Renderer association makes Current(Renderer) select
our space when Cinecycles is active. User preferences are not changed.

First slice is one terminal Principled node with editable uniform Base Color,
Roughness, Metallic, IOR, Specular IOR Level, Transmission, Alpha, Emission Color,
Emission Strength. Defaults0.8 gray/.5roughness/0metal/1.5IOR/.5specular/0transmission/
1alpha/white emission/0strength. No texture nodes or graph traversal yet: connected
inputs fail explicitly rather than silently using stale defaults. Other node spaces
are rejected; legacy uniform Standard color/luminance still works. Clay bypasses
all material reading. Future RS/OpenPBR converters are optional and preserve originals.

Native viewport exchange supplies constant base/specular/emission/alpha fields;
the viewport is an approximation. Material/node miniatures are base-color swatches,
not shaded spheres. Actual shading is always the existing Cycles worker. Full
texture/UV graphs and asynchronous worker-backed sphere previews are later slices.

## Interface and compatibility

MaterialValues is an SDK-only scalar descriptor. Emission color is converted to
worker linear before multiplying by intensity; no strength-dependent gamma curve.
No SDK object/graph crosses IPC. Worker uses ready Cycles PrincipledBsdfNode; native
uniform/Clay retains its existing diffuse/emission graph.

Snapshot schema5 keeps schema4 geometry/light prefix and triangle shading records.
Material count is followed by52-byte records: uint32 model(0diffuse,1Principled),
float32 color[3], emission[3], roughness, metallic, IOR, specular IOR level,
transmission, alpha. All little-endian. Emission is pre-multiplied linear radiance.
Unit parameters and color must lie0..1; IOR1..100; emission0..1e9; all finite.
Limits/lengths/indices checked before allocation; decode failure leaves output intact.

Feature bit128 negotiates schema5 independently of shading bit64. Old schema1..4
remain valid and new schemas are never silently down-converted. Plugin must receive
feature128 before sending schema5; old worker produces the existing update-required
status. Worker rejects schema5 when bit128 was not negotiated. Update plugin and
worker together after Cinema closes; include res/nodes in every installation.

## Evidence and limits

SDK2026.3 plugin built warning-free. Shared checks3/3 PASS, including schema5 invalid
model/NaN/ranges/truncation. Tiny real-worker material fixtures: dielectric, metal,
roughness, emission with lights disabled, OptiX and missing-feature refusal PASS.
Exact native C++ client: progressive schema5 frame PASS, old-worker refusal PASS.
These do not prove Node Space registration, C4D editing/save/Undo or C4D2026/2027
runtime behavior. User tests the new host candidate; no automatic Cinema launch.
