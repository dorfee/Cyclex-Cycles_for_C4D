# Cyclex Camera / Light / Object tags

Технический контракт SDK2026.3/common IPR/Final capture. Поставка и наблюдения —
[STATE](../STATE.md), исправления descriptions — [диагноз](../issues/materials-viewport.md).
Ниже только реально подключённые поля, не полный каталог возможностей Cycles.

## Override and persistence

- Master Enable gates the tag. Each working group has its own Override.
- OFF reads the source camera/light; the Attribute Manager displays its current
  values read-only through public GetDParameter. Object groups show their resolved
  inherited values. Reads never write source objects or the document.
- On the first interactive activation, copy the group's native/inherited values
  into the tag in the same parameter edit. Later OFF/ON preserves authored values.
  Seed markers and values are BaseContainer data, copied with the tag.
- Existing IDs, the camera 108-byte state, Light fields 0-11, Object fields 0-8 (8 = light group hash),
  envelope and MaterialDesc are unchanged. LightDesc1 adds fields12-14 and a
  named capability; plugin and worker must be updated together. New UI IDs are additive.
- Old Camera projection and Light multiplier/radius/spread remain the legacy
  overlay. An explanatory note identifies this exception. Import does not freeze
  native animated values or silently enable new groups.
- Object hierarchy and layer render visibility remain gates. Native object
  transforms, Phong/Normal/UVW tags and source materials are not edited.

## Scene Converter batch preparation

Lights/Cameras checkboxes are enabled by default and cover all authored objects of the active
document, irrespective of the material scope. Convert adds only missing tags;
existing tags and overrides remain intact. New tag initialization explicitly
sets all groups OFF and seed markers to zero, retaining current-version source
mirrors. Analyze reports counts only, and repeated no-op conversion adds no Undo.
New tags, material changes and the default-enabled renderer switch share one
publication/rollback Undo group; renderer settings are reused, with new nodes
created only when missing. Analyze does not switch the renderer.
No editor-camera or generated-cache changes. [Defaults](materials.md); [acceptance](../TODO.md#приёмка-authoring-и-конвертера-a0a2).

## Camera (C4D and RS Perspective source)

| Group | Inputs | Contract |
|---|---|---|
| Lens / Framing | Projection, focal length, sensor size, fit, shift X/Y, ortho width, fisheye FOV/lens, latitude/longitude | Perspective, Orthographic, Panorama Equirectangular / Fisheye Equidistant / Fisheye Equisolid / Mirror Ball / Central Cylindrical; lens/sensor in mm. OFF maps the source: Cinema Parallel → Orthographic (frame width 1024/Zoom, LuxC4D convention), Cinema Spherical Lat-Long (+ Long/Lat range unless Full Range) → Equirectangular, RS Orthographic/Spherical/Fisheye/Cylindrical → Orthographic/Equirectangular/Fisheye Equidistant/Central Cylindrical (height = tan(latitude)). Side/axonometric views, cubic spherical mappings, stereo and RS vertical-orthographic cylinder are refused with a message. Native Near/Far Clipping (Cinema and RS) → Cycles clip; disabled = Cycles defaults 1e-5/1e5. Auto/Horizontal/Vertical fit uses Cycles/Blender's sensor-axis convention. Source RS fit remains its public virtual FOV while OFF; the displayed/seeded sensor uses the equivalent Horizontal frame derived from the public horizontal FOV. RS Crop/Fit/Square enums are not silently clamped to another RS mode. |
| Depth of Field / Focus | Enable DOF, f-number, manual distance, target link, offset | Distance in C4D scene units, converted with existing kScale=0.01. Target uses distance along the camera axis, plus offset. Aperture radius = focal_mm × .001 / (2 × f-number). Panorama disables DOF. F-number never changes exposure. |
| Bokeh | Blades, rotation, aperture aspect | 0 = circle, otherwise 3-128; rotation radians internally / degrees in UI; aspect .001-1000. |

Defaults for new stored controls: 36 mm lens/sensor, Horizontal, f/8,
distance 2000 C4D numeric units, circle/aspect 1. Overrides start OFF;
source values are seeded on first activation, not these stored defaults.
Matrices remain on the source camera. Pixel aspect remains in Render Settings.
Stereo (two-eye render), image bokeh/distortion/post effects remain unimplemented.
Final motion blur also blurs FOV (zoom) changes inside the shutter (Camera fov_pre/fov_post). Native C4D DOF is not imported by the existing reader while OFF;
the Cyclex Focus Override enables analytic DOF on a native camera.
Older legacy snapshot/cached paths explicitly refuse active extended camera
overrides; supported IPR and Final use ReadPreviewCameraState.

## Light (native C4D / RS / evaluated source)

Working groups: Emission; Shape/Size; Visibility; Sampling/Shadows; Color Texture/
IES. Point, Rectangle, Disc/Ellipse, Sphere-as-Point, Spot, Sun, Dome/World, Area
Portal and IES Point/Spot use ready Cycles nodes. OFF follows public source
parameters; explicit group Override uses stored values.

[Mapping, units and resource behavior](light-settings.md);
[acceptance](../TODO.md#приёмка-света-l1).
Photometric energy, source shader projection, rectangular Spot and physical Sun
are approximations. Exact Cylinder/Mesh lights and arbitrary light graphs remain
unsupported with diagnostics. This is compiled/installed code, not verified host support.

## Object

Working inherited groups: six ray categories, Matte/Holdout, both shadow
terminator offsets, pass ID, Exclusion; local Particle Group mode/radius controls
remain unchanged. OFF values now display the inherited state; first activation
of a new tag copies the inherited group. Old authored tag values are retained.
Motion/deformation blur, shadow catcher, light linking and unfinished particle
prototype modes retain explicit [X] disabled controls. Subdivision (G3b, IDs
3300–3307, source only) is a local, non-inherited group: see geometry.md.

## Icons

Tags and their Cyclex menu commands register the same 64×64 alpha PNGs through
AutoBitmap/RegisterTagPlugin/RegisterCommandPlugin, matching SDK2026.3's
BaseBitmap contract. SVG sources are also shipped in plugin/res/icons.
Color #00FFC4; camera/light artwork from Blender's supplied SVGs (GPL-2.0-or-later),
object artwork from the user's Cyclex_object_tag.svg, preserved outside resources.
Cinema has public SVG support (VectorImageInterface in SDK2026.3); this does not
mean the 2026.3 tag registration API takes a vector reference. No runtime decoder
or new icon provider is introduced.

## Проверки

Все критерии находятся в [TODO/T1](../TODO.md#приёмка-тегов-t1), фактическая
поставка/наблюдения — в [STATE](../STATE.md). Этот контракт сам по себе не PASS.
