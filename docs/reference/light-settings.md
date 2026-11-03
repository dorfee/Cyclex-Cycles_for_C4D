# Cyclex: native / RS light adapter

Технический native/RS adapter для общего IPR/Final, SDK2026.3 и pinned Cycles.
Текущая пара и подтверждённые наблюдения — [STATE](../STATE.md), а не исторический
номер plugin в этом справочнике. Собственного light kernel/upstream fork нет.

## Source selection and ready Cycles types

| Source | Adapter | Scope / approximation |
|---|---|---|
| C4D Omni; RS Physical Point | PointLight | Radius / power / visibility |
| C4D and RS Area Rectangle | AreaLight | Independent X/Y size, spread |
| C4D and RS Area Disc | AreaLight ellipse | Disc/ellipse X/Y; native disc follows Size X |
| C4D and RS Area Sphere | Spherical PointLight | Radius = half source Size X; approximation of source Area behavior |
| C4D Spot; RS Physical Spot | SpotLight | Cone angle and blend; inner/outer falloff mapping is approximate |
| C4D rectangular Spot | SpotLight | Circular cone, addressed approximation |
| C4D Distant/Parallel; RS Infinite/Physical Sun | SunLight | Direction and angular diameter; Parallel is infinite, atmosphere is omitted |
| C4D Sky with classic material; RS Dome | World / BackgroundLight | Uniform color or HDRI, tint, EV, rotation, equirectangular / mirror-ball |
| RS Portal; Area with Portal Override | AreaLight portal | Guides World sampling, does not emit light |
| C4D Photometric; RS IES; Point/Spot with explicit profile | IESLightNode | Ready Cycles IESFile parser; profile modulates emission strength |
| Emissive meshes | Existing material Emission | Existing material route, not an automatic RS mesh-light conversion |

All routes share the current capture, entity IDs, generated-light registry,
visibility and revision/ACK lifecycle. Source objects, shaders, tags and materials
are never rewritten. Shape Override is explicit; unsupported shapes are skipped
with an addressed warning. There is no automatic Point replacement for an
unsupported source or a missing photometric distribution.

## Light Tag

[Override behavior](tag-settings.md) is unchanged: master Enable, per-group OFF
reads source, first ON seeds, subsequent OFF/ON retains authored values.

| Group | Working inputs |
|---|---|
| Emission | Color, intensity, units, EV, multiplier |
| Shape / Size | Point, Rectangle, Disc, Spot, Sun, Dome; radius, X/Y, cone, blend, sun diameter, spread |
| Visibility | Emit Light, emitter visible to camera |
| Sampling / Shadows | Cast Shadow, MIS, shadow caustics, maximum bounces, normalized power, Area Portal |
| Color Texture / IES | Color/HDRI image, IES profile and strength, Auto/sRGB/Linear, Dome projection and horizontal flip |

IES controls apply to Point/Spot; a profile on another shape skips that source
with a warning. Dome projection/flip and Portal controls are enabled only for
matching shapes. Legacy multiplier/radius/spread remain the existing overlay.
OFF Sky emission fields show the source object values; an assigned classic Sky
material is evaluated by capture and can additionally supply tint/brightness.

Scene distances retain the current numeric-centimetres × .01 convention. Area
X/Y include source transform scale. Angles are radians internally, degrees in UI.
Cone (0,pi], blend [0,1], Sun diameter [0,pi], bounces [0,1024], EV [-32,32],
IES strength [0,1e9]; transport radiance must be finite and nonnegative <=1e9.

## Energy and color contract

- Source RGB goes through the existing document-to-linear conversion once.
- Relative legacy intensity retains ×100 for Point/Area/Spot. Power uses ×1;
  unnormalized area-radiance uses ×pi. Sun/World use strength ×1. EV is ×2^EV.
- RS watts/radiance/normalization are read through public physical-light IDs.
  Lumens/luminance use the source efficacy (17 fallback). This is an
  **approximation**, not a claim of native RS photometric parity.
- C4D Photometric uses its distribution; its native intensity-unit calibration
  remains approximate. RS temperature modes and per-lobe contribution scales
  are not reproduced; Feedback identifies this limitation.
- Image decoding/color conversion uses existing Cycles ImageManager/OIIO,
  selectable Auto/sRGB/scene-linear. No second display transform is introduced.
- Color images use Cycles emitter UVs, not a copied RS projector. The source
  projection/graph difference is reported.

## World and image resources

Ready EnvironmentTexture + Background + AddClosure combine all Dome entities
into one Cycles World. Each source transform supplies direction basis; horizontal
flip and projection are explicit. Camera-hidden Domes retain indirect/reflection
lighting through a ready LightPath mask. Different Dome sampling/shadow flags
share the World: any enabled flag and maximum bounce limit, with a warning.
HDRI orientation and multi-Dome behavior require visual acceptance.

LONG/LLONG source enums use datatype-aware numeric access. RS compound filename values use public `drsfile.h` / `REDSHIFT_FILE_PATH`;
no RS internal data structures. C4D Sky prefers enabled Luminance, otherwise
Color. Direct Bitmap and declared Filter/Colorizer inputs are followed with
bounded traversal; skipped processing is an approximation. Arbitrary light
node graphs/procedurals require an explicit Light Tag file path.

Existing asynchronous URL/cache resolver supplies filesystem, relative,
Asset Browser and NET paths and pins SDK resources. Pending loads retain the
last complete description. Final waits through the same bounded capture slices;
new pending generated lights are not published as partially initialized lights.
The existing automatic fill is updated after loading authored lights.

Draw reads no light shader/file chain: it moves the last complete description
and applies visibility. Data polling updates emission, shape and resources.
Point images/IES retain rotation instead of a translation-only transform.
Changes use light fields and do not require uploading unchanged geometry.

Missing local/resolvable color resources use uniform source color with warning.
Worker image decode errors remain Cycles/OIIO's reported fallback; a neutral
fallback for every corrupt format is not promised. Missing/invalid IES disables
that emitter instead of becoming an ordinary Point. IES files are read once
into a bounded <=4 MiB buffer, validated by Cycles, and passed to the ready
IESLightNode as text. Recovery from worker-side file/decode failure at an
unchanged path may need Reload; no automatic worker restart is added.

Tag paths participate in `MSG_GETALLASSETS` with their parameter IDs; RS source
paths are also declared through `AssetData`. Native SDK/RS callbacks own compound
RSFile relocation. NET clients reuse the existing server/cache resolver. Save
Project/asset repository/network behavior remains unverified, not presumed.

## Wire and compatibility

[ADR 0012](../adr/0012-light-description.md): existing envelope1, MaterialDesc6,
Light fields0..11 and plugin/asset IDs retained. Add field12 LightDesc1 (48B),
field13 image path, field14 IES path, both bounded NUL-terminated UTF-8 <=32768B.
The block carries flags, max bounces, projection, color space, cone/blend,
Sun angle and IES strength. Active extended types require the full block and
both path fields, including explicit empty paths. Portal requires Area.

The existing 32-bit feature mask is exhausted; bit16 stays retired. Worker
BuildInfo advertises the exact named capability `LightDesc=1`. The client
checks it before sending each extended revision, including late introduction
of a light. Older workers receive an actionable compatibility error before
scene submission. Compatible build IDs need not match. Legacy fields remain
readable; legacy offline snapshots explicitly refuse extended types/resources.
Plugin and worker must be updated together for the new light capture.

## Not implemented here

Exact RS Cylinder/Mesh and native Cylinder/Cube/Hemisphere/Line/Object area
emitters; parallel-spot/tube variants; Physical Sky atmosphere; arbitrary light
shader graphs, texture sequences/UDIM; RS light linking/exclusion lists,
temperature, custom decay, per-lobe scaling, gobos/projector parity and light
AOVs. Existing Object exclusions are not RS per-light linking. Shadow-caustics
also require the scene/material/device conditions of Cycles.

## Проверки

Матрица сценариев находится в [TODO/L1](../TODO.md#приёмка-света-l1), статус
поставки/наблюдений — в [STATE](../STATE.md). Наличие adapter не равно host PASS.
