# Redshift / Cinema 4D → Cycles calibration constants

Reference for a future scene converter from a Redshift (C4D) scene to Blender Cycles (TODO BX1).
Every value below was measured by rendering the same scene in Redshift and in Cyclex (Cycles)
and comparing linear pixel values. Cyclex already applies them; a Blender exporter must apply the
same ones.

All values are in **Cycles-native terms**: the light strength Cyclex hands to `ccl::Light`, together
with its `normalize` flag. Blender's own `bpy` light `energy` → Cycles strength mapping
(`intern/cycles/blender/light.cpp`) is **not** verified here: check it once on the Blender side
before writing `.blend` files.

Notation: `b` = RS intensity/multiplier (or C4D Brightness); `exp` = RS Exposure (EV), applied
as `×2^exp`; `LPW` = RS *Lumens per Watt* (default 17); `683` = RS photometric constant (lm/W);
`cone` = RS Spot *Cone Angle* (full angle); `R` = C4D Falloff Radius in cm; `d` = distance.
Light colour multiplies on top of all of these.

## How it was measured

- Scene (kept outside the repository): 50 % grey OpenPBR floor, light 200 cm above the floor
  centre, camera at 45° looking at it, 960×540, one RS and one Cyclex render data; emission
  tests use a 200×100 cm card facing the camera with the light hidden.
- Final render via the C4D MCP `start_render` to EXR, document view transform **Raw**, file values
  sRGB-encoded back to linear (8-bit precision: only values 0.05–0.95 count).
- Floor centre (20×14 px), card centre and floor in front of an emissive card.
- Each case: set up, render RS, render Cyclex, compare. The measurement scripts are kept outside
  the repository.
- Dates: RS Image/Watts, Area/Point/Dome, C4D lights on 2026-12-03; units, Spot power, Infinite,
  Sun and material emission on 2026-12-05 (C4D 2026.4, RS in C4D 2026.4).

## RS lights

| RS light | RS units | Cycles light | Cycles strength | normalize | Accuracy |
|---|---|---|---|---|---|
| Point | Image | Point (power W) | `b·4π` | yes | 1.000 |
| Point / Spot | Lumens (lm) | Point / Spot | `b/683` (×Spot factor) | yes | 1.000 |
| Point / Spot | Watts (W) | Point / Spot | `b·LPW/683` (×Spot factor) | yes | 1.000 (LPW 17 and 34) |
| Point / Spot | Candela (cd) | Point / Spot | `b·4π/683` | yes | 1.000 |
| Spot | Image | Spot | `b·4π` | yes | 1.000 |
| **Spot factor** | lm, W only | | `× 2/(1−cos(cone/2))` | | cone 40° → 33.2×, 90° → 6.83× (measured 6.84) |
| Area (rect/disc/sphere) | Image | Area | `b·π` | = RS Normalize | 0.998–1.005 |
| Area | Lumens | Area | `b/683` | yes | 1.000 |
| Area | Watts | Area | `b·LPW/683` | yes | 0.992 |
| Area | Nits (cd/m²) | Area | `b·π/683` | **no** | 1.000 |
| Area | Radiance (W/sr/m²) | Area | `b·π·LPW/683` | **no** | 0.999 |
| Area | Luminous exitance (lm/m²) | Area | `b/683` | **no** | 0.999 |
| Area | Candela | Area | `b·π/683` | yes | 0.998–1.000 (3000 and 10000 cd; Normalize on/off gives identical RS and Cyclex images) |
| Infinite | Image | Sun | `b` (W/m² irradiance) | – | 1.000 |
| Infinite | Lumens (acts as lux) | Sun | `b/(683·4π)` | – | 1.000 (8000 lx at 60° and 90°) |
| Infinite | Watts | Sun | `b·LPW/(683·4π)` | – | 1.000 (40 W) |
| Dome | Image | Background | `b` | – | 1.001 |
| Physical Sun | – | Sun | see below | – | 30/60/90°: 0.975 / 0.991 / 0.990 |
| IES | From file | Point + IES | `b` (multiplier as is) | – | **3.81× too bright** with a 890 lm / 178 cd file (uniform over the floor); not corrected, see below |

Notes:
- RS Spot in lm/W puts the whole flux into the cone. The falloff band is ignored: the solid angle
  uses `cone/2`, not the inner angle. A Cycles spot is a masked point (intensity `P/4π`), hence the
  factor. Spot in Image units and cd needs no factor.
- RS keeps the Area-only *Normalize* parameter on every light type. Never read it for
  Point/Spot/Infinite (it once made RS Infinite 10⁴× too dark and Point/Spot 7.9× off).
- Surface units (nits, W/sr/m², lm/m²) on a Point/Spot have no surface: Cyclex keeps the value,
  normalizes and warns.
- RS Point/Spot emitters are invisible to camera in RS: hide the Cycles emitter from camera rays.
- Spread: RS Area Spread 0..1 → Cycles spread angle `spread·π`.
- Colour Temperature: RS changes hue only. Cyclex uses a blackbody colour normalized to unit
  Rec.709 luminance (0.2126/0.7152/0.0722).

### RS Physical Sun (no RS Sky object)

Normal irradiance per Multiplier, per RGB channel, with `m = 1/sin(elevation)` (elevation from
the light's +Z direction, sun below the horizon = 0):

```
E_c = K_c · exp(−τ_c · (m − 1))
K = (173.0, 159.5, 147.0)     τ = (0.14, 0.17, 0.24)
Cycles Sun strength = b · Y,  Y = 0.2126·E_R + 0.7152·E_G + 0.0722·E_B
Cycles Sun colour   = tint · E / Y
```

Measured floor values (multiplier 0.01, RGB): elevation 30° (0.1202, 0.1080, 0.0919), 60° (0.2331,
0.2138, 0.1953), 90° (0.2754, 0.2538, 0.2339). Valid only for RS defaults: Turbidity 2, Ozone 0.35,
Model PRG Clear Sky, physical intensity, Red-Blue Shift 0, Saturation 1. Other settings are
unmeasured. The RS sky itself is not translated. The sun disc angle is `0.00918043 · Sun Disc Scale` rad.

## C4D native lights (as Redshift renders them)

| C4D light | Falloff | Cycles | Strength | Notes |
|---|---|---|---|---|
| Distant | – | Sun | `b·π` | 1.000 |
| Omni / Spot | None | Point/Spot, Light Falloff **Constant** | `40·b` | irradiance `(10/π)·b·cos`, no 1/r² |
| Omni / Spot | Linear | Point/Spot, Constant × `(1−d/R)` ramp | `40·b` | R > 0, else None |
| Omni / Spot | Inverse Square / Clamped / Step | Point/Spot, physical | `40·b·R²` (R in cm) | normalized |
| Area | Inverse Square family | Area, un-normalized | `b·π` | R ignored |
| Area | None / Linear | Area, Constant (+ Linear ramp) | `b·π/1000` | |

Point/Spot with Constant/Linear falloff use radius 0: a 10 cm sphere came out 3–6 % darker.
RS softens the C4D Spot cone edge more than Cycles does (per-pixel 0.94 over the penumbra ring).

## RS IES (measured 2026-12-06, not resolved)

RS IES light 200 cm above the floor pointing down, intensity mode From file. Profile: a LM-63-1995
wall luminaire, 890 lm, candela multiplier 0.89, one horizontal plane, maximum 178.4 cd straight
down. RS Multiplier 40, Cyclex Multiplier 10 (so the centre does not clip), ratios scaled ×4.

| Patch | RS ×40 | Cyclex ×10 | Cyclex/RS per unit Multiplier |
|---|---|---|---|
| Floor centre | 0.3660 | 0.3497 | 3.82 |
| Floor 100 cm off centre | 0.0766 | 0.0726 | 3.79 |

- The angular distribution matches (equal ratio at both patches); only the scale differs.
- `683·0.89/(16π²) = 3.85` fits within 1%, but one profile cannot separate the file multiplier from
  the other constants. The second profile (isotropic 1000 cd, file multiplier 1; the formula
  predicts 4.33) rendered in RS, but the Cyclex final render stalled three times (see
  KNOWN_ISSUES), so no correction is applied yet.
- The RS IES profile path is the `REDSHIFT_FILE_PATH` sub-channel of `REDSHIFT_LIGHT_IES_PROFILE`
  (DescLevel datatype 1036765); Python can set it through that two-level DescID.

## RS Portal (measured 2026-12-06, emulated)

Closed 400×300×400 cm grey room, one 150×120 cm window, RS Dome constant white ×1, portal filling
the window; patches on the floor near the window and on the far wall. Values are dark (0.03–0.15),
so they carry 8-bit quantization; ratios, not decimals, are the result.

| Case | Floor near window | Far wall |
|---|---|---|
| RS Dome only | 0.0491 | 0.0329 |
| RS + Portal ×1, +Z into the room | 0.0957 | 0.0640 |
| RS + Portal ×2, +Z into the room | 0.1446 | 0.0964 |
| RS + Portal ×1, +Z out of the room | 0.0499 (no effect) | 0.0333 |
| Cyclex Dome only | 0.0481 | 0.0321 |
| Cyclex + Portal, +Z into the room | 0.0486 | 0.0323 |
| Cyclex + Portal, +Z out of the room | identical image to Dome only | |
| Cyclex emulation, Portal ×1 (build 2026.12.06-1919) | 0.0969 (1.013) | 0.0636 (0.994) |
| Cyclex emulation, Portal ×2 | 0.1457 (1.008) | 0.0970 (1.006) |
| Cyclex, Portal Behaviour "Guides sampling only" | 0.0486 | 0.0323 |

- Orientation is the same in both: the portal acts only when its +Z points into the room.
- An RS portal **adds** light: each unit of Multiplier adds about the Dome's own contribution
  through the window (0.049 → 0.096 → 0.145). A Cycles portal only guides background sampling and
  keeps the brightness, so Cyclex matches RS *without* a portal and is about 2× darker with one.
- Noise near the window: RS 17% → 13% (×1), Cyclex 23% → 19%.
- Cyclex emulation (measured, rows above): Cycles portal for sampling plus an un-normalized
  area light of the same shape whose shader is the World looked up along the ray direction,
  strength `π · tint · Multiplier · 2^Exposure` (radiance = strength/π). Rays pass through
  Cycles lights, so the World behind still counts once. A converter can build the same: portal
  light + area light with an Emission shader fed by the World texture at `-Incoming`.

## Material emission

| Source | RS parameter | Cycles Principled | Accuracy |
|---|---|---|---|
| RS Standard Material | `emission_color`, `emission_weight` | Emission Color, Strength = weight | card 1.000; floor lit by the card 1.06 |
| RS OpenPBR | `emission_color`, `emission_luminance` (**nits**) | Emission Color, Strength = `luminance/683` | 100 nits → 0.1465 (= 100/683), 300 → 0.4393 |

- RS Standard `overallaffectsemission` is not translated.
- Mesh lights / RS Light with mesh area shape are not calibrated.

## Open items for the converter

- Blender `Light.energy` / `normalize` ↔ Cycles strength mapping (Blender side, one check per light type).
- RS IES intensity; RS Physical Sun with non-default atmosphere; RS Sun & Sky as a
  Nishita/Hosek sky.
- Exposure: RS camera/scene exposure ↔ Blender Film exposure / View transform (measured only with
  Raw view and exposure 0).
