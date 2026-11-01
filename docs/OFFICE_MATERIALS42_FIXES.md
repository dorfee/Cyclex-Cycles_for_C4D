# Office materials .42 — source fixes

2026-10-30. User requested actual fixes after OFFICE_MATERIALS41_DIAGNOSIS.
These sources extend the already prepared .42 L0 diagnostic changes. Installed
plugin remains .41; no build, installation, tests, worker/render or Cinema launch.
Compile and user visual acceptance are pending. MCP read only Untitled 2/document
names and detached TextureTag factory defaults; user scenes were not modified.

## Implemented source changes

- **Flat=2:** consume existing binding-v2 tag/owner matrices and unit scale through
  pinned Cycles TextureCoordinate(Object), VectorMath Dot/Add and CombineXYZ.
  Native UV is (.5+.5*x,.5-.5*y) in the inverse texture frame; existing graph owns
  the single image V conversion. Tag offsets/signed Tiles remain one transform.
  GetMl already contains projection scale: C4D2027 detached factory tag returned
  diagonal 100 and GetScale=(100,100,100). Do not multiply it twice. No mesh,
  UVW, Phong, Normal Tag or source-material data is rewritten.
- Each variant compares the complete current 152-byte binding record hash;
  axis/projection/owner edits invalidate its graph and Validate Scene State checks
  the same hash. Cache identity stays object/binding, not historical transforms.
  Flat color/roughness/opacity and derivative Bump need no UVW tag. Named UV maps
  retain their explicit meaning. Singular/unresolved axes and unsupported tag
  settings retain per-binding diagnostics. Projected tangent Normal Map is omitted
  with a warning, using the shading normal; proper projection tangents remain TODO.
- **RGB validation:** retain finite scene-linear RGB (bounded +/-1e9) for supported
  Principled/Diffuse/Emission/Color parameters, rather than reject a whole material
  because OCIO primaries conversion leaves [0,1]. Scalar weights/IOR, enum, NaN/Inf,
  zero-scale and wire/schema validation remain. Remove the previous clamp from
  the alternate own-Surface path. Cycles closure code owns its domain operations.
  Feedback logs out-of-[0,1] authored/translated RGB; rejection still includes
  numeric values. This fixes a demonstrated code inconsistency, **not proof** of
  Printer's exact translated value or of plant recovery without runtime evidence.
- **RS Color Layer:** shared reader recognizes Base and enabled layers 1–7, Normal
  (0), Add (2), Multiply (4), masks and nested supported sources. Unsupported modes
  omit only that layer, preserving previous layers. Advanced alpha/Porter-Duff
  uses declared Base with a warning; color-only implicit alpha is approximate.
  This is not a general RS evaluator; Noise/curves and other prior limitations stay.
  Both runtime and converter memoize neutral expression outputs, preventing
  repeated lower-layer expansion; existing depth/node limits remain.
- **Converter:** explicit `Apply guessed PBR using Result mode` option (off by
  default, enabled by filename guessing). A usable guessed graph can now be
  assigned as a copy or added inside the source with a source backup. Pure
  images-only fallbacks remain unassigned. Partial mode keeps supported reader
  inputs; selected strict fallback is reported explicitly. All collected unknown
  maps stay loose. Add Color/Colour, Rough, Nrm and inverted Gloss/Glossiness
  aliases; ambiguity remains unconnected. Report options, edited originals,
  assigned/unassigned copies, guessed applications and skipped materials.
- Paired capability **bit26** gates Flat + scene-linear RGB before scene upload.
  Binding record remains v2 and MaterialDesc remains v6 (v5 reading retained).
  Plugin candidate `2026.10.30.42-materials-flat-l0`, independent worker candidate
  `2026.10.30.worker-materials-flat-l0`. Bit25 diagnostics remain included.

## Source review and remaining acceptance

Read diff/whitespace and public pinned SDK/Cycles APIs only. No compile/test PASS
is claimed. Existing saved CC graphs are preserved; reconversion must start from
the original/source backup, not overwrite an authored graph automatically.

User acceptance after a separately authorized paired build/install:

1. Original Office: Flat wall/Steps and Printer Cyan/Magenta; record actual
   Feedback binding flags, UV, RGB and image-loader outcomes. Compare both docs
   at the same accepted scene/render revision before declaring plants repaired.
2. F texture: Flat, shifted/rotated/scaled and inherited axes, signed Tiles,
   mirrored/nonuniform objects, without UVW and with named UV override. Confirm
   V once. Bump active, projected tangent Normal warning only. Invalid axes remain
   explicit. Other projections and Tile Off/Side/Mix/C4D Layers remain separate.
3. Color Layer: enabled/disabled and zero-mask layers, nested Normal/Add/Multiply,
   unsupported blend/advanced alpha; native vs converted supported-state parity.
4. Converter: all three Result modes, filename guessing on/off, Apply guessed
   on/off, strict/partial, ambiguity and Undo. Validate distinct outcome counts,
   originals/backups, no assignment of image-only copies and no loose map upload.
5. Axis/material edits produce deltas without position/topology uploads. Movement
   and repeated Draw preserve revisions/mesh data; Validate Scene State agrees.
6. Old worker is rejected before scene upload; diagnostics survive Stop/doc switch.

## Reuse and evidence

- LuxC4D 7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164, GPL-3.0-or-later,
  src/luxtexturemapping.cpp LuxPlanarMapping: centered axes, V down, offset/length.
  New bridge uses the inverse frame plus pinned Cycles nodes, no new shader kernel.
- Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604, Apache-2.0,
  scene/shader_nodes.{h,cpp}, util/transform.h, kernel/svm/{tex_coord,closure}.h.
- Public SDK2026.3 TextureTag and maxon::Id::GetConcatenated (three arguments).
- Installed Redshift English rscore.json: RSColorLayer ports/layers/blend names;
  Maxon [Color Layer help](https://help.maxon.net/r3d/maya/en-us/Content/html/Color%2BLayer.html).
  MatConverters renderEngine/Redshift/material.py, poliigon-plugin-cinema4d
  importing/p4c_rs_utils.py and TexToMatO_10.2 redshift_helper.py verify public
  port IDs and Multiply=4. API/identifier evidence only, no foreign Python copied
  or executed. These two snapshots have no .git metadata; do not invent a SHA.
- Staging/baseline/publisher: E:/Documents/ChatGPT/EXE/work/material-fix42.
  Read-only baseline guards preserve prior .42 L0 source edits and unrelated files.
