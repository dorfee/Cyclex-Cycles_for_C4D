# Native/RS light parameter inventory

Справочник захвата 2026-10-30/SDK2026.3. Это L0: реальные parameter IDs/types,
не обещание перевода всех типов света. Актуальная реализация — STATE/план света.
JSON находится рядом в light-parameters.json. Ниже сохранены исходные таблицы.

# Light parameter inventory — L0a

2026-10-30. Live C4D 2027 descriptions from authorized Untitled 2. Eight RS
objects inspected without changes. Native metadata was read on one detached
default Olight, never inserted/evaluated/rendered. No tests or builds ran.

119 RS + 79 native runtime description rows captured. These rows describe the
public classes; they do not prove every dynamic parameter has been exposed for
every mode. The complete SDK enum catalog below retains symbols absent in this
snapshot. No C4D 2026 host claim is made from a 2027 inspection.

A null DESC_DEFAULT means the description did not declare a default. Current
source value is an observation, not a substituted default. Declared ranges are
UI metadata, not a substitute for renderer validation or photometric formulas.
Custom URL/IES values inaccessible in Python remain unknown.

GetParameter returns Python int for LONG/Bool here; this cannot distinguish
C++ GeData DA_LONG from DA_LLONG. GeData has public GetType/GetInt64, and current
lux::Integer calls GetInt32 without checking type. L0b logs actual GeData types
at the exporter boundary. L0 diagnostics were subsequently built/installed; dedicated light mapping and host acceptance remain open.
RsConstant Int64 in maxon::Data was already corrected in .41 and is a different
API path. Unknown datatype must never silently become a diagnostic default.

Orslight=1036751 (SDK ge_prepass.h); all eight live RS objects report
CheckType(Olight)=False. Their type is REDSHIFT_LIGHT_TYPE=10000.
Olight=5102 uses LIGHT_TYPE=90002. A source-class check is not proof about its
evaluated cache. Dedicated source support is L1–L4.

[Raw rows and header hashes](light-parameters.json).

## Actual Untitled 2 inventory

| Object path | Object ID | Type parameter | Observed enum |
|---|---:|---:|---:|
| /RS Physical Sun | 1036751 | 10000 | 7 |
| /RS Portal Light | 1036751 | 10000 | 6 |
| /RS IES Light | 1036751 | 10000 | 5 |
| /RS Dome Light | 1036751 | 10000 | 4 |
| /RS Area Light | 1036751 | 10000 | 3 |
| /RS Infinite Light | 1036751 | 10000 | 0 |
| /RS Spot Light | 1036751 | 10000 | 2 |
| /RS Point Light | 1036751 | 10000 | 1 |

## native: runtime descriptions

| Parameter / SDK symbols | ID | Description type / Python type | Declared default | Declared min … max | Observed value |
|---|---:|---|---|---|---|
| Color / LIGHT_COLOR | 90000 | Color / Vector | unknown (not declared) | [-1.7976931348623157e+308, -1.7976931348623157e+308, -1.7976931348623157e+308] … [1.7976931348623157e+308, 1.7976931348623157e+308, 1.7976931348623157e+308] | [1, 1, 1] |
| Intensity / LIGHT_BRIGHTNESS | 90001 | REAL / Float / float | unknown (not declared) | -100000 … 100000 | 1 |
| Type / LIGHT_TYPE | 90002 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Shadow / LIGHT_SHADOWTYPE | 90003 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Visible Light / LIGHT_VLTYPE | 90004 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Noise / LIGHT_NOISETYPE | 90005 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Show Illumination / LIGHT_SHOWILLUMINATION | 90006 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Show Visible Light / LIGHT_SHOWVISIBLELIGHT | 90007 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Show Clipping / LIGHT_SHOWCLIPPING | 90008 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| No Illumination / LIGHT_NOLIGHTRADIATION | 90009 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Inner Angle / LIGHT_DETAILS_INNERANGLE | 90010 | REAL / Float / float | unknown (not declared) | 0 … 3.0543261909900767 | 0 |
| Outer Angle / LIGHT_DETAILS_OUTERANGLE | 90011 | REAL / Float / float | unknown (not declared) | 0 … 3.0543261909900767 | 0.5235987755982988 |
| Inner Radius / LIGHT_DETAILS_INNERRADIUS | 90012 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 0 |
| Outer Radius / LIGHT_DETAILS_OUTERRADIUS | 90013 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 100 |
| Falloff / LIGHT_DETAILS_FALLOFF | 90014 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Ambient Illumination / LIGHT_DETAILS_AMBIENT | 90015 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Use Inner Value / LIGHT_DETAILS_INNERCONE | 90018 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Use Gradient / LIGHT_DETAILS_USEINNERCOLOR | 90019 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Colored Edge Falloff / LIGHT_DETAILS_COLFALLOFF | 90020 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Contrast / LIGHT_DETAILS_CONTRAST | 90021 | REAL / Float / float | unknown (not declared) | -10 … 10 | 0 |
| Aspect Ratio / LIGHT_DETAILS_ASPECTRATIO | 90022 | REAL / Float / float | unknown (not declared) | 0.01 … 100 | 1 |
| Falloff Inner Radius / LIGHT_DETAILS_INNERDISTANCE | 90024 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 0 |
| Falloff Radius / Decay / LIGHT_DETAILS_OUTERDISTANCE | 90025 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 500 |
| Use Near Clipping / LIGHT_DETAILS_NEARCLIP | 90027 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Use Far Clipping / LIGHT_DETAILS_FARCLIP | 90028 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Near Clipping from / LIGHT_DETAILS_NEARFROM | 90029 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 0 |
| Near Clipping to / LIGHT_DETAILS_NEARTO | 90030 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 10 |
| Far Clipping from / LIGHT_DETAILS_FARFROM | 90031 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 90 |
| Far Clipping to / LIGHT_DETAILS_FARTO | 90032 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 100 |
| Separate Pass / LIGHT_DETAILS_SEPARATEPASS | 90033 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| GI Illumination / LIGHT_DETAILS_GI | 90034 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Path / LIGHT_PHOTOMETRIC_FILE | 90036 | Filename / str | unknown (not declared) | unknown (not declared) … unknown (not declared) |  |
| Units / LIGHT_PHOTOMETRIC_UNIT | 90037 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 1 |
| Use Temperature / LIGHT_TEMPERATURE | 90038 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Color Temperature / LIGHT_TEMPERATURE_MAIN | 90039 | REAL / Float / float | unknown (not declared) | 1000 … 10000 | 6500 |
| Photometric Data / LIGHT_PHOTOMETRIC_DATA | 90042 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Intensity / LIGHT_PHOTOMETRIC_INTENSITY | 90043 | REAL / Float / float | unknown (not declared) | 0 … 10000000 | 1000 |
| Photometric Size / LIGHT_PHOTOMETRIC_SIZE | 90044 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
|  / LIGHT_PHOTOMETRIC_PREVIEW | 90045 | 1001053 / BitmapButtonStruct | unknown (not declared) | unknown (not declared) … unknown (not declared) | <c4d.BitmapButtonStruct object at 0x00000118A0D4E740> |
| Photometric Intensity / LIGHT_PHOTOMETRIC_UNITS | 90046 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Surface Caustics / LIGHT_CAUSTIC_ENABLE | 91000 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Surface Energy / LIGHT_CAUSTIC_ENERGY | 91001 | REAL / Float / float | unknown (not declared) | 0 … 1000000000000000000 | 1 |
| Surface Photons / LIGHT_CAUSTIC_PHOTONS | 91002 | LONG / Int32 / int | unknown (not declared) | 10 … 10000000 | 10000 |
| Volume Caustics / LIGHT_VOLCAUSTIC_ENABLE | 91003 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Volume Energy / LIGHT_VOLCAUSTIC_ENERGY | 91004 | REAL / Float / float | unknown (not declared) | 0 … 1000000000000000000 | 1 |
| Volume Photons / LIGHT_VOLCAUSTIC_PHOTONS | 91005 | LONG / Int32 / int | unknown (not declared) | 10 … 2000000 | 10000 |
| Caustics Falloff / LIGHT_VOLCAUSTIC_FALLOFF | 91006 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Caustics Inner Distance / LIGHT_VOLCAUSTIC_INNERDISTANCE | 91007 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 0 |
| Caustics Outer Distance / LIGHT_VOLCAUSTIC_OUTERDISTANCE | 91008 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 1000 |
| Objects / LIGHT_EXCLUSION_LIST | 100000 | 1009290 / InExcludeData | unknown (not declared) | unknown (not declared) … unknown (not declared) | <c4d.InExcludeData object at 0x00000118905080C0> |
| Mode / LIGHT_EXCLUSION_MODE | 100001 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 1 |
| PyroCluster Illumination / LIGHT_PYROCLUSTER_ILLUMINATION | 100002 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| PyroCluster Shadow Casting / LIGHT_PYROCLUSTER_SHADOW | 100003 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Accuracy / LIGHT_SHADOW_ACCURACY | 100004 | REAL / Float / float | unknown (not declared) | 0 … 1 | 0.75 |
| Minimum Samples / LIGHT_SHADOW_MINSAMPLES | 100005 | LONG / Int32 / int | unknown (not declared) | 2 … 10000 | 8 |
| Maximum Samples / LIGHT_SHADOW_MAXSAMPLES | 100006 | LONG / Int32 / int | unknown (not declared) | 2 … 10000 | 100 |
| Z Direction Only / LIGHT_DETAILS_ONLYZ | 100007 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Size X / LIGHT_AREADETAILS_SIZEX | 100010 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 200 |
| Size Y / LIGHT_AREADETAILS_SIZEY | 100011 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 200 |
| Size Z / LIGHT_AREADETAILS_SIZEZ | 100012 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 200 |
| Object / LIGHT_AREADETAILS_OBJECT | 100014 | BaseListLink / NoneType | unknown (not declared) | unknown (not declared) … unknown (not declared) | unknown (not declared) |
| Area Shape / LIGHT_AREADETAILS_SHAPE | 100015 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 1 |
| Samples / LIGHT_AREADETAILS_SAMPLES | 100016 | LONG / Int32 / int | unknown (not declared) | 16 … 1000 | 40 |
| Add Grain (Slow) / LIGHT_AREADETAILS_ADDGRAIN | 100017 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Diffuse / LIGHT_DETAILS_DIFFUSE | 100018 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Specular / LIGHT_DETAILS_SPECULAR | 100019 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Shadow Caster / LIGHT_DETAILS_SHADOWCASTER | 100020 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Show in Render / LIGHT_AREADETAILS_SHOWINRENDER | 100021 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Show in Reflection / LIGHT_AREADETAILS_SHOWINREFLECTION | 100022 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Falloff Angle / LIGHT_AREADETAILS_FALLOFF_ANGLE | 100023 | REAL / Float / float | unknown (not declared) | 0 … 3.141592653589793 | 3.141592653589793 |
| Infinite Angle / LIGHT_AREADETAILS_INFINITE_ANGLE | 100024 | REAL / Float / float | unknown (not declared) | 0 … 1.5707963267948966 | 0.008726646259971648 |
| Color / LIGHT_DETAILS_GRADIENT | 100025 | 1000481 / Gradient | unknown (not declared) | unknown (not declared) … unknown (not declared) | <c4d.Gradient object at 0x00000118A0E62040> |
| VL Color / LIGHT_VISIBILITY_GRADIENT | 100026 | 1000481 / Gradient | unknown (not declared) | unknown (not declared) … unknown (not declared) | <c4d.Gradient object at 0x00000118A0D45CC0> |
| Shadow / LIGHT_SHADOWTYPE_VIRTUAL | 100027 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Visibility Multiplier / LIGHT_AREADETAILS_BRIGHTNESS | 100028 | REAL / Float / float | unknown (not declared) | 0 … 100000 | 1 |
| Export to Compositing / LIGHT_AFX | 100030 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Show in Specular / LIGHT_AREADETAILS_SHOWINSPECULAR | 100032 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Convert to Redshift / LIGHT_CONVERT_TO_REDSHIFT | 100033 | 8 / dict | unknown (not declared) | unknown (not declared) … unknown (not declared) | {'unavailable': 'AttributeError: Parameter value not accessible (object unknown in Python)'} |
| Show as Solid in Viewport / LIGHT_AREADETAILS_SHOWASSOLIDINVIEWPORT | 1038203 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |

Enum 90002 (Type): 0=Omni; 1=Spot; 3=Infinite; 8=Area; -1=; 2=Square Spot; 4=Parallel; 5=Parallel Spot; 6=Square Parallel Spot; -1=; 9=IES.

Enum 90003 (Shadow): 0=None; 1=Shadow Maps (Soft); 2=Raytraced (Hard); 3=Area.

Enum 90004 (Visible Light): 0=None; 1=Visible; 2=Volumetric; 3=Inverse Volumetric.

Enum 90005 (Noise): 0=None; 1=Illumination; 2=Visibility; 3=Both.

Enum 90014 (Falloff): 0=None; 10=Inverse Square (Physically Accurate); -1=; 8=Linear; 5=Step; 7=Inverse Square Clamped.

Enum 90037 (Units): 0=Lumen (lm); 1=Candela (cd).

Enum 91006 (Caustics Falloff): 0=None; 1=Linear; 2=Inverse; 3=Inverse Square; 4=Inverse Cubic; 5=Step.

Enum 100001 (Mode): 0=Include; 1=Exclude.

Enum 100015 (Area Shape): 0=Disc; 1=Rectangle; 7=Line; 2=Sphere; 3=Cylinder; 8=Cylinder (Perpendicular); 4=Cube; 5=Hemisphere; 6=Object / Spline.

Enum 100027 (Shadow): 0=None; 1=Shadow Maps (Soft); 2=Raytraced (Hard); 3=Area.

## rs: runtime descriptions

| Parameter / SDK symbols | ID | Description type / Python type | Declared default | Declared min … max | Observed value |
|---|---:|---|---|---|---|
| Type / REDSHIFT_LIGHT_TYPE | 10000 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 7 |
| Matte Shadow Illuminator / REDSHIFT_LIGHT_MATTE_SHADOW_ILLUMINATOR | 10004 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Diffuse / REDSHIFT_LIGHT_DIFFUSE_RAY_CONTRIBUTION_SCALE | 10005 | REAL / Float / float | unknown (not declared) | 0 … 100 | 1 |
| Volume / REDSHIFT_LIGHT_VOLUME_RAY_CONTRIBUTION_SCALE | 10007 | REAL / Float / float | unknown (not declared) | 0 … 100 | 1 |
| Volume Samples / REDSHIFT_LIGHT_VOLUME_NUM_SAMPLES | 10008 | LONG / Int32 / int | unknown (not declared) | 0 … 2147483647 | 16 |
| Cast Shadow / REDSHIFT_LIGHT_SHADOW | 10009 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Transparency / REDSHIFT_LIGHT_SHADOWTRANSPARENCY | 10010 | REAL / Float / float | unknown (not declared) | 0 … 1 | 0 |
| Softness / REDSHIFT_LIGHT_SAMPLINGOVERRIDES_SHADOWSAMPLESSCALE | 10011 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 1 |
| Samples / REDSHIFT_LIGHT_SAMPLINGOVERRIDES_NUMSHADOWSAMPLES | 10012 | LONG / Int32 / int | unknown (not declared) | 0 … 4096 | 8 |
| Softness Affects Gobo / REDSHIFT_LIGHT_SOFTNESS_AFFECTS_GOBO | 10013 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| GI Photons / REDSHIFT_LIGHT_GI_ENABLED | 10014 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Intensity / REDSHIFT_LIGHT_PHOTON_GI_INTENSITY_MULTIPLIER | 10015 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 1 |
| Photons / REDSHIFT_LIGHT_PHOTON_GI_NUM_PHOTONS | 10016 | LONG / Int32 / int | unknown (not declared) | 0 … 2147483647 | 100000 |
| Intensity / REDSHIFT_LIGHT_PHOTON_CAUSTICS_INTENSITY_MULTIPLIER | 10018 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 1 |
|  / REDSHIFT_LIGHT_PARENT | 10020 | BaseListLink / NoneType | unknown (not declared) | unknown (not declared) … unknown (not declared) | unknown (not declared) |
| Mode / REDSHIFT_LIGHT_EXCLUSION_MODE | 10021 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 1 |
| Objects / REDSHIFT_LIGHT_EXCLUSION_LIST | 10022 | 1009290 / InExcludeData | unknown (not declared) | unknown (not declared) … unknown (not declared) | <c4d.InExcludeData object at 0x00000119B2992AC0> |
| Illumination / REDSHIFT_LIGHT_PREVIEW | 10023 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Wireframe / REDSHIFT_LIGHT_SHOW_ILLUMINATION | 10024 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Illumination Adjustment / REDSHIFT_LIGHT_PREVIEW_INTENSITY_SCALE | 10025 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 1 |
| AOV Light Group / REDSHIFT_LIGHT_LIGHT_GROUP | 10027 | String / str | unknown (not declared) | unknown (not declared) … unknown (not declared) |  |
| Single Scattering / REDSHIFT_LIGHT_SINGLE_SCATTERING_RAY_CONTRIBUTION_SCALE | 10028 | REAL / Float / float | unknown (not declared) | 0 … 100 | 1 |
| Multiple Scattering / REDSHIFT_LIGHT_MULTIPLE_SCATTERING_RAY_CONTRIBUTION_SCALE | 10029 | REAL / Float / float | unknown (not declared) | 0 … 100 | 1 |
| Affected by Refraction / REDSHIFT_LIGHT_AFFECTED_BY_REFRACTION | 10030 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 1 |
| Global Illumination / REDSHIFT_LIGHT_INDIRECT_RAY_CONTRIBUTION_SCALE | 10031 | REAL / Float / float | unknown (not declared) | 0 … 100 | 1 |
| GI Max Trace Depth / REDSHIFT_LIGHT_INDIRECT_MAX_TRACE_DEPTH | 10032 | LONG / Int32 / int | unknown (not declared) | 0 … 255 | 255 |
| Blend Object Color / REDSHIFT_LIGHT_OBJECT_COLOR | 10033 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Reflection / REDSHIFT_LIGHT_REFLECTION_RAY_CONTRIBUTION_SCALE | 10034 | REAL / Float / float | unknown (not declared) | 0 … 100 | 1 |
| Transmission / REDSHIFT_LIGHT_TRANSMISSION_RAY_CONTRIBUTION_SCALE | 10035 | REAL / Float / float | unknown (not declared) | 0 … 100 | 1 |
| Toon Diffuse / REDSHIFT_LIGHT_TOON_DIFFUSE_RAY_CONTRIBUTION_SCALE | 10036 | REAL / Float / float | unknown (not declared) | 0 … 100 | 1 |
| Toon Reflection / REDSHIFT_LIGHT_TOON_REFLECTION_RAY_CONTRIBUTION_SCALE | 10037 | REAL / Float / float | unknown (not declared) | 0 … 100 | 1 |
| Toon Rim / REDSHIFT_LIGHT_TOON_RIM_RAY_CONTRIBUTION_SCALE | 10038 | REAL / Float / float | unknown (not declared) | 0 … 100 | 1 |
| Cast Caustics / REDSHIFT_LIGHT_CAUSTICS_MODE | 10039 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 1 |
| Override Refraction Shadows / REDSHIFT_LIGHT_CAUSTICS_OVERRIDE_REFRACTION_SHADOWS | 10040 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Photon Multiplier / REDSHIFT_LIGHT_PHOTON_CAUSTICS_PHOTON_MULTIPLIER | 10041 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 1 |
| Camera / REDSHIFT_LIGHT_CAMERA_RAY_CONTRIBUTION_SCALE | 10042 | REAL / Float / float | unknown (not declared) | 0 … 100 | 1 |
| Color / REDSHIFT_LIGHT_PHYSICAL_COLOR | 11000 | Color / Vector | unknown (not declared) | [-1.7976931348623157e+308, -1.7976931348623157e+308, -1.7976931348623157e+308] … [1.7976931348623157e+308, 1.7976931348623157e+308, 1.7976931348623157e+308] | [1, 1, 1] |
| Texture / REDSHIFT_LIGHT_PHYSICAL_TEXTURE | 11001 | 1036765 / dict | unknown (not declared) | unknown (not declared) … unknown (not declared) | {'unavailable': 'AttributeError: Parameter value not accessible (object unknown in Python)'} |
| Mode / REDSHIFT_LIGHT_PHYSICAL_COLORMODE | 11002 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Temperature (K) / REDSHIFT_LIGHT_PHYSICAL_TEMPERATURE | 11003 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 6500 |
| Intensity / REDSHIFT_LIGHT_PHYSICAL_INTENSITY | 11004 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 1 |
| Units / REDSHIFT_LIGHT_PHYSICAL_UNITSTYPE | 11005 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Luminous Efficacy (lm/W) / REDSHIFT_LIGHT_PHYSICAL_LUMENSPERWATT | 11006 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 17 |
| Decay / REDSHIFT_LIGHT_PHYSICAL_DECAYTYPE | 11007 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Start / REDSHIFT_LIGHT_PHYSICAL_FALLOFFSTART | 11008 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 0 |
| Stop / REDSHIFT_LIGHT_PHYSICAL_FALLOFFSTOP | 11009 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 100 |
| Area Shape / REDSHIFT_LIGHT_PHYSICAL_AREA_GEOMETRY | 11010 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Mesh / REDSHIFT_LIGHT_PHYSICAL_AREA_MESH | 11011 | BaseListLink / NoneType | unknown (not declared) | unknown (not declared) … unknown (not declared) | unknown (not declared) |
| Blocks Rays / REDSHIFT_LIGHT_PHYSICAL_AREA_VISIBLE_IN_RENDER | 11012 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Bi-Directional / REDSHIFT_LIGHT_PHYSICAL_AREA_BIDIRECTIONAL | 11013 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Normalize Intensity / REDSHIFT_LIGHT_PHYSICAL_AREA_NORMALIZE | 11014 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Light Samples / REDSHIFT_LIGHT_PHYSICAL_AREA_SAMPLES | 11015 | LONG / Int32 / int | unknown (not declared) | 0 … 2147483647 | 16 |
| Size X / REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEX | 11016 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 200 |
| Size Y / REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEY | 11017 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 200 |
| Size Z / REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEZ | 11018 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 200 |
| Cone Angle / REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_ANGLE | 11019 | REAL / Float / float | unknown (not declared) | 0.0017453292519943296 … 3.139847324337799 | 0.6981317007977318 |
| Falloff Angle / REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_FALLOFF_ANGLE | 11020 | REAL / Float / float | unknown (not declared) | 0 … 3.141592653589793 | 0.08726646259971647 |
| Falloff Curve / REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_FALLOFF_CURVE | 11021 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 0 |
| Exposure (EV) / REDSHIFT_LIGHT_PHYSICAL_EXPOSURE | 11022 | REAL / Float / float | unknown (not declared) | -32 … 32 | 0 |
| Spread / REDSHIFT_LIGHT_PHYSICAL_AREA_SPREAD | 11023 | REAL / Float / float | unknown (not declared) | 0 … 1 | 1 |
| Opacity / REDSHIFT_LIGHT_PHYSICAL_AREA_OPACITY | 11025 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 1 |
| Opacity Texture / REDSHIFT_LIGHT_PHYSICAL_AREA_OPACITY_TEXTURE | 11026 | 1036765 / dict | unknown (not declared) | unknown (not declared) … unknown (not declared) | {'unavailable': 'AttributeError: Parameter value not accessible (object unknown in Python)'} |
| Use Alpha from Color Texture / REDSHIFT_LIGHT_PHYSICAL_AREA_USE_ALPHA | 11027 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Texture / REDSHIFT_LIGHT_DOME_TEX0 | 12000 | 1036765 / dict | unknown (not declared) | unknown (not declared) … unknown (not declared) | {'unavailable': 'AttributeError: Parameter value not accessible (object unknown in Python)'} |
| Texture Type / REDSHIFT_LIGHT_DOME_ENVTYPE | 12001 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Gamma / REDSHIFT_LIGHT_DOME_TEX0_GAMMA | 12002 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 1 |
| Color / REDSHIFT_LIGHT_DOME_COLOR | 12003 | Color / Vector | unknown (not declared) | [-1.7976931348623157e+308, -1.7976931348623157e+308, -1.7976931348623157e+308] … [1.7976931348623157e+308, 1.7976931348623157e+308, 1.7976931348623157e+308] | [1, 1, 1] |
| Replace Alpha Channel / REDSHIFT_LIGHT_DOME_ALPHAREPLACEENABLE | 12005 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Alpha / REDSHIFT_LIGHT_DOME_ALPHAREPLACEVALUE | 12006 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 0 |
| Enabled / REDSHIFT_LIGHT_DOME_BACKPLATEENABLED | 12007 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Texture / REDSHIFT_LIGHT_DOME_TEX1 | 12008 | 1036765 / dict | unknown (not declared) | unknown (not declared) … unknown (not declared) | {'unavailable': 'AttributeError: Parameter value not accessible (object unknown in Python)'} |
| Gamma / REDSHIFT_LIGHT_DOME_TEX1_GAMMA | 12009 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 1 |
| Aspect Ratio / REDSHIFT_LIGHT_DOME_BACKPLATEASPECT | 12011 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Camera Exposure Compensation / REDSHIFT_LIGHT_DOME_APPLYEXPOSURECOMPENSATION | 12012 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Flip Horizontal / REDSHIFT_LIGHT_DOME_FLIP_HORIZONTAL | 12013 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Exposure (EV) / REDSHIFT_LIGHT_DOME_EXPOSURE0 | 12015 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 0 |
| Hue / REDSHIFT_LIGHT_DOME_HUE0 | 12016 | REAL / Float / float | unknown (not declared) | 0 … 360 | 0 |
| Saturation / REDSHIFT_LIGHT_DOME_SATURATION0 | 12017 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 100 |
| Exposure (EV) / REDSHIFT_LIGHT_DOME_EXPOSURE1 | 12018 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 0 |
| Hue / REDSHIFT_LIGHT_DOME_HUE1 | 12019 | REAL / Float / float | unknown (not declared) | 0 … 360 | 0 |
| Saturation / REDSHIFT_LIGHT_DOME_SATURATION1 | 12020 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 100 |
| Samples / REDSHIFT_LIGHT_DOME_SAMPLES | 12021 | LONG / Int32 / int | unknown (not declared) | 0 … 2147483647 | 64 |
| Intensity / REDSHIFT_LIGHT_DOME_MULTIPLIER | 12024 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 1 |
| Rotate on Horizon / REDSHIFT_LIGHT_DOME_ROTATE_ON_HORIZON | 12026 | REAL / Float / float | unknown (not declared) | -1745329251994329600 … 1745329251994329600 | 0 |
| Map Source /  | 12027 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Map Shader /  | 12028 | BaseListLink / NoneType | unknown (not declared) | unknown (not declared) … unknown (not declared) | unknown (not declared) |
| IES Profile / REDSHIFT_LIGHT_IES_PROFILE | 13000 | 1036765 / dict | unknown (not declared) | unknown (not declared) … unknown (not declared) | {'unavailable': 'AttributeError: Parameter value not accessible (object unknown in Python)'} |
| Color / REDSHIFT_LIGHT_IES_COLOR | 13001 | Color / Vector | unknown (not declared) | [-1.7976931348623157e+308, -1.7976931348623157e+308, -1.7976931348623157e+308] … [1.7976931348623157e+308, 1.7976931348623157e+308, 1.7976931348623157e+308] | [1, 1, 1] |
| Temperature (K) / REDSHIFT_LIGHT_IES_TEMPERATURE | 13002 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 6500 |
| Mode / REDSHIFT_LIGHT_IES_COLORMODE | 13003 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Intensity Multiplier / REDSHIFT_LIGHT_IES_MULTIPLIER | 13004 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 1 |
| Exposure (EV) / REDSHIFT_LIGHT_IES_EXPOSURE | 13005 | REAL / Float / float | unknown (not declared) | -32 … 32 | 0 |
| Intensity /  | 13006 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 0 |
| Unit /  | 13007 | LONG / Int32 / int | 1 | -2147483648 … 2147483647 | 1 |
| Mode /  | 13008 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Size X / REDSHIFT_LIGHT_PORTAL_SIZEX | 14000 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 100 |
| Size Y / REDSHIFT_LIGHT_PORTAL_SIZEY | 14001 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 100 |
| Intensity / REDSHIFT_LIGHT_PORTAL_MULTIPLIER | 14002 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 1 |
| Tint Color / REDSHIFT_LIGHT_PORTAL_TINT_COLOR | 14003 | Color / Vector | unknown (not declared) | [-1.7976931348623157e+308, -1.7976931348623157e+308, -1.7976931348623157e+308] … [1.7976931348623157e+308, 1.7976931348623157e+308, 1.7976931348623157e+308] | [1, 1, 1] |
| Transparency / REDSHIFT_LIGHT_PORTAL_TRANSPARENCY | 14004 | Color / Vector | unknown (not declared) | [-1.7976931348623157e+308, -1.7976931348623157e+308, -1.7976931348623157e+308] … [1.7976931348623157e+308, 1.7976931348623157e+308, 1.7976931348623157e+308] | [1, 1, 1] |
| Samples / REDSHIFT_LIGHT_PORTAL_SAMPLES | 14005 | LONG / Int32 / float | unknown (not declared) | 0 … 2147483647 | 16 |
| Custom Environment / REDSHIFT_LIGHT_PORTAL_ENVIRONMENT_SHADER | 14006 | BaseListLink / NoneType | unknown (not declared) | unknown (not declared) … unknown (not declared) | unknown (not declared) |
| Exposure (EV) / REDSHIFT_LIGHT_PORTAL_EXPOSURE | 14007 | REAL / Float / float | unknown (not declared) | -32 … 32 | 0 |
| Spread / REDSHIFT_LIGHT_PORTAL_SPREAD | 14008 | REAL / Float / float | unknown (not declared) | 0 … 1 | 1 |
| Intensity / REDSHIFT_LIGHT_PHYSICALSUN_MULTIPLIER | 15000 | REAL / Float / float | unknown (not declared) | 0 … 100000000000000000000 | 1 |
| Non-Physical Intensity / REDSHIFT_LIGHT_PHYSICALSUN_USENONPHYSICALINTENSITY | 15001 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Sun Disc Scale / REDSHIFT_LIGHT_PHYSICALSUN_SUN_DISK_SCALE | 15002 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 1 |
| Turbidity / REDSHIFT_LIGHT_PHYSICALSUN_HAZE | 15003 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 2 |
| Ozone / REDSHIFT_LIGHT_PHYSICALSUN_OZONE | 15004 | REAL / Float / float | unknown (not declared) | 0 … 1 | 0.35 |
| Horizon Height / REDSHIFT_LIGHT_PHYSICALSUN_HORIZON_HEIGHT | 15005 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 0 |
| Red-Blue Shift / REDSHIFT_LIGHT_PHYSICALSUN_REDBLUESHIFT | 15006 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 0 |
| Saturation / REDSHIFT_LIGHT_PHYSICALSUN_SATURATION | 15007 | REAL / Float / float | unknown (not declared) | -100000000000000000000 … 100000000000000000000 | 1 |
| Model / REDSHIFT_LIGHT_PHYSICALSUN_MODEL | 15008 | LONG / Int32 / int | unknown (not declared) | -2147483648 … 2147483647 | 0 |
| Tint / REDSHIFT_LIGHT_PHYSICALSUN_TINT | 15009 | Color / Vector | unknown (not declared) | [-1.7976931348623157e+308, -1.7976931348623157e+308, -1.7976931348623157e+308] … [1.7976931348623157e+308, 1.7976931348623157e+308, 1.7976931348623157e+308] | [1, 1, 1] |
| Saturation Affects Color Adjustments / REDSHIFT_LIGHT_PHYSICALSUN_SATURATION_AFFECTS_COLOR_ADJUSTMENTS | 15010 | Bool description / int | unknown (not declared) | 0 … 1 | 1 |
| Non-Area Light Intensity / REDSHIFT_LIGHT_LEGACY_NON_AREA_LIGHT_INTENSITY | 16000 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Soft Shadow Technique / REDSHIFT_LIGHT_LEGACY_SOFT_SHADOW_TECHNIQUE | 16001 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| Spread Intensity / REDSHIFT_LIGHT_LEGACY_SPREAD_INTENSITY | 16003 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |
| UV Computation / REDSHIFT_LIGHT_LEGACY_UV_COMPUTATION | 16004 | Bool description / int | unknown (not declared) | 0 … 1 | 0 |

Enum 10000 (Type): 1=Point; 2=Spot; 0=Infinite; -1=; 3=Area; 4=Dome; 5=Photometric IES; -1=; 6=Portal; 7=Physical Sun.

Enum 10021 (Mode): 0=Include; 1=Exclude.

Enum 10030 (Affected by Refraction): 0=Never; 1=Auto; 2=Always.

Enum 10039 (Cast Caustics): 0=Off; 1=Render Settings; 2=On.

Enum 11002 (Mode): 0=Color; 1=Temperature; 2=Color and Temperature.

Enum 11005 (Units): 0=Image; 1=Lumens (lm); 2=Nits (cd/m^2); 3=Watts (W); 4=Radiance (W/sr/m^2); 5=Candelas (cd); 6=Luminous Exitance (lm/m^2).

Enum 11007 (Decay): 1=None; 2=Linear; 0=Quadratic.

Enum 11010 (Area Shape): 0=Rectangle; 1=Disc; 2=Sphere; 3=Cylinder; 4=Mesh.

Enum 12001 (Texture Type): 0=Spherical; 1=Hemispherical; 2=Mirror Ball; 3=Angular.

Enum 12011 (Aspect Ratio): 0=Texture; 1=Render.

Enum 12027 (Map Source): 0=Texture; 1=Shader.

Enum 13003 (Mode): 0=Color; 1=Temperature.

Enum 13007 (Unit): 1=Lumens (lm); 5=Candelas (cd).

Enum 13008 (Mode): 0=From IES File; 1=Override.

Enum 15008 (Model): 0=PRG Clear Sky; 1=Legacy.

## Complete pinned SDK symbol catalog

Includes parameter/group IDs and enum alternatives; low enum values are not
independent parameter IDs. Symbols missing from the runtime table have unknown
live default/range/type in this capture. Numeric values parsed from headers,
never guessed from names.

### native

| Symbol | Header value |
|---|---:|
| LIGHT_COLOR | 90000 |
| LIGHT_BRIGHTNESS | 90001 |
| LIGHT_TYPE | 90002 |
| LIGHT_TYPE_OMNI | 0 |
| LIGHT_TYPE_SPOT | 1 |
| LIGHT_TYPE_SPOTRECT | 2 |
| LIGHT_TYPE_DISTANT | 3 |
| LIGHT_TYPE_PARALLEL | 4 |
| LIGHT_TYPE_PARSPOT | 5 |
| LIGHT_TYPE_PARSPOTRECT | 6 |
| LIGHT_TYPE_TUBE | 7 |
| LIGHT_TYPE_AREA | 8 |
| LIGHT_TYPE_PHOTOMETRIC | 9 |
| LIGHT_SHADOWTYPE | 90003 |
| LIGHT_SHADOWTYPE_NONE | 0 |
| LIGHT_SHADOWTYPE_SOFT | 1 |
| LIGHT_SHADOWTYPE_HARD | 2 |
| LIGHT_SHADOWTYPE_AREA | 3 |
| LIGHT_VLTYPE | 90004 |
| LIGHT_VLTYPE_NONE | 0 |
| LIGHT_VLTYPE_VISIBLE | 1 |
| LIGHT_VLTYPE_VOLUMETRIC | 2 |
| LIGHT_VLTYPE_INVERSEVOLUMETRIC | 3 |
| LIGHT_NOISETYPE | 90005 |
| LIGHT_NOISETYPE_NONE | 0 |
| LIGHT_NOISETYPE_ILLUM | 1 |
| LIGHT_NOISETYPE_VISIBLE | 2 |
| LIGHT_NOISETYPE_BOTH | 3 |
| LIGHT_SHOWILLUMINATION | 90006 |
| LIGHT_SHOWVISIBLELIGHT | 90007 |
| LIGHT_SHOWCLIPPING | 90008 |
| LIGHT_NOLIGHTRADIATION | 90009 |
| LIGHT_MEMORYREQUIREMENT | 1000 |
| LIGHT_RENDERTIME | 1001 |
| LIGHT_SHADOW_MAPSIZE | 1002 |
| LIGHT_SHADOW_MAPSIZE_250 | 0 |
| LIGHT_SHADOW_MAPSIZE_500 | 1 |
| LIGHT_SHADOW_MAPSIZE_750 | 2 |
| LIGHT_SHADOW_MAPSIZE_1000 | 3 |
| LIGHT_SHADOW_MAPSIZE_1250 | 4 |
| LIGHT_SHADOW_MAPSIZE_1500 | 5 |
| LIGHT_SHADOW_MAPSIZE_1750 | 6 |
| LIGHT_SHADOW_MAPSIZE_2000 | 7 |
| LIGHT_SHADOW_MAPSIZE_USER | 8 |
| LIGHT_SHADOW_MEMUSAGE | 1003 |
| LIGHT_LENSEFFECTS_REFL_EDIT | 1005 |
| LIGHT_LENSEFFECTS_PREVIEW | 1006 |
| LIGHT_NOISE_PREVIEW | 1007 |
| LIGHT_DETAILS_INNERANGLE | 90010 |
| LIGHT_DETAILS_OUTERANGLE | 90011 |
| LIGHT_DETAILS_INNERRADIUS | 90012 |
| LIGHT_DETAILS_OUTERRADIUS | 90013 |
| LIGHT_DETAILS_FALLOFF | 90014 |
| LIGHT_DETAILS_FALLOFF_NONE | 0 |
| LIGHT_DETAILS_FALLOFF_STEP | 5 |
| LIGHT_DETAILS_FALLOFF_INVERSE_CLAMPED | 6 |
| LIGHT_DETAILS_FALLOFF_INVERSESQUARE_CLAMPED | 7 |
| LIGHT_DETAILS_FALLOFF_LINEAR | 8 |
| LIGHT_DETAILS_FALLOFF_INVERSE | 9 |
| LIGHT_DETAILS_FALLOFF_INVERSESQUARE | 10 |
| LIGHT_DETAILS_AMBIENT | 90015 |
| LIGHT_DETAILS_INNERCONE | 90018 |
| LIGHT_DETAILS_USEINNERCOLOR | 90019 |
| LIGHT_DETAILS_COLFALLOFF | 90020 |
| LIGHT_DETAILS_CONTRAST | 90021 |
| LIGHT_DETAILS_ASPECTRATIO | 90022 |
| LIGHT_DETAILS_INNERDISTANCE | 90024 |
| LIGHT_DETAILS_OUTERDISTANCE | 90025 |
| LIGHT_DETAILS_NEARCLIP | 90027 |
| LIGHT_DETAILS_FARCLIP | 90028 |
| LIGHT_DETAILS_NEARFROM | 90029 |
| LIGHT_DETAILS_NEARTO | 90030 |
| LIGHT_DETAILS_FARFROM | 90031 |
| LIGHT_DETAILS_FARTO | 90032 |
| LIGHT_DETAILS_SEPARATEPASS | 90033 |
| LIGHT_DETAILS_GI | 90034 |
| LIGHT_DETAILS_SKY_COLOR | 90035 |
| LIGHT_TEMPERATURE | 90038 |
| LIGHT_TEMPERATURE_MAIN | 90039 |
| LIGHT_ICONCOL_IS_DEPRECATED | 90041 |
| LIGHT_VISIBILITY_CUSTOMCOLORS | 70000 |
| LIGHT_VISIBILITY_USEFALLOFF | 70001 |
| LIGHT_VISIBILITY_USEEDGEFALLOFF | 70002 |
| LIGHT_VISIBILITY_COLOREDEDGEFALLOFF | 70003 |
| LIGHT_VISIBILITY_FALLOFF | 70004 |
| LIGHT_VISIBILITY_EDGEFALLOFF | 70005 |
| LIGHT_VISIBILITY_DITHERING | 70006 |
| LIGHT_VISIBILITY_INNERCOLOR_EX | 70007 |
| LIGHT_VISIBILITY_OUTERCOLOR_EX | 70008 |
| LIGHT_VISIBILITY_INNERDISTANCE | 70009 |
| LIGHT_VISIBILITY_BRIGHTNESS | 70019 |
| LIGHT_VISIBILITY_SAMPLEDISTANCE | 70020 |
| LIGHT_VISIBILITY_DUST | 70021 |
| LIGHT_VISIBILITY_ADDITIVE | 70022 |
| LIGHT_VISIBILITY_ADAPTBRIGHTNESS | 70023 |
| LIGHT_VISIBILITY_OUTERDISTANCE | 70027 |
| LIGHT_VISIBILITY_OUTERDISTANCEREL | 70028 |
| LIGHT_SHADOW_RELATIVEBIAS | 50000 |
| LIGHT_SHADOW_DENSITY | 50001 |
| LIGHT_SHADOW_PARALLELWIDTH | 50002 |
| LIGHT_SHADOW_CONEANGLE | 50003 |
| LIGHT_SHADOW_AREAWIDTH | 50004 |
| LIGHT_SHADOW_MAPSIZEX | 50005 |
| LIGHT_SHADOW_MAPSIZEY | 50006 |
| LIGHT_SHADOW_SAMPLERADIUS | 50007 |
| LIGHT_SHADOW_TRANSPARENCY | 50008 |
| LIGHT_SHADOW_ABSOLUTE | 50009 |
| LIGHT_SHADOW_OUTLINE | 50010 |
| LIGHT_SHADOW_USECONE | 50011 |
| LIGHT_SHADOW_SOFTCONE | 50012 |
| LIGHT_SHADOW_COLOR | 50013 |
| LIGHT_SHADOW_CLIPINFLUENCE | 50015 |
| LIGHT_SHADOW_ABSOLUTEBIAS | 50016 |
| LIGHT_SHADOW_HIGHQUALITY | 50017 |
| LIGHT_SHADOW_SAMPLEBOOST | 50018 |
| LIGHT_SHADOW_SAMPLEBOOST_NONE | 0 |
| LIGHT_SHADOW_SAMPLEBOOST_2 | 1 |
| LIGHT_SHADOW_SAMPLEBOOST_4 | 2 |
| LIGHT_SHADOW_SAMPLEBOOST_8 | 3 |
| LIGHT_PHOTOMETRIC_FILE | 90036 |
| LIGHT_PHOTOMETRIC_DATA | 90042 |
| LIGHT_PHOTOMETRIC_INTENSITY | 90043 |
| LIGHT_PHOTOMETRIC_SIZE | 90044 |
| LIGHT_PHOTOMETRIC_PREVIEW | 90045 |
| LIGHT_PHOTOMETRIC_UNITS | 90046 |
| LIGHT_PHOTOMETRIC_UNIT | 90037 |
| LIGHT_PHOTOMETRIC_UNIT_LUMEN | 0 |
| LIGHT_PHOTOMETRIC_UNIT_CANDELA | 1 |
| LIGHT_PHOTOMETRIC_UNIT_LUX | 2 |
| LIGHT_PHOTOMETRIC_INFO_MANUFAC | 90050 |
| LIGHT_PHOTOMETRIC_INFO_LUMCAT | 90051 |
| LIGHT_PHOTOMETRIC_INFO_LUMINAIRE | 90052 |
| LIGHT_PHOTOMETRIC_INFO_LAMPCAT | 90053 |
| LIGHT_PHOTOMETRIC_INFO_LAMP | 90054 |
| LIGHT_CAUSTIC_ENABLE | 91000 |
| LIGHT_CAUSTIC_ENERGY | 91001 |
| LIGHT_CAUSTIC_PHOTONS | 91002 |
| LIGHT_VOLCAUSTIC_ENABLE | 91003 |
| LIGHT_VOLCAUSTIC_ENERGY | 91004 |
| LIGHT_VOLCAUSTIC_PHOTONS | 91005 |
| LIGHT_VOLCAUSTIC_FALLOFF | 91006 |
| LIGHT_VOLCAUSTIC_FALLOFF_NONE | 0 |
| LIGHT_VOLCAUSTIC_FALLOFF_LINEAR | 1 |
| LIGHT_VOLCAUSTIC_FALLOFF_INVERSE | 2 |
| LIGHT_VOLCAUSTIC_FALLOFF_INVERSESQUARE | 3 |
| LIGHT_VOLCAUSTIC_FALLOFF_INVERSECUBIC | 4 |
| LIGHT_VOLCAUSTIC_FALLOFF_STEP | 5 |
| LIGHT_VOLCAUSTIC_INNERDISTANCE | 91007 |
| LIGHT_VOLCAUSTIC_OUTERDISTANCE | 91008 |
| LIGHT_NOISE_TYPE | 60000 |
| LIGHT_NOISE_TYPE_NOISE | 0 |
| LIGHT_NOISE_TYPE_SOFTTURBULENCE | 1 |
| LIGHT_NOISE_HARDTURBULENCE | 2 |
| LIGHT_NOISE_WAVYTURBULENCE | 3 |
| LIGHT_NOISE_OCTAVES | 60001 |
| LIGHT_NOISE_VELOCITY | 60002 |
| LIGHT_NOISE_BRIGHTNESS | 60006 |
| LIGHT_NOISE_CONTRAST | 60004 |
| LIGHT_NOISE_LOCAL | 60008 |
| LIGHT_NOISE_SCALE | 60009 |
| LIGHT_NOISE_SCALEILLUMINATION | 60003 |
| LIGHT_NOISE_WIND | 60007 |
| LIGHT_NOISE_WINDVELOCITY | 60005 |
| LIGHT_LENSEFFECTS_GLOWSV | 80000 |
| LIGHT_LENSEFFECTS_REFLSV | 80001 |
| LIGHT_LENSEFFECTS_GLOWSTRENGTH | 80002 |
| LIGHT_LENSEFFECTS_REFLSTRENGTH | 80003 |
| LIGHT_LENSEFFECTS_SCALE | 80004 |
| LIGHT_LENSEFFECTS_ROTATION | 80005 |
| LIGHT_LENSEFFECTS_REFERENCE | 80006 |
| LIGHT_LENSEFFECTS_USELIGHTPARAMETER | 80007 |
| LIGHT_LENSEFFECTS_FADEBEHINDOBJECT | 80008 |
| LIGHT_LENSEFFECTS_FADEAPPROACHINGOBJECT | 80009 |
| LIGHT_LENSEFFECTS_FADENEARBORDER | 80010 |
| LIGHT_LENSEFFECTS_SCALEGLOW | 80011 |
| LIGHT_LENSEFFECTS_SCALEREFLEXES | 80012 |
| LIGHT_LENSEFFECTS_LENSGLOW | 80014 |
| LIGHT_LENSEFFECTS_LENSGLOW_INACTIVE | 0 |
| LIGHT_LENSEFFECTS_LENSGLOW_CUSTOM | 1 |
| LIGHT_LENSEFFECTS_LENSGLOW_DEFAULT | 2 |
| LIGHT_LENSEFFECTS_LENSGLOW_CINEMAR4 | 3 |
| LIGHT_LENSEFFECTS_LENSGLOW_WIDEANGLE | 4 |
| LIGHT_LENSEFFECTS_LENSGLOW_ZOOM | 5 |
| LIGHT_LENSEFFECTS_LENSGLOW_HI8 | 6 |
| LIGHT_LENSEFFECTS_LENSGLOW_CAMCORDER | 7 |
| LIGHT_LENSEFFECTS_LENSGLOW_SEARCHLIGHT | 8 |
| LIGHT_LENSEFFECTS_LENSGLOW_ARTIFACT | 9 |
| LIGHT_LENSEFFECTS_LENSGLOW_STAR1 | 10 |
| LIGHT_LENSEFFECTS_LENSGLOW_STAR2 | 11 |
| LIGHT_LENSEFFECTS_LENSGLOW_STAR3 | 12 |
| LIGHT_LENSEFFECTS_LENSGLOW_PURPLE | 13 |
| LIGHT_LENSEFFECTS_LENSGLOW_FLASHLIGHT | 14 |
| LIGHT_LENSEFFECTS_LENSGLOW_SUN1 | 15 |
| LIGHT_LENSEFFECTS_LENSGLOW_SUN2 | 16 |
| LIGHT_LENSEFFECTS_LENSGLOW_GREY | 17 |
| LIGHT_LENSEFFECTS_LENSGLOW_BLUE1 | 18 |
| LIGHT_LENSEFFECTS_LENSGLOW_BLUE2 | 19 |
| LIGHT_LENSEFFECTS_LENSGLOW_RED | 20 |
| LIGHT_LENSEFFECTS_LENSGLOW_YELLOWGREEN1 | 21 |
| LIGHT_LENSEFFECTS_LENSGLOW_YELLOWGREEN2 | 22 |
| LIGHT_LENSEFFECTS_LENSGLOW_CANDLE | 23 |
| LIGHT_LENSEFFECTS_LENSREFL | 80015 |
| LIGHT_LENSEFFECTS_LENSREFL_INACTIVE | 0 |
| LIGHT_LENSEFFECTS_LENSREFL_CUSTOM | 1 |
| LIGHT_LENSEFFECTS_LENSREFL_DEFAULT | 2 |
| LIGHT_LENSEFFECTS_LENSREFL_CINEMAR4 | 3 |
| LIGHT_LENSEFFECTS_LENSREFL_WIDEANGLE | 4 |
| LIGHT_LENSEFFECTS_LENSREFL_ZOOM | 5 |
| LIGHT_LENSEFFECTS_LENSREFL_HI8 | 6 |
| LIGHT_LENSEFFECTS_LENSREFL_CAMCORDER | 7 |
| LIGHT_LENSEFFECTS_LENSREFL_SEARCHLIGHT | 8 |
| LIGHT_LENSEFFECTS_LENSREFL_ARTIFACT | 9 |
| LIGHT_LENSEFFECTS_LENSREFL_STAR1 | 10 |
| LIGHT_LENSEFFECTS_LENSREFL_STAR2 | 11 |
| LIGHT_LENSEFFECTS_LENSREFL_STAR3 | 12 |
| LIGHT_LENSEFFECTS_LENSREFL_PURPLE | 13 |
| LIGHT_LENSEFFECTS_LENSREFL_FLASHLIGHT1 | 14 |
| LIGHT_LENSEFFECTS_LENSREFL_FLASHLIGHT2 | 15 |
| LIGHT_LENSEFFECTS_LENSREFL_FLASHLIGHT3 | 16 |
| LIGHT_LENSEFFECTS_GLOW | 80016 |
| LIGHT_LENSEFFECTS_LENSCOUNT | 80013 |
| LIGHT_LENS_POS | 10000 |
| LIGHT_LENS_SIZE | 10001 |
| LIGHT_LENS_COL | 10002 |
| LIGHT_LENS_TYPE | 10003 |
| LIGHT_GROUP_DETAILS | 1010 |
| LIGHT_GROUP_VISIBILITY | 1011 |
| LIGHT_GROUP_SHADOW | 1012 |
| LIGHT_GROUP_CAUSTICS | 1013 |
| LIGHT_GROUP_NOISE | 1014 |
| LIGHT_GROUP_LENSEFFECTS | 1015 |
| LIGHT_GROUP_EXCLUSION | 1016 |
| LIGHT_GROUP_GENERAL | 1017 |
| LIGHT_GROUP_PHOTOMETRIC | 1018 |
| LIGHT_GROUP_PHOTOMETRIC_INFO | 1019 |
| LIGHT_EXCLUSION_LIST | 100000 |
| LIGHT_EXCLUSION_MODE | 100001 |
| LIGHT_EXCLUSION_MODE_INCLUDE | 0 |
| LIGHT_EXCLUSION_MODE_EXCLUDE | 1 |
| LIGHT_PYROCLUSTER_ILLUMINATION | 100002 |
| LIGHT_PYROCLUSTER_SHADOW | 100003 |
| LIGHT_SHADOW_ACCURACY | 100004 |
| LIGHT_SHADOW_MINSAMPLES | 100005 |
| LIGHT_SHADOW_MAXSAMPLES | 100006 |
| LIGHT_DETAILS_ONLYZ | 100007 |
| LIGHT_AREADETAILS | 100009 |
| LIGHT_AREADETAILS_SIZEX | 100010 |
| LIGHT_AREADETAILS_SIZEY | 100011 |
| LIGHT_AREADETAILS_SIZEZ | 100012 |
| LIGHT_AREADETAILS_OBJECT | 100014 |
| LIGHT_AREADETAILS_SHAPE | 100015 |
| LIGHT_AREADETAILS_SHAPE_DISC | 0 |
| LIGHT_AREADETAILS_SHAPE_RECTANGLE | 1 |
| LIGHT_AREADETAILS_SHAPE_SPHERE | 2 |
| LIGHT_AREADETAILS_SHAPE_CYLINDER | 3 |
| LIGHT_AREADETAILS_SHAPE_CUBE | 4 |
| LIGHT_AREADETAILS_SHAPE_HEMISPHERE | 5 |
| LIGHT_AREADETAILS_SHAPE_OBJECT | 6 |
| LIGHT_AREADETAILS_SHAPE_LINE | 7 |
| LIGHT_AREADETAILS_SHAPE_PCYLINDER | 8 |
| LIGHT_AREADETAILS_SAMPLES | 100016 |
| LIGHT_AREADETAILS_ADDGRAIN | 100017 |
| LIGHT_DETAILS_DIFFUSE | 100018 |
| LIGHT_DETAILS_SPECULAR | 100019 |
| LIGHT_DETAILS_SHADOWCASTER | 100020 |
| LIGHT_AREADETAILS_SHOWINRENDER | 100021 |
| LIGHT_AREADETAILS_SHOWINREFLECTION | 100022 |
| LIGHT_AREADETAILS_FALLOFF_ANGLE | 100023 |
| LIGHT_AREADETAILS_INFINITE_ANGLE | 100024 |
| LIGHT_DETAILS_GRADIENT | 100025 |
| LIGHT_VISIBILITY_GRADIENT | 100026 |
| LIGHT_SHADOWTYPE_VIRTUAL | 100027 |
| LIGHT_AREADETAILS_BRIGHTNESS | 100028 |
| LIGHT_AREADETAILS_LOCK_NOISE_EX | 100029 |
| LIGHT_AFX | 100030 |
| LIGHT_SUN_GI_FLAG | 100031 |
| LIGHT_AREADETAILS_SHOWINSPECULAR | 100032 |
| LIGHT_AREADETAILS_SHOWASSOLIDINVIEWPORT | 1038203 |
| LIGHT_INC | 100 |
| LIGHT_CONVERT_TO_REDSHIFT | 100033 |
| ID_BASELIST_ICON_COLORIZE_MODE_LIGHTCOLOR | 2 |
| LIGHT_END_ | 3 |
### rs

| Symbol | Header value |
|---|---:|
| REDSHIFT_LIGHT_TYPE | 10000 |
| REDSHIFT_LIGHT_ON_UNUSED | 10001 |
| REDSHIFT_LIGHT_AFFECTS_DIFFUSE_DEPRECATED | 10002 |
| REDSHIFT_LIGHT_AFFECTS_SPECULAR_DEPRECATED | 10003 |
| REDSHIFT_LIGHT_MATTE_SHADOW_ILLUMINATOR | 10004 |
| REDSHIFT_LIGHT_DIFFUSE_RAY_CONTRIBUTION_SCALE | 10005 |
| REDSHIFT_LIGHT_GLOSSY_RAY_CONTRIBUTION_SCALE_DEPRECATED | 10006 |
| REDSHIFT_LIGHT_VOLUME_RAY_CONTRIBUTION_SCALE | 10007 |
| REDSHIFT_LIGHT_VOLUME_NUM_SAMPLES | 10008 |
| REDSHIFT_LIGHT_SHADOW | 10009 |
| REDSHIFT_LIGHT_SHADOWTRANSPARENCY | 10010 |
| REDSHIFT_LIGHT_SAMPLINGOVERRIDES_SHADOWSAMPLESSCALE | 10011 |
| REDSHIFT_LIGHT_SAMPLINGOVERRIDES_NUMSHADOWSAMPLES | 10012 |
| REDSHIFT_LIGHT_SOFTNESS_AFFECTS_GOBO | 10013 |
| REDSHIFT_LIGHT_GI_ENABLED | 10014 |
| REDSHIFT_LIGHT_PHOTON_GI_INTENSITY_MULTIPLIER | 10015 |
| REDSHIFT_LIGHT_PHOTON_GI_NUM_PHOTONS | 10016 |
| REDSHIFT_LIGHT_CAUSTICS_ENABLED | 10017 |
| REDSHIFT_LIGHT_PHOTON_CAUSTICS_INTENSITY_MULTIPLIER | 10018 |
| REDSHIFT_LIGHT_PHOTON_CAUSTICS_NUM_PHOTONS | 10019 |
| REDSHIFT_LIGHT_PARENT | 10020 |
| REDSHIFT_LIGHT_EXCLUSION_MODE | 10021 |
| REDSHIFT_LIGHT_EXCLUSION_LIST | 10022 |
| REDSHIFT_LIGHT_PREVIEW | 10023 |
| REDSHIFT_LIGHT_SHOW_ILLUMINATION | 10024 |
| REDSHIFT_LIGHT_PREVIEW_INTENSITY_SCALE | 10025 |
| REDSHIFT_LIGHT_SHADER | 10026 |
| REDSHIFT_LIGHT_LIGHT_GROUP | 10027 |
| REDSHIFT_LIGHT_SINGLE_SCATTERING_RAY_CONTRIBUTION_SCALE | 10028 |
| REDSHIFT_LIGHT_MULTIPLE_SCATTERING_RAY_CONTRIBUTION_SCALE | 10029 |
| REDSHIFT_LIGHT_AFFECTED_BY_REFRACTION | 10030 |
| REDSHIFT_LIGHT_INDIRECT_RAY_CONTRIBUTION_SCALE | 10031 |
| REDSHIFT_LIGHT_INDIRECT_MAX_TRACE_DEPTH | 10032 |
| REDSHIFT_LIGHT_OBJECT_COLOR | 10033 |
| REDSHIFT_LIGHT_REFLECTION_RAY_CONTRIBUTION_SCALE | 10034 |
| REDSHIFT_LIGHT_TRANSMISSION_RAY_CONTRIBUTION_SCALE | 10035 |
| REDSHIFT_LIGHT_TOON_DIFFUSE_RAY_CONTRIBUTION_SCALE | 10036 |
| REDSHIFT_LIGHT_TOON_REFLECTION_RAY_CONTRIBUTION_SCALE | 10037 |
| REDSHIFT_LIGHT_TOON_RIM_RAY_CONTRIBUTION_SCALE | 10038 |
| REDSHIFT_LIGHT_CAUSTICS_MODE | 10039 |
| REDSHIFT_LIGHT_CAUSTICS_OVERRIDE_REFRACTION_SHADOWS | 10040 |
| REDSHIFT_LIGHT_PHOTON_CAUSTICS_PHOTON_MULTIPLIER | 10041 |
| REDSHIFT_LIGHT_CAMERA_RAY_CONTRIBUTION_SCALE | 10042 |
| REDSHIFT_LIGHT_PHYSICAL_COLOR | 11000 |
| REDSHIFT_LIGHT_PHYSICAL_TEXTURE | 11001 |
| REDSHIFT_LIGHT_PHYSICAL_COLORMODE | 11002 |
| REDSHIFT_LIGHT_PHYSICAL_TEMPERATURE | 11003 |
| REDSHIFT_LIGHT_PHYSICAL_INTENSITY | 11004 |
| REDSHIFT_LIGHT_PHYSICAL_UNITSTYPE | 11005 |
| REDSHIFT_LIGHT_PHYSICAL_LUMENSPERWATT | 11006 |
| REDSHIFT_LIGHT_PHYSICAL_DECAYTYPE | 11007 |
| REDSHIFT_LIGHT_PHYSICAL_FALLOFFSTART | 11008 |
| REDSHIFT_LIGHT_PHYSICAL_FALLOFFSTOP | 11009 |
| REDSHIFT_LIGHT_PHYSICAL_AREA_GEOMETRY | 11010 |
| REDSHIFT_LIGHT_PHYSICAL_AREA_MESH | 11011 |
| REDSHIFT_LIGHT_PHYSICAL_AREA_VISIBLE_IN_RENDER | 11012 |
| REDSHIFT_LIGHT_PHYSICAL_AREA_BIDIRECTIONAL | 11013 |
| REDSHIFT_LIGHT_PHYSICAL_AREA_NORMALIZE | 11014 |
| REDSHIFT_LIGHT_PHYSICAL_AREA_SAMPLES | 11015 |
| REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEX | 11016 |
| REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEY | 11017 |
| REDSHIFT_LIGHT_PHYSICAL_AREA_SIZEZ | 11018 |
| REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_ANGLE | 11019 |
| REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_FALLOFF_ANGLE | 11020 |
| REDSHIFT_LIGHT_PHYSICAL_SPOT_CONE_FALLOFF_CURVE | 11021 |
| REDSHIFT_LIGHT_PHYSICAL_EXPOSURE | 11022 |
| REDSHIFT_LIGHT_PHYSICAL_AREA_SPREAD | 11023 |
| REDSHIFT_LIGHT_PHYSICAL_TEXTURE_TINT_LEGACY | 11024 |
| REDSHIFT_LIGHT_PHYSICAL_AREA_OPACITY | 11025 |
| REDSHIFT_LIGHT_PHYSICAL_AREA_OPACITY_TEXTURE | 11026 |
| REDSHIFT_LIGHT_PHYSICAL_AREA_USE_ALPHA | 11027 |
| REDSHIFT_LIGHT_DOME_TEX0 | 12000 |
| REDSHIFT_LIGHT_DOME_ENVTYPE | 12001 |
| REDSHIFT_LIGHT_DOME_TEX0_GAMMA | 12002 |
| REDSHIFT_LIGHT_DOME_COLOR | 12003 |
| REDSHIFT_LIGHT_DOME_BACKGROUND_ENABLE_LEGACY | 12004 |
| REDSHIFT_LIGHT_DOME_ALPHAREPLACEENABLE | 12005 |
| REDSHIFT_LIGHT_DOME_ALPHAREPLACEVALUE | 12006 |
| REDSHIFT_LIGHT_DOME_BACKPLATEENABLED | 12007 |
| REDSHIFT_LIGHT_DOME_TEX1 | 12008 |
| REDSHIFT_LIGHT_DOME_TEX1_GAMMA | 12009 |
| REDSHIFT_LIGHT_DOME_TEX1_SRGB_LEGACY | 12010 |
| REDSHIFT_LIGHT_DOME_BACKPLATEASPECT | 12011 |
| REDSHIFT_LIGHT_DOME_APPLYEXPOSURECOMPENSATION | 12012 |
| REDSHIFT_LIGHT_DOME_FLIP_HORIZONTAL | 12013 |
| REDSHIFT_LIGHT_DOME_TEX0_SRGB_LEGACY | 12014 |
| REDSHIFT_LIGHT_DOME_EXPOSURE0 | 12015 |
| REDSHIFT_LIGHT_DOME_HUE0 | 12016 |
| REDSHIFT_LIGHT_DOME_SATURATION0 | 12017 |
| REDSHIFT_LIGHT_DOME_EXPOSURE1 | 12018 |
| REDSHIFT_LIGHT_DOME_HUE1 | 12019 |
| REDSHIFT_LIGHT_DOME_SATURATION1 | 12020 |
| REDSHIFT_LIGHT_DOME_SAMPLES | 12021 |
| REDSHIFT_LIGHT_DOME_TEX0_GAMMAOVERRIDE_LEGACY | 12022 |
| REDSHIFT_LIGHT_DOME_TEX1_GAMMAOVERRIDE_LEGACY | 12023 |
| REDSHIFT_LIGHT_DOME_MULTIPLIER | 12024 |
| REDSHIFT_LIGHT_DOME_BACKGROUND_LEGACY | 12025 |
| REDSHIFT_LIGHT_DOME_ROTATE_ON_HORIZON | 12026 |
| REDSHIFT_LIGHT_IES_PROFILE | 13000 |
| REDSHIFT_LIGHT_IES_COLOR | 13001 |
| REDSHIFT_LIGHT_IES_TEMPERATURE | 13002 |
| REDSHIFT_LIGHT_IES_COLORMODE | 13003 |
| REDSHIFT_LIGHT_IES_MULTIPLIER | 13004 |
| REDSHIFT_LIGHT_IES_EXPOSURE | 13005 |
| REDSHIFT_LIGHT_PORTAL_SIZEX | 14000 |
| REDSHIFT_LIGHT_PORTAL_SIZEY | 14001 |
| REDSHIFT_LIGHT_PORTAL_MULTIPLIER | 14002 |
| REDSHIFT_LIGHT_PORTAL_TINT_COLOR | 14003 |
| REDSHIFT_LIGHT_PORTAL_TRANSPARENCY | 14004 |
| REDSHIFT_LIGHT_PORTAL_SAMPLES | 14005 |
| REDSHIFT_LIGHT_PORTAL_ENVIRONMENT_SHADER | 14006 |
| REDSHIFT_LIGHT_PORTAL_EXPOSURE | 14007 |
| REDSHIFT_LIGHT_PORTAL_SPREAD | 14008 |
| REDSHIFT_LIGHT_PHYSICALSUN_MULTIPLIER | 15000 |
| REDSHIFT_LIGHT_PHYSICALSUN_USENONPHYSICALINTENSITY | 15001 |
| REDSHIFT_LIGHT_PHYSICALSUN_SUN_DISK_SCALE | 15002 |
| REDSHIFT_LIGHT_PHYSICALSUN_HAZE | 15003 |
| REDSHIFT_LIGHT_PHYSICALSUN_OZONE | 15004 |
| REDSHIFT_LIGHT_PHYSICALSUN_HORIZON_HEIGHT | 15005 |
| REDSHIFT_LIGHT_PHYSICALSUN_REDBLUESHIFT | 15006 |
| REDSHIFT_LIGHT_PHYSICALSUN_SATURATION | 15007 |
| REDSHIFT_LIGHT_PHYSICALSUN_MODEL | 15008 |
| REDSHIFT_LIGHT_PHYSICALSUN_TINT | 15009 |
| REDSHIFT_LIGHT_PHYSICALSUN_SATURATION_AFFECTS_COLOR_ADJUSTMENTS | 15010 |
| REDSHIFT_LIGHT_LEGACY_NON_AREA_LIGHT_INTENSITY | 16000 |
| REDSHIFT_LIGHT_LEGACY_SOFT_SHADOW_TECHNIQUE | 16001 |
| REDSHIFT_LIGHT_LEGACY_MESH_LIGHT_FEATURES_DEPRECATED | 16002 |
| REDSHIFT_LIGHT_LEGACY_SPREAD_INTENSITY | 16003 |
| REDSHIFT_LIGHT_LEGACY_UV_COMPUTATION | 16004 |
| REDSHIFT_LIGHT_GROUP_PHOTON | 20000 |
| REDSHIFT_LIGHT_GROUP_PHOTON_CAUSTICS | 20001 |
| REDSHIFT_LIGHT_GROUP_PHOTON_GI | 20002 |
| REDSHIFT_LIGHT_GROUP_GENERAL | 20003 |
| REDSHIFT_LIGHT_GROUP_DETAILS | 20004 |
| REDSHIFT_LIGHT_GROUP_RAY_CONTRIBUTION | 20005 |
| REDSHIFT_LIGHT_GROUP_SCALE_DEPRECATED | 20006 |
| REDSHIFT_LIGHT_GROUP_PHYSICAL_AREA | 20007 |
| REDSHIFT_LIGHT_GROUP_PHYSICAL_SPOT | 20008 |
| REDSHIFT_LIGHT_GROUP_VOLUME_DEPRECATED | 20009 |
| REDSHIFT_LIGHT_GROUP_PORTAL_CUSTOM_ENVIRONMENT_DEPRECATED | 20010 |
| REDSHIFT_LIGHT_GROUP_PHYSICAL_INTENSITY | 20011 |
| REDSHIFT_LIGHT_GROUP_PHYSICAL_COLOR | 20012 |
| REDSHIFT_LIGHT_GROUP_PHYSICAL_DECAY_DEPRECATED | 20013 |
| REDSHIFT_LIGHT_GROUP_SHADOW | 20014 |
| REDSHIFT_LIGHT_GROUP_DOME_GENERAL | 20015 |
| REDSHIFT_LIGHT_GROUP_DOME_ENVIRONMENT | 20016 |
| REDSHIFT_LIGHT_GROUP_DOME_BACK_PLATE | 20017 |
| REDSHIFT_LIGHT_GROUP_DOME_GAMMA_OVERRIDE0_LEGACY | 20018 |
| REDSHIFT_LIGHT_GROUP_DOME_GAMMA_OVERRIDE1_LEGACY | 20019 |
| REDSHIFT_LIGHT_GROUP_IES_INTENSITY | 20020 |
| REDSHIFT_LIGHT_GROUP_IES_COLOR | 20021 |
| REDSHIFT_LIGHT_GROUP_PORTAL_INTENSITY | 20022 |
| REDSHIFT_LIGHT_GROUP_PORTAL_COLOR | 20023 |
| REDSHIFT_LIGHT_GROUP_PORTAL_SHAPE | 20024 |
| REDSHIFT_LIGHT_GROUP_PHYSICALSUN_INTENSITY | 20025 |
| REDSHIFT_LIGHT_GROUP_PHYSICALSUN_ATMOSPHERE | 20026 |
| REDSHIFT_LIGHT_GROUP_PHYSICALSUN_COLOR | 20027 |
| REDSHIFT_LIGHT_GROUP_PROJECT | 20028 |
| REDSHIFT_LIGHT_GROUP_PREVIEW | 20029 |
| REDSHIFT_LIGHT_GROUP_SHADER | 20030 |
| REDSHIFT_LIGHT_GROUP_LIGHT_GROUP | 20031 |
| REDSHIFT_LIGHT_GROUP_LEGACY | 20032 |
| REDSHIFT_LIGHT_GROUP_PHYSICAL | 20033 |
| REDSHIFT_LIGHT_GROUP_DOME | 20034 |
| REDSHIFT_LIGHT_GROUP_IES | 20035 |
| REDSHIFT_LIGHT_GROUP_PORTAL | 20036 |
| REDSHIFT_LIGHT_GROUP_PHYSICALSUN | 20037 |
| REDSHIFT_LIGHT_BUTTON_GRAPH_ADD_REMOVE | 21000 |
| REDSHIFT_LIGHT_POPUP_TOOLS | 21001 |
| REDSHIFT_LIGHT_BUTTON_GRAPH_EDIT | 21002 |
| REDSHIFT_LIGHT_DOME_BACKGROUND_CONVERT | 21003 |
| REDSHIFT_LIGHT_TYPE_PHYSICAL_INFINITE | 0 |
| REDSHIFT_LIGHT_TYPE_PHYSICAL_POINT | 1 |
| REDSHIFT_LIGHT_TYPE_PHYSICAL_SPOT | 2 |
| REDSHIFT_LIGHT_TYPE_PHYSICAL_AREA | 3 |
| REDSHIFT_LIGHT_TYPE_DOME | 4 |
| REDSHIFT_LIGHT_TYPE_IES | 5 |
| REDSHIFT_LIGHT_TYPE_PORTAL | 6 |
| REDSHIFT_LIGHT_TYPE_PHYSICALSUN | 7 |
| _REDSHIFT_LIGHT_TYPE_MAX | 8 |
| REDSHIFT_LIGHT_EXCLUSION_MODE_INCLUDE | 0 |
| REDSHIFT_LIGHT_EXCLUSION_MODE_EXCLUDE | 1 |
| REDSHIFT_LIGHT_AREA_GEOMETRY_RECTANGLE | 0 |
| REDSHIFT_LIGHT_AREA_GEOMETRY_DISC | 1 |
| REDSHIFT_LIGHT_AREA_GEOMETRY_SPHERE | 2 |
| REDSHIFT_LIGHT_AREA_GEOMETRY_CYLINDER | 3 |
| REDSHIFT_LIGHT_AREA_GEOMETRY_MESH | 4 |
| REDSHIFT_LIGHT_AREA_GEOMETRY_NONE | 5 |
| REDSHIFT_LIGHT_AFFECTED_BY_REFRACTION_CANCEL | 0 |
| REDSHIFT_LIGHT_AFFECTED_BY_REFRACTION_AUTO | 1 |
| REDSHIFT_LIGHT_AFFECTED_BY_REFRACTION_ALWAYS | 2 |
| REDSHIFT_LIGHT_COLORMODE_COLOR | 0 |
| REDSHIFT_LIGHT_COLORMODE_TEMPERATURE | 1 |
| REDSHIFT_LIGHT_COLORMODE_TEMPERATURE_AND_COLOR | 2 |
| REDSHIFT_LIGHT_UNITSTYPE_IMAGE | 0 |
| REDSHIFT_LIGHT_UNITSTYPE_LUMINOUS_POWER_LM | 1 |
| REDSHIFT_LIGHT_UNITSTYPE_LUMINANCE_CD_PER_MSQUARED | 2 |
| REDSHIFT_LIGHT_UNITSTYPE_RADIANT_POWER_W | 3 |
| REDSHIFT_LIGHT_UNITSTYPE_RADIANCE_W_PER_SR_PER_MSQUARED | 4 |
| REDSHIFT_LIGHT_DECAYTYPE_INVERSE_SQUARE | 0 |
| REDSHIFT_LIGHT_DECAYTYPE_NONE | 1 |
| REDSHIFT_LIGHT_DECAYTYPE_LINEAR | 2 |
| REDSHIFT_LIGHT_DOME_ENVTYPE_SPHERICAL | 0 |
| REDSHIFT_LIGHT_DOME_ENVTYPE_HEMISPHERICAL | 1 |
| REDSHIFT_LIGHT_DOME_ENVTYPE_MIRROR_BALL | 2 |
| REDSHIFT_LIGHT_DOME_ENVTYPE_ANGULAR | 3 |
| REDSHIFT_LIGHT_DOME_BACKPLATEASPECT_TEXTURE | 0 |
| REDSHIFT_LIGHT_DOME_BACKPLATEASPECT_RENDER | 1 |
| REDSHIFT_LIGHT_PHYSICALSUN_MODEL_PRG_CLEAR_SKY | 0 |
| REDSHIFT_LIGHT_PHYSICALSUN_MODEL_LEGACY | 1 |
| REDSHIFT_LIGHT_CAUSTICS_MODE_OFF | 0 |
| REDSHIFT_LIGHT_CAUSTICS_MODE_AUTO | 1 |
| REDSHIFT_LIGHT_CAUSTICS_MODE_ON | 2 |
