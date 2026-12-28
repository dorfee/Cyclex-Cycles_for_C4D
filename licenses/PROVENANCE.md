# Provenance of borrowed code

## 2026-12-03 — blackbody fit for RS Color Temperature (source only)

`KelvinRec709` in src/plugin/source/light_source.h copies the coefficient tables
`blackbody_table_r/g/b` (kernel/tables.h) and the range logic of
`svm_math_blackbody_color_rec709` (kernel/svm/math_util.h) from pinned Cycles
a456b761034dda42c32eef9f4aae0fa5a5c9f604 (Apache-2.0). Changed: double precision, negative
channels clamped to 0, result normalized to unit Rec.709 luminance. Source only, not built.

## 2026-12-03 — README banner image

assets/branding/cyclex-v7-hd.jpg (1920×1080) was supplied by the repository owner as project
artwork for the README header. Not borrowed code. Its scene shows a green "C" mark and a
monkey head similar to Blender's logo and Suzanne; confirm with the Blender Foundation
logo/trademark policy before using it outside the repository README.

## 2026-11-26 — G3b adaptive subdivision, displacement nodes (source only)

Worker subdivision sync follows Blender intern/cycles/blender/mesh.cpp (subdivision faces,
ptex offsets, face-corner UV attributes, subd params; adapted pattern, no code copied) and
the pinned Cycles app/cycles_xml.cpp; tessellation, dicing and displacement are the unmodified
pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604 (Apache-2.0). Catmull-Clark uses OpenSubdiv
(Apache-2.0, Pixar) as the static osdCPU library of the pinned Blender windows_x64 deps, linked
unmodified through Cycles WITH_CYCLES_OPENSUBDIV. Displacement / Vector Displacement are native
Cycles nodes. Original GPL-3.0-or-later glue: Mesh field 7 wire, polygon reconstruction,
Object Tag group, node DB generator. No build/install/host/render or test run.

## 2026-11-12 — V2 volume grids (source only)

Worker volume sync follows Blender intern/cycles/blender/volume.cpp (sync_volume_object:
grids as voxel attributes named by grid, standard volume attributes, Cycles-built bounding
mesh; adapted pattern, no code copied) on pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604
VDBImageLoader/ImageManager/Volume (Apache-2.0). NanoVDB→OpenVDB conversion uses unmodified
nanovdb::tools::nanoToOpenVDB from the pinned Blender windows_x64 deps (OpenVDB/NanoVDB,
MPL-2.0, Contributors to the OpenVDB Project); openvdb.dll from those deps is shipped
unmodified next to the worker. Plugin uses public Maxon SDK VolumeObject::GetVolume and
VolumeToolsInterface::GetNanoVDBCopy. Original GPL-3.0-or-later glue: VolumeDesc=1 wire,
capability gate, capture and diagnostics. No build/install/host/render or test run.

## 2026-11-05 — RenderView v4: Blender OCIO config, references, Save Here (source only)

plugin/res/ocio/blender is an unmodified copy of Blender release/datafiles/colormanagement
(blender 9c33739940c8b3d4805940a1241a270f57aaa6cd, local checkout of blender):
config.ocio (ocio_profile_version 2.5), filmic/, luts/, icc/. Blender is GPL; the config
header credits Troy James Sobotka (Filmic, AgX), Zijun Eary Zhou, Mark Faderbauer,
Sakari Kapanen (AgX) and OpenColorIO-Config-ACES (ACES spaces). Loaded only through the
public Cinema DOCUMENT_OCIO_CONFIG path (Cinema 2027 ships OpenColorIO 2.5.2), same as
the existing "Load..." config. Reference wipe/snapshot, clipboard copy (CopyToClipboard),
Save Here insertion (RenderData::InsertVideoPostLast) and Spot/Sun presets are original
GPL-3.0-or-later glue on public SDK calls. No build/install/host/render run.

## 2026-11-03 — RenderView Test Pause/Resume (source only)

Pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604 public Session::set_pause,
Session::run_wait_for_work / progress cancellation and existing worker Session reuse
are the native basis (Apache-2.0, Blender Foundation attribution retained). Read-only
source reference; no upstream files or SVM changed. Existing original GPL-3.0-or-later
Windows client transfer/cleanup, named LightDesc capability pattern, GeDialog button/
Timer/SpecialEventAdd and Interlocked owned-state snapshots are reused. Original glue
adds optional PreviewControl=1 request/ACK with epoch/sequence, packed UI generation,
idle servicing and bounded ACK timeout. All32 feature bits are occupied/retired;
no retired bit reused. Existing envelope1/MaterialDesc6 and serialized plugin IDs
remain. Native pause is cooperative and is not GPU drain proof; cancel transitions
wake an already-paused wait condition before joining. No second renderer, scheduler,
Python UI, new std types in plugin, build/install/host/worker/render or test run.

## 2026-11-03 — UV provenance observations (source only)

Existing original GPL-3.0-or-later IncrementalScene UV capture and Feedback
are reused with public SDK2026.3 BaseTag::GetObject, VariableTag::GetDataCount,
UVWTag::GetDataAddressR and the already-read native tag metadata. Owned bounded
text records observed domains/map rejection; no second UV array traversal.
Worker reuses its ObjectHandle UV registry, pinned Cycles AttributeSet::find,
shared diagnostic UTF-8 validator and negotiated Binding observations. Original
reporting glue adds named flags, failed consumer and bounded inventory, deduped by
payload. No SDK/upstream code copied, new dependency/logger/decoder, material or
coordinate selection, mesh/shader/SVM/IPC schema change. Runtime Corn Plant cause
is not inferred. No build/install/test/host/worker run.

## 2026-11-03 — material polling/readiness (source only)

Existing original GPL-3.0-or-later IncrementalScene, MaterialImageResolution
acquire/release completion, Maxon JobRef/service IO queue and UrlFileCacheEntry
pins reused. Public SDK2026.3 GraphModel::GetModificationStamp and C4D GetDirty
remain the source observation mechanisms. Original minimal glue tracks observed
ready transitions on the main thread, records a pre-capture resource revision,
deduplicates selected/background visits and retains rotating registry progress.
The conservative2s sweep, four-job capacity and5s failure retry remain. The same
gate serves IPR/resource-only/Final. No new scheduler, graph observer service,
std types, scene mutation, worker/wire/SVM change or upstream implementation copied.
No build/install/test/host/worker run or measured performance claim.

## 2026-11-03 — Feedback/OCIO source-only continuation

Existing original GPL-3.0-or-later Feedback queue, Maxon BaseArray/String/
MessageData/GeDialog and Windows SRW/file/event APIs reused. Original glue adds
severity-aware repeats, adjacent equal local payload occurrence counts, bounded
journal aggregation/final count flush, entry-prefix/cooperative dequeue and batch
notifications; worker diagnostic
payloads, ring, first-error and wire protocols are unchanged. No new logger,
service or third-party dependency. SDK c4d_basecontainer/GeData parameter typing
and c4d_basedocument.h GetColorConverter documented dummy behavior inform checked
OCIO config/profile error paths. Disabled output skips unused config/list setup;
accepted controls are restored on refusal, and existing Undo/document checks guard
publication. No runtime crash fix is claimed; no build,
installation, host/worker/render or automated test run.

## 2026-11-03 — autonomous source-only settings/Look preparation

Public SDK2026.3 lib_description.h and example.main objectdata_descriptions,
plus Maxon specialist VideoPost top-level tab pattern:
https://developers.maxon.net/forum/topic/10999/how-access-to-the-listview-from-videopost
Existing description/Maxon ColorProfileConvert adapter reused. Original
GPL-3.0-or-later glue groups existing54 fields, retains serialized IDs/defaults,
and shares adjustment/alpha association helpers across RenderView/PV. New document
3910 corrections flag has compatible true default; no worker/wire/SVM changes.
Particle Color/Alpha authoring also reuses existing JSON description processor,
SDK graph AddChild/Connect/transaction and BaseDocument Undo; fixed attribute names
route to existing pinned Cycles AttributeNode Color/Fac (already in worker).
Original UI glue adds explicit preset and a labelled uniform viewport approximation;
no SVM, typed User Data or wire contract extension. Viewport completion uses the
existing SDK example.nodes iteration lifecycle, with original terminal-error glue.
Public core.framework/urlfile_cache.h IsAccessible/UrlFileCacheEntry pattern is
used for direct filesystem decode and pinned virtual URLs.
RS image option preservation reuses existing Color Space/interpolation ports;
no new decode/OCIO/gamut implementation or hidden gamma compensation.
This is source preparation only: no build/install/test/host or worker run.

## 2026-11-03 — Stage 1 Float32 RGBA / preview PNG alpha (source only)

Existing pinned Cycles Combined/Background/Principled alpha and original
GPL-3.0-or-later reader/transport retained. Public SDK2026.3 c4d_basebitmap.h
BaseBitmap::AddChannel(internal, straight), SetPixelCnt and SAVEBIT::ALPHA reused
for the existing PNG8 saver; c4d_tools.h VPBuffer Float32 SetLine and existing
separate alpha allocation retained, explicit alpha-buffer validation added.
MultipassBitmap::SetMasterAlpha now also links preallocated Team alpha.

Original glue: immutable prepared Float32 RGBA + display RGB/frame IDs, atomic
publication, snapshot pin before FileSelect, standard associated alpha-over and
one unassociation at the straight PNG encoder boundary. Reference layers now
reuse SDK BaseBitmap::Init native allocation and GetPixelCnt RGBf/GRAYf, avoiding
the previous 8-bit GetPixel/GetAlphaPixel intermediary before composition; ICC
conversion is retained and never applied to alpha. Checker is display-only;
no custom codec/tonemapper/foreign shader/wire changes. Maxon public bitmap and
MultipassBitmap manuals consulted alongside installed SDK; SetLine association
is undocumented, so existing native associated convention was not switched.
Native PNG8/16/EXR and Straight Alpha acceptance remains required. Stage 2–4
UI/color/sequence changes are deferred. No build/install/test or app/worker run.

## 2026-11-02 — repeated dual IPR crash, passive phase diagnostics (source only)

Native report/minidump read and archived locally, never public assets. Public
SDK2026.3 c4d_basecontainer.h type contract, example.main asynctest/customdata
BFM_ACTION pattern and liquidtool Float VSCROLL checked; no new foreign code
copied. Original GPL-3.0-or-later glue reuses existing Feedback JSONL and
BaseContainer::GetType for bounded UI/capture/color phase/type records outside
Draw. No behavior/scene/worker/protocol change or claimed crash fix. Offline
exception parsing is read-only diagnostics, not a host/test/repro execution.
No build/install or app/worker/render run in this follow-up.


## 2026-11-02 — authorized dual IPR release

Explicit user build/replace command: Plugin Release local-20261102-213406-080
completed (SDK2026.3). Installed only the changed Cyclex DLL; all 29 package files
match SHA256. Worker 2026.11.02.worker-lights-v1 and INI unchanged. Full rollback,
121-file source snapshot/manifest and matching PDB retained. Native reports are
local private evidence; no host/UI/automated test, app/worker launch or render.
Build success does not establish the crash cause or runtime correctness.
See docs/releases/current.md for hashes, package, logs and backup.


## 2026-11-02 — separate original IPR and RenderView (Test), source only

Original GPL-3.0-or-later source from the saved installed package
`build/manual/20261102-171814-090-all/source/plugin/source/preview.cpp` restored as
`preview_legacy.inc`, with command name/route guard and one observer dispatch.
Current RenderView preserved in `preview_test.inc`; `preview.cpp` registers both.
(2026-12-01: `preview_test.inc` and its command removed; Cyclex IPR is the only window.)
Original command ID/RestoreLayout stay with IPR, additive dev ID is for Test.
Capture/worker/protocol unchanged; independent UI ownership, mutual exclusion
and final/shutdown routing are our glue, not another renderer implementation.

Public SDK2026.3 c4d_gui.h GeUserArea member ownership, DrawRectangle/DrawBitmap,
InputEvent/SendParentMessage, GeDialog HideElement/LayoutChanged and Timer/CoreMessage
reused for square channel/settings controls and deferred layout after click.
BitmapButtonCustomGui/AddRadioGroup were removed from the experimental module.
Existing preferences artwork/PNG attribution below still applies. The crash cause
is unproven; latest native report/minidump archived locally, never public assets.
Read-only MCP/status and source/diff inspection only; no build/install, panel action,
automated test or render. Python GeUserArea/GeDialog public SDK was consulted for
architecture advice; no Python frontend/script renderer implemented or executed.



## 2026-11-02 — authorized RenderView release

Explicit user build/replace command, no tests. Release plugin
`local-20261102-204927-917` and worker build completed; installation keeps
INI and unchanged worker, adds preferences resources. Full rollback and receipt:
[releases/current](../docs/releases/current.md). Two mixed String expressions
were made explicitly cinema::String for SDK overload resolution. No app,
MCP/UI/automated test or render was started. Earlier source-only entries below
record preparation history; this paragraph records build/install only.

## 2026-11-02 — Cyclex RenderView native panel and settings toggle (source only)

Original GPL-3.0-or-later GeDialog/GeUserArea layout and presentation-only glue.
Public SDK2026.3 customgui_bitmapbutton.h, example.assets bitmap-toggle usage,
c4d_gui.h HideElement/LayoutChanged, AddRadioGroup/AddEditSlider and
GeUserArea InputEvent/MouseDrag contracts reused. Existing Preview command ID,
RestoreLayout, scene/worker lifecycle and protocol are unchanged. No HTML UI
is embedded in Cinema. No build, install, app launch or automated test run.

Settings artwork: user-referenced Blender Foundation/contributors
`release/datafiles/icons_svg/preferences.svg`, GPL-2.0-or-later (same upstream
icon source attribution as camera/light below). The original is copied unchanged
as `plugin/res/icons/cyclex_preferences.svg`; bundled sharp rasterizes recolored
#00FFC4/#B4B8BE transparent 64px PNG states. Upstream file is unchanged.

## 2026-11-02 — native IPR Color & Layers (source only)

Original GPL-3.0-or-later presentation glue extending the existing attributed
Maxon examples_ocio.cpp profile conversion and async GeDialog/DisplayPreparation.
Public SDK2026.3 headers checked: c4d_basedocument.h (CopyLinearWorkflow,
UpdateOcioColorSpaces, profile/name access), c4d_basebitmap.h (PNG/ICC/alpha),
c4d_videopostdata.h (GetColorProfileInfo), c4d_tagdata.h (RGB24 icon contract)
and gui.h (SCROLLGROUP_VERT). No private OCIO factory/processor API, custom
AgX/ACES curve, SDK changes, worker/protocol change or third-party decoder.
Reference layers use ordinary display alpha-over; originals remain unchanged.
Tag/menu loading explicitly resolves res/icons and copies into RGB24 + alpha;
existing SVG/PNG attribution below remains applicable. Preparation was limited
to source/resource reading, edits and diff; no build/install/app/test/render run.

## 2026-11-02 — scene converter, passive Camera/Light tags and menu cleanup

Original GPL-3.0-or-later UI/batch ownership glue. Reuses existing attributed
modeless converter transaction/rollback, tag initialization and IsSceneLight
adapter; public SDK2026.3 BaseTag::Alloc/BaseObject::InsertTag, BaseDocument
AddUndo/NEWOBJ and BaseContainer::RemoveIndex menu-resource APIs checked in local
headers. No new renderer/reader or third-party implementation. Technical IDs and generated caches unchanged. Follow-up user request enables
Lights/Cameras and renderer switching by default. Existing public RenderData /
BaseVideoPost lifecycle, InitRenderSettings and container/BITS/NEWOBJ Undo APIs
are reused; renderer selection changes only through the explicit Convert action,
not Analyze or checkbox toggling. No renderer implementation is introduced. Source/diff inspection
only during preparation. Release follow-up: explicitly authorized build/install
local-20261102-171814-090 completed, including prior tag resource grammar corrections.
No automated/host/UI test, Cinema/worker launch or render was performed.


## 2026-11-02 — tag CYCLE resource syntax (source only)

Public Maxon LONG/CYCLE description grammar and existing attributed LuxC4D
.res/.h/.str pattern reused. Inline labels moved into string tables; additive
local enum aliases retain all numeric parameter/choice values. REAL initialization
stays in existing InitObjectTag; display-unit bounds corrected without changing
stored radians/fractions or capture code. Original GPL-3.0-or-later adapter glue,
no SDK/upstream changes. Read-only existing-scene MCP only; no build/install,
scene edits, automated test, app launch or new render.
Primary references:
https://developers.maxon.net/docs/cpp/2026_0_0/page_descriptionresource__l_o_n_g.html
and https://developers.maxon.net/docs/cpp/2026_0_0/page_description_resource.html .

## 2026-11-02 — startup resource correction

Read-only user-authorized MCP inspection of existing descriptions/NodeSpace,
SDK2026.3 datatype.h/datadescription_data.h and Description resource format.
Own glue/aliases and serialized numeric-default correction, GPL-3.0-or-later;
all previous numeric/plugin/node/port IDs retained. No SDK/upstream code modified.
Primary references: https://developers.maxon.net/docs/cpp/25_113/page_description_resource.html
and https://developers.maxon.net/docs/cpp/2026_2_0/page_manual_nodedata_getddescription.html .
No scene edits or render/test run in this correction step. Follow-up explicitly
authorized Release build/install: local-20261102-161804-192; no Cinema/worker launch.
The existing SDK build and original packaging glue publish Cyclex.xdl64 under
plugins/Cyclex by user request; stable numeric/asset/port/module IDs, INI and worker
technical names remain unchanged. No new third-party implementation introduced.

## 2026-11-02 — native / RS light adapter (source only)

Pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604, Blender Foundation,
Apache-2.0: scene/light.{h,cpp}, shader_nodes, ShaderGraph, ImageManager/OIIO,
util/ies and util/path are called directly. Ready Point/Spot/Area/Sun/Background,
ImageTexture/EnvironmentTexture/IESLight/Background/AddClosure/LightPath and
math nodes are reused. No kernel, image decoder or IES parser is copied/forked.
Blender 3894a0daa57f61a2c73c20156ef50817c1808170 intern/cycles/blender/light.cpp
is an API/mapping reference (Apache-2.0), including native World object setup.

Public SDK2026.3 olight.h/orslight.h/drsfile.h, AssetData/MSG_GETALLASSETS and the
existing SDK URL-file-cache / Team Render resolver supply source values/files.
Existing attributed LuxC4D capture/tag hierarchy patterns remain in use. New
source selection, light wire schema, capability guard, resource/state/World glue
are original Cyclex GPL-3.0-or-later. No SDK or reference checkout modified.
[Contract and unverified acceptance](../docs/reference/light-settings.md).
Source preparation performed no build/tests/launch. Release follow-up 2026-11-02:
explicitly authorized build/install completed (local-20261102-153341-990, 2026.11.02.worker-lights-v1);
no tests, application/worker launch or render. SDK signature corrections are
own glue, upstream unchanged. See docs/releases/current.md.

## 2026-11-02 — tag overrides and icons

Own GPL-3.0-or-later source/tag selection and persistence glue, extending the
existing attributed LuxC4D tag/export adapter. Public SDK2026.3 NodeData
GetDParameter/SetDParameter/GetDEnabling, BaseContainer, AutoBitmap and plugin
registration contracts checked against local headers/examples. Existing pinned
Cycles camera/Point/Area/Object APIs and Blender lens aperture/sensor-axis
conventions reused, no kernel or upstream changes and no new rasterizer.

Camera/light artwork: Blender Foundation and contributors, GPL-2.0-or-later,
Blender SHA 3894a0daa57f61a2c73c20156ef50817c1808170,
release/datafiles/icons_svg/{outliner_ob_camera,outliner_ob_light}.svg.
Copies recolored to #00FFC4 and rasterized to transparent PNG with bundled sharp;
originals untouched. Object artwork supplied by the user in
icons/Cyclex_object_tag.svg, resource copy recolored/resized; no claim of Blender
authorship for it. SVG/PNG resources shipped in plugin/res/icons.
[Fields and unverified acceptance](../docs/reference/tag-settings.md).

## 2026-11-02 — Cyclex native image drop and category

Own GPL-3.0-or-later registration/metadata/presentation glue. Public Maxon
SDK2026.3 node_spaces.h (ImageNodePortTuple/IMAGENODEASSETID), assets.h
(BuiltinAssetLoadersNew) and category_asset.h checked directly. API usage follows
the SDK native texture node documentation and example.assets CategoryAsset
creation pattern; no SDK implementation or upstream source was changed.
Existing Maxon example.nodes attribution and image/viewport adapter provenance
remain in place. No new renderer, shader kernel or image decoder added.
[Scope](../docs/reference/node-authoring.md).

## 2026-11-01 — particles review fixes (source-only)

Own GPL-3.0-or-later SDK/wire/lifetime glue; no vendor source modified.
Adapts ready Cycles PointCloud and AttributeSet patterns, Apache-2.0,
SHA a456b761034dda42c32eef9f4aae0fa5a5c9f604:
src/scene/{pointcloud,attribute}.{h,cpp}, src/util/types_float3.h,
src/scene/shader_nodes.cpp and kernel/svm/attribute.h.
Blender pointcloud exporter read for packed and named attribute patterns:
intern/cycles/blender/pointcloud.cpp, SHA
3894a0daa57f61a2c73c20156ef50817c1808170, GPL-2.0-or-later.
Maxon SDK2026.3 lib_particlegroupobject.h read as the public API contract;
SDK implementation not copied or redistributed. Existing LuxC4D attribution
remains in scene_export.cpp. No custom particle simulator/rasterizer added.
[Scope and limits](../docs/reference/particles.md).

## 2026-10-31 — converter panel .45

Own GPL-3.0-or-later UI/result-publication glue. Reuses existing attributed
converter Fill/Plan/Undo and project Preview/Feedback CommandData ownership.
Public Maxon SDK2026.3 AddRadioGroup/AddChild/ASYNC/RestoreLayout usage checked
against c4d_gui.h and example.main/source/gui/gedialog_gadgets.cpp. No substantial
new SDK implementation copied, no upstream/SDK source changed.
[Scope](../docs/reference/materials.md).


## 2026-10-31 — P0 CUDA diagnostics .45

Own GPL-3.0-or-later worker-only bounded event/JSON and Preview first-error glue.
Reuses attributed project IPC/Feedback/lifecycle and pinned Cycles APIs at SHA
a456b761034dda42c32eef9f4aae0fa5a5c9f604: device/cuda/device_impl.h public cuDevice,
OptiXDevice CUDA inheritance, Session::wait/device error, existing CUEW dispatch.
Optional NVML binding declarations checked against official NVIDIA go-nvml header
and NVML Device/System Queries documentation; no NVML implementation/header copied,
no NVIDIA DLL redistributed, trusted System32 runtime loaded only when available.
Sources/limits: [diagnosis](../docs/issues/stability.md). Upstream unmodified.


## 2026-10-31 — material link retention / V1a source glue

New glue GPL-3.0-or-later: bounded public graph/native-link traversal, labelled
identity expressions, editable recovery roots, reconvert-to-copies option,
detached RS exchange boundary command. Reuses existing attributed Maxon
example.nodes lifecycle/graph transactions and existing native Cycles nodes.
Public APIs checked in SDK2026.3 node_spaces.h, nodematerialexchange.h,
previewimageprovider.h, datadictionaryobject.h and c4d_basematerial.h.
RS asset/port identifiers read from the user's graph and cross-checked against
local DunHouGo renderEngine AddSprite; no implementation copied or executed.
Sprite semantics checked against Maxon help and public native description via
GetBaseListForNode; retained raw diagnostic metadata is project evidence, not
redistributed RS implementation. No upstream/vendor source changed.
[Scope/status](../docs/reference/materials.md).

## Viewport V0 diagnostics — 2026-10-31

Own GPL-3.0-or-later inspection/metadata glue. Public API facts checked against
Maxon SDK2026.3 node_spaces.h, nodematerialexchange.h, datadescription_node_bundles.h,
c4d_basematerial.h and c4d_messagedata.h; existing example.nodes viewport lifecycle
attribution remains. No new third-party implementation copied, dependency added,
vendor edits, RS internals, graphics/decoder implementation or Python script run.
The prior MCP inspection was read-only. [Scope](../docs/issues/materials-viewport.md).

## Missing asset fallback .42 — 2026-10-30

Own GPL-3.0-or-later boundary glue reuses public SDK2026.3 assets.h repository
scope/dependency/FindLatestAsset, idandversion.h tuples and existing UrlFileCache.
No foreign code copied, added dependency or vendor changes. Existing SDK example
and resolver attributions remain. [Evidence](../docs/reference/materials.md).


## .42 Office materials/Flat — 2026-10-30

Own GPL-3.0-or-later glue extends binding, neutral Plan and converter paths.
Flat convention adapted from LuxC4D src/luxtexturemapping.cpp::LuxPlanarMapping,
SHA 7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164 (GPL-3.0-or-later): centered X/Y,
native V down, offset/length; implemented through existing Cycles public nodes
and inverse frame. Cycles SHA a456b761034dda42c32eef9f4aae0fa5a5c9f604
(Apache-2.0) shader_nodes, transform and kernel closure APIs/domain handling
remain unmodified; existing copyright notices retained. RS port identifiers and
blend values checked in Maxon resources/docs and MatConverters renderEngine,
Poliigon and TexToMatO snapshots; identifiers/API facts only, no copied or executed
foreign Python or third-party code/new dependencies. No source license inferred
for snapshots lacking metadata. [Scope/evidence](../docs/issues/materials-viewport.md).


## .42 light diagnostics L0 — 2026-10-30

Own GPL-3.0-or-later glue in shared/worker_diagnostics.h, client/worker and SDK
Feedback/incremental adapters. Existing LuxC4D parameter access provenance
continues to apply; no change to that adapter or new foreign text copied.
Public SDK2026.3 olight.h/orslight.h/ge_prepass.h/c4d_gedata.h and live C4D2027
descriptions verify identifiers and signatures (raw header hashes in catalogue).
worker/diagnostic_image_loader.h derives from public OIIOImageLoader in pinned
Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604 (Apache-2.0): API delegation only,
no copied decoder, vendor edit or added dependency. Public ImageManager ownership
and ImageLoader::equals semantics remain in use. Existing copyright notices stay.
CCSycles/RhinoCycles logger interfaces and Blender light sync were read as
references; no code copied from them or renderEngine. No rtow4d reuse claimed.
This is source preparation, not permission to build/test or proof of host PASS.


## .41 material reader corrections — 2026-10-29

Own GPL-3.0-or-later adapter edits in material_reader_rs.inc/material_converter.inc:
public SDK GetDataType/Get for Int64 and existing SourceImageReference using
GenerateTexturePath. RS Standard port ID verified in the user's read-only C4D2027
graph. Existing Plan/NormalMap/Bump/weight expressions reused; no new third-party
text, shader implementation or dependency copied. SDK/reference repos unchanged.
Pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604 worker and all IDs unchanged.

## .40 scene tolerance glue — 2026-10-29

Own GPL-3.0-or-later adapter edits in scene_export/scene_incremental/generated
lights/motion/preview and material_converter_images/material_reader_graph reuse
the existing LuxC4D exporter provenance (7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164)
and public SDK2026.3 olight.h/orslight.h/GenerateTexturePath/Feedback API. No new
third-party source text is copied. Light refusal classification/lifecycle and
source-to-emitted-image identity are necessary C4D bridge glue. Existing Cycles
a456b761034dda42c32eef9f4aae0fa5a5c9f604 worker/kernel, license notices, protocols
and asset IDs stay unchanged. Read-only MCP evidence comes from the user's live
scene; no rendering, scene mutation, tests or vendor edits were performed.

## .39 source adaptation — 2026-10-29

`plugin/source/material_viewport.inc`, declarations in material_nodes_components.h,
and MaterialViewport registration adapt the lifecycle/bundle/output patterns of
MAXON Computer GmbH `example.nodes/source/space/nodespaceviewportmaterial_impl.cpp`
and `viewporttextureprovider_impl.cpp` in SDK2026.3. ImageTexture/profile/row handling
uses public Image API and `example.image/source/examples_color_management.cpp`.
Existing notices and `licenses/Maxon-Examples-Apache-2.0.txt` remain applicable.
Official examples lineage previously pinned at `55bd2ff16df7e4ade24c5aed9aba8433dbfb5432`;
the actual installed SDK example files used here are identified separately below
(do not infer byte identity with that repository revision):

| SDK2026.3 source | SHA256 |
|---|---|
| `plugins/example.nodes/source/space/nodespaceviewportmaterial_impl.cpp` | `e369f7b6d79762d21d74d83c7dfe778dac2b3e5760ceb8f89af36e9a79e556bd` |
| `plugins/example.nodes/source/space/viewporttextureprovider_impl.cpp` | `30db0631c8cc2cb74f72d27bf012b3d8a8524e2081847bd0d3b7175b1fae5154` |
| `plugins/example.image/source/examples_color_management.cpp` | `9d16cef2bf310a4aee52f0176bcf44f18a93bdaea97bf3a22d1b27f6d7ba407d` |

New snapshot structs, channel lowering, bounded UV sampling/evaluation and
Reflectance Layer Mask adapter are Cyclex GPL-3.0-or-later glue. Source edits
to GraphCapture preserve the ready IPR lowering and add only viewport-domain URL/UV
mode. Existing LuxC4D CreatePhongNormals adapter/provenance and pinned Cycles
`a456b761034dda42c32eef9f4aae0fa5a5c9f604` remain unchanged. Cycles `kernel/svm/convert.h`
was read for color-to-scalar behavior only, not copied or modified. No third-party
reference source, license, SDK framework, installed binary or worker code changed.
The user-supplied notes are design input, not a license or SDK authority.
[Status and limitations](../docs/issues/materials-viewport.md).

## .37 extended source audit — 2026-10-28

New glue in material_converter_texture_set.inc and observer changes is GPL-3.0-or-later.
Public SDK 2026.3 ge_prepass.h/graph.h/CameraObject/BaseObject DescIDs are API references;
existing LuxC4D provenance remains unchanged. Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604
util/image_metadata.{h,cpp}, Mapping/NormalMap/Bump API are reused unchanged, Apache-2.0.
Local CV-ConvertToPBR, AR scripts and TexToMatO were read for API/design facts; no source
text or renderer code copied. No license grant inferred for local proprietary/unknown
packages. No downloads, packages, archived binaries or reference sources modified/run.
Detailed source paths and limitations: docs/reference/materials.md.

| Files in Cyclex | Source and SHA | Original license | Changes / notices |
|---|---|---|---|
| `plugin/source/scene_motion_capture.inc`, observer/buffer guards in scene_incremental/preview (.35) | Maxon SDK 2026.3 `c4d_general.h`, `c4d_baselist.h`, `ge_prepass.h`, `thread.h`/`threadservices.h`; existing Cyclex CacheTree/SurfaceNode/LightFields/MoData, whose upstream provenance is retained below. | SDK API use; own glue GPL-3.0-or-later. | Reuse native dirty counters, matrices, thread barriers, redraw flags and existing capture paths. No vendor code, kernel, license file or reference repository modified; no new worker/IPC. Local .33 dump/PDB inspection supplies diagnostic evidence, not host test PASS. |
| `plugin/source/material_image_export.inc`, `material_context_type.inc`, node resources; `shared/material_graph_wire.h`; `worker/delta_scene.h` (.34 M8a) | Pinned Cycles `a456b761034dda42c32eef9f4aae0fa5a5c9f604`, `src/scene/shader_nodes.{h,cpp}`, `src/util/image_metadata.cpp`, `src/kernel/svm/image.h`; Maxon SDK 2026.3 `node_spaces.h`/datatype APIs. Blender `3894a0daa57f61a2c73c20156ef50817c1808170` shader.cpp and CCSycles `b668554798df2545eae49e76a68669f015a12d5d` ShaderNodes were inspected as mapping references only. | Cycles API/kernel source Apache-2.0 (existing vendor notices preserved); Maxon SDK example/API terms; own adapter GPL-3.0-or-later. | Reuse native MixNode BLEND, Math MULTIPLY, MixClosure, Transparent, ImageAlpha IGNORE/Clip and ImageManager. No upstream kernel/C# source copied or modified. Shader token adapts the existing Context datatype pattern; own bounded DAG/IPC allowlist and explicit-output resolver. Source-only; no build/render/test PASS claimed. |
| `third_party/cgltf/cgltf.h` | `jkuhlmann/cgltf`, `85cd62382dfea638278962690cf515023f33ed00` | MIT | Copied unchanged; Copyright Johannes Kuhlmann 2018–2021. |
| `third_party/cgltf/LICENSE` | Same source and SHA | MIT | Original license copied unchanged. |
| `third_party/cycles/**` | `blender/cycles`, `a456b761034dda42c32eef9f4aae0fa5a5c9f604` | Apache-2.0 | Git submodule; the source code remains a separate upstream checkout. |
| `LICENSE` (license text only) | `LuxC4D/license/gpl-3.0.txt`, `7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164` | GNU GPL version 3 text | Unchanged copy of the license text. |
| `plugin/source/renderer.cpp` (Init / GetDDescription), `plugin/res/description/vpcinecycles.res` (settings group) | `<local>/LuxC4D`, `7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164`: `src/luxc4dsettings.cpp`, `res/description/vpluxc4dsettings.res` | GPL-3.0-or-later; Marcus Spranger (abstrax) | Original notices retained. Container initialization, LoadDescription/LOADED/SUPER and the sampling group were moved, with Lux parameters replaced by Cycles ones. SDK 2026.3 adaptation: const callbacks, Bool isCloneInit, SetInt32, NewObjClear. An unsafe dereference of render settings without a document was not carried over; clones keep their values. RenderEngineCheck — separately, from the official SDK example, not from LuxC4D. |
| `worker/pass_buffer.h`, `worker/pass_buffer.cpp` | `<local>/CCSycles/cycles`, nested checkout `492e2814a96ff7fbf35db3261c71321fd4926a09`: `src/ccycles/internal_types.h` (CCyclesPassOutput), `src/ccycles/ccsession.cpp` (CCyclesOutputDriver::write_or_update_render_tile, tiled-copy branch) | Apache-2.0; Copyright 2014–2017 Robert McNeel and Associates | Original notices retained. Transferred float-pixel ownership, mutex and row-wise memcpy with offset/stride. Rhino/C API, PassType and Cycles/OIIO dependencies removed; added size_t, validation before write, 256 MiB limit, RAII lock, atomic Reset and copyable Snapshot. The buffer is a component of the future worker, not a working Cycles OutputDriver/session/IPC. |
| `licenses/CCSycles-Apache-2.0.txt` | Same nested CCSycles checkout, `492e2814a96ff7fbf35db3261c71321fd4926a09`: `LICENSE` | Apache-2.0 | Unchanged full license text. The CCSycles root SHA (`b668554798df2545eae49e76a68669f015a12d5d`) does not replace the SHA of the nested checkout from which the code was transferred. |
| `.backup/menu-attempt-20261021/main.cpp` (excluded CommandData registration experiment) | `<local>/LuxC4D`, `7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164`: `src/luxc4dexporter.cpp` (registerPlugin), `src/luxc4dinit.cpp` (PluginStart) | GPL-3.0-or-later; Marcus Spranger (abstrax) | Original notice retained. Experimental submenu, renderer switch / Undo and scene creation; removed from the main build and install after a GUI failure. The deferred UI version is not verified. Eto.Forms code from CCSycles was not copied; this is a separate XML-tester menu, not C4D. |

For every subsequent row, specify the exact files, source repository and commit SHA, authors/notices from the file, license and the nature of the adaptation. Keep notices when distributing; consider compatible terms of nested dependencies separately.

## Native worker (2026-10-22)

Own worker/main.cpp, CMake hook and IPC client use the public Session/OutputDriver APIs following the samples src/app/cycles_standalone.cpp and src/app/oiio_output_driver.cpp of the official Cycles SHA a456b761034dda42c32eef9f4aae0fa5a5c9f604 (Apache-2.0, Blender Foundation). src/app/cycles_xml.cpp is compiled directly from the pinned upstream without copying or changes, with original notices. Own IPC/Windows code — GPL-3.0-or-later; Cycles and its dependencies keep their own licenses. The XML fixture scene_monkey.xml and objects/suzanne.xml are read from the same upstream and are not modified.

worker/scene_builder.h uses the public Mesh/Object/ShaderGraph/PointLight APIs following src/app/cycles_xml.cpp and src/scene/shader.cpp of the same pinned Cycles. Own schema 1, validator and tests were written for Cyclex; upstream was not copied or modified.

## C4D bridge: adaptation of ready-made solutions (2026-10-22)

| Files | Source | License and adaptation |
|---|---|---|
| `plugin/source/scene_export.cpp` | LuxC4D `7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164`, `src/luxapiconverter.cpp` (Hierarchy callbacks/Run, visibility/material inheritance, camera selection, winding), `src/luxc4dcameratag.cpp` (FOV), `src/utilities.cpp` (external-process pattern) | GPL-3.0-or-later, Marcus Spranger (abstrax); full GPL notice retained. Updated to SDK 2026.3 enum/API and Maxon allocation/containers; the Lux output was replaced with snapshot schema 1, limited to the supported subset, with the world baked into one mesh. |
| `plugin/source/worker_bridge.cpp` | Official Maxon SDK 2026.3, `plugins/example.image/source/examples_ocio.cpp`, OcioAwareRenderer::Execute; `frameworks/cinema.framework/source/c4d_shader.h` | Public APIs and SDK sample; SDK terms retained; SDK files are not copied or modified. The VPBUFFER_RGBA/SetLine/OcioConverter path and the ready InitRenderStruct/BasicTransformColor were used instead of a custom color implementation. |
| `core/worker_client.h`, `tests/worker/worker_client_tests.cpp` | Own Windows adapter on top of the already verified Cyclex IPC contract | GPL-3.0-or-later; one transport for the SDK plugin and the native test. Its creation is necessary for the separate worker; there is no ready compatible IPC in LuxC4D/CCSycles. Do not present this new glue as borrowed ready-made IPC. |

## Native parameter fix (2026-10-22)

plugin/source/lux_parameter_access.h adapted from <local>/LuxC4D/src/utilities.cpp getParameterLong/Real/Vector/String, SHA 7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164, Marcus Spranger (abstrax), GPL-3.0-or-later. Updated DescID.SetId(DescLevel), DESCFLAGS_GET::NONE, Int32/Float; GetParameter kept as the required path to native parameters. Zero raw-container values of C4D 2027 are not taken as actual light color/brightness.

## Custom renderer callback adaptation (2026-10-22)

renderer.cpp adapts the public SDK usage sequence in Maxon SDK specialist Manuel's [RenderEngine: Showing rendering process](https://developers.maxon.net/forum/topic/11774/renderengine-showing-rendering-process/4): RENDER/open, SkipRenderProcess, INNER/open. This is API control-flow adaptation, not a copy of the forum example's rainbow renderer, allocation or loop code. The remaining renderer/LuxC4D notices are retained. SDK 2026.3 c4d_tools.h and c4d_videopostdata.h are checked read-only. Existing pixel/color code continues to use the official [Maxon GitHub OCIO example](https://github.com/Maxon-Computer/Cinema-4D-Cpp-API-Examples/blob/55bd2ff16df7e4ade24c5aed9aba8433dbfb5432/plugins/example.image/source/examples_ocio.cpp), local revision 55bd2ff16df7e4ade24c5aed9aba8433dbfb5432. The SDK/upstream repositories are not modified or redistributed by this change.

## Native preview panel (2026-10-22)

`plugin/source/preview.cpp` adapts public SDK patterns from local `<local>/Cinema-4D-Cpp-API-Examples`, revision `55bd2ff16df7e4ade24c5aed9aba8433dbfb5432`, official upstream https://github.com/Maxon-Computer/Cinema-4D-Cpp-API-Examples:

- `plugins/example.main/source/gui/memstat.cpp`: CommandData-owned asynchronous GeDialog, Open, RestoreLayout and timer pattern.
- `plugins/example.main/source/gui/asynctest.cpp`: GeUserArea attachment and DrawBitmap pattern. Gradient/demo application code is not copied.
- `plugins/example.image/source/examples_ocio.cpp`: OcioConverter::Init and documented rendering-to-view color conversion; no hand-written gamma/tone curve.
- `frameworks/core.framework/source/maxon/thread.h` in SDK 2026.3: dedicated ThreadRef::Create/Start/Cancel/Wait, rather than deprecated C4DThread or a custom OS thread. `c4d_plugin.h` ENDACTIVITY/SHUTDOWNTHREADS lifecycle is followed.

SDK/upstream files are read-only and not copied wholesale. Existing Maxon SDK/sample conditions are retained; the SDK license is not replaced by the Cyclex GPL notice. New panel/controller/copy/synchronization glue is Cyclex GPL-3.0-or-later. Actual scene translation continues to use the existing attributed LuxC4D adaptation; actual renderer/IPC continues to use the already recorded Cycles worker/core client. No AYON or Qt code is included. AYON was inspected as a Qt integration reference only.

## Progressive output (2026-10-22)

`worker/main.cpp` now reuses the existing attributed `worker/pass_buffer.{h,cpp}` from CCSycles (Apache-2.0, Robert McNeel and Associates, source SHA 492e2814a96ff7fbf35db3261c71321fd4926a09). It is compiled into the worker; its full original notice is retained. The ready mutex/tile-copy/snapshot buffer is used directly rather than reimplemented.

`FrameOutput::update_render_tile` uses the public OutputDriver interface of pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604, Apache-2.0, Blender Foundation. Local `src/session/output_driver.h`, `src/integrator/path_trace.cpp`, `render_scheduler.cpp` and CCSycles `src/ccycles/ccsession.cpp` were consulted read-only. GitHub source: https://github.com/blender/cycles/tree/main/src/session . Session/OutputDriver are not forked, upstream files are not edited. New feature negotiation, immutable mapping/ACK loop and UI handoff are Cyclex GPL-3.0-or-later glue. Existing Maxon panel/color provenance remains valid.

## Native tags, menus, multi-light and Live IPR (2026-10-22)

- `plugin/source/tags.cpp`, `plugin/res/description/tcccamera.res`, `tcclight.res`, `tccobject.res`: TagData Init/GetDDescription/registration and description structure adapted from LuxC4D SHA `7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164`, `src/luxc4dcameratag.cpp`, `src/luxc4dlighttag.cpp`, `src/luxc4dportaltag.cpp`, corresponding descriptions. Marcus Spranger (abstrax), GPL-3.0-or-later; notices retained. Fields/defaults/selection commands are Cyclex adaptations for SDK2026.3.
- `plugin/source/scene_export.cpp::FindRenderTag`: LuxC4D same SHA, `src/utilities.cpp::findTagForParamObject`, GetTag/GetCacheParent loop, GPL-3.0-or-later. Object exclusion uses the existing attributed hierarchy inheritance mechanism.
- Menu build uses public C4DPL_BUILDMENU/GetMenuResource/InsData API documented at https://developers.maxon.net/docs/cpp/2026_3_0/page_manual_module_functions.html and consulted in official Maxon examples `main.cpp`, local SHA `55bd2ff16df7e4ade24c5aed9aba8433dbfb5432`. Container iteration/selection commands are new Cyclex glue. Object Manager resource names were read from the actual C4D2027 runtime; SDK/sample source remains read-only.
- Live detection uses public GetHDirty/timer patterns consulted in official Maxon examples `plugins/example.main/source/gui/activeobject.cpp`, same SHA. Debounce/restart controller is new Cyclex code, retaining the existing official Maxon panel/thread/color API use; no SDK implementation copied.
- `worker/scene_builder.h`: existing direct Cycles PointLight/Object pattern extended to a loop, radius and camera panorama through public setters from pinned Cycles SHA `a456b761034dda42c32eef9f4aae0fa5a5c9f604`, Apache-2.0, Blender Foundation (`src/scene/camera.{h,cpp}`, `src/scene/light.{h,cpp}`). No copied/reimplemented camera math or light kernels. Schema2/3 codec and capability negotiation are new Cyclex glue. Existing CCSycles progressive buffer attribution still applies.

## Preview bulk conversion / bitmap reuse (2026-10-22)

preview.cpp uses ready SDK2026.3 OcioConverter::TransformColors/BasicTransformColors from c4d_shader.h and AutoAlloc::Disconnect/Assign from ge_autoptr.h, extending the existing official Maxon OCIO example adaptation (Cinema-4D-Cpp-API-Examples SHA55bd2ff16df7e4ade24c5aed9aba8433dbfb5432). No SDK/upstream files copied or modified. Ownership-exchange, cached rows, scale selection and timing glue are Cyclex GPL-3.0-or-later. PrevizRender ideas only: no application source copied. Phong/Principled sources evaluated read-only; implementation planned in docs/reference/materials.md.

## Build2026.10.22.05 source-only: normals/materials and responsive display

`plugin/source/scene_export.cpp` adapts `LuxC4D/src/luxapiconverter.cpp::convertAndCacheObject`, SHA7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164, Marcus Spranger (abstrax), GPL-3.0-or-later: ready CreatePhongNormals retrieval/ownership. Original full Lux notice remains. Native NormalTag read uses public SDK2026.3 c4d_basetag.h; evaluated cache normals and assignment glue are adapted for our cloned document. Polygon selection/TextureTag use public C4D API on top of existing attributed Hierarchy inheritance.

`worker/scene_builder.h` corner normals adapt Blender `intern/cycles/blender/mesh.cpp`, SHA3894a0daa57f61a2c73c20156ef50817c1808170, Copyright2011–2022 Blender Foundation, Apache-2.0 (verified SPDX header). Notice retained in the adapted file. Cycles pinned a456b761034dda42c32eef9f4aae0fa5a5c9f604 provides ready ATTR_STD_CORNER_NORMAL/packed_normal and ShaderGraph DiffuseBsdfNode/EmissionNode/AddClosureNode. No BSDF, normal generation or upstream codebase reimplemented/modified. SessionParams::threads public API used to reserve interactive CPU headroom. Single source version header, time slicing, lifecycle controller and schema4 glue are Cyclex GPL-3.0-or-later. No PrevizRender application code included.

Source changes only; not compiled, installed or host-verified at user's explicit request.

## Cycles capability catalogue / disabled placeholders (2026-10-23)

docs/ROADMAP.md, docs/reference/cycles-features.json and future UI resource entries use https://docs.blender.org/manual/en/latest/render/cycles/index.html and linked render/object/camera/light/material/world/GPU/baking pages as a factual feature checklist (reviewed latest title Blender5.2LTS). Documentation prose/images not copied. Own grouping, phase/status classification, parameter IDs and disabled UI guards are Cyclex GPL-3.0-or-later. These placeholders do not implement Cycles features or change SDK/upstream files. All previous LuxC4D resource/TagData/renderer notices retained.

## Phong correctness and Clay preview — 2026-10-23, build2026.10.23.02

Existing LuxC4D `CreatePhongNormals`/corner permutation adaptation remains in use (SHA
7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164, GPL-3.0-or-later, Marcus Spranger).
SDK2026.3 public `CalcFaceNormal` in c4d_baseobject.h and inverse-transpose API
are used to match native normal orientation to the emitted triangle winding,
including baked mirror parity, while retaining authored corner variation. No
SDK implementation or upstream repository is modified.

Pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604, Apache-2.0,
`src/scene/mesh.cpp::pack_shaders`, `src/util/types_normal.h` and
`src/kernel/geom/triangle.h` were consulted read-only: corner normals override
flat/smooth flags and a packed zero is not a usable missing-normal sentinel.
The existing Blender corner-attribute adapter now fills flat corners with
Cycles `cross`/`safe_normalize` geometric normals before `packed_normal`.
No custom normal generator, integrator or BSDF is introduced.

Clay ExportOptions, toggle button, schema-preserving override, reuse of the
existing Scale cancellation/restart controller and focused regression test
are Cyclex GPL-3.0-or-later glue. Scene materials are not rewritten.

## Own Cyclex material node space — 2026-10-23, build2026.10.23.03

`plugin/source/material_nodes.cpp`, `material_nodes_components.h` and the JSON
resource layout in `plugin/res/nodes` adapt official Maxon C++ examples at
55bd2ff16df7e4ade24c5aed9aba8433dbfb5432:
https://github.com/Maxon-Computer/Cinema-4D-Cpp-API-Examples/tree/55bd2ff16df7e4ade24c5aed9aba8433dbfb5432/plugins/example.nodes .
Relevant blocks: source/space/{customnode-customnodespace.cpp,nodespace_impl.cpp,
nodesystemclass_impl.h,previewimageprovider_impl.cpp,nodespaceviewportmaterial_impl.cpp},
source/command/create_node_material.cpp and the end-node/node-space resource
descriptions. Copyright MAXON Computer GmbH, including 2022 command notice.
The repository LICENSE is Apache-2.0, preserved verbatim in
licenses/Maxon-Examples-Apache-2.0.txt. This applies to the public examples;
the proprietary SDK frameworks retain their separate SDK conditions.

Adaptations: own IDs/assets and only nine uniform Principled inputs, native
creation/Undo, resource registration and unload lifetime, viewport exchange and
fast base-color swatches. Toy demo workloads/random colors/gradient nodes and
the demo's import/export/observer subsystems are not copied. Swatches do not
pretend to be Cycles sphere previews. No Qt or Redshift plugin/nodes/assets/code.

`worker/scene_builder.h` calls the existing pinned Cycles PrincipledBsdfNode
public setters; Cycles SHA a456b761034dda42c32eef9f4aae0fa5a5c9f604, Apache-2.0.
Blender shader.cpp at3894a0daa57f61a2c73c20156ef50817c1808170 remains the shader
graph reference. No BSDF implementation or renderer core is copied/reimplemented.
MaterialValues, schema5/feature128, validation, material deduplication, transport
glue and new regression cases are Cyclex GPL-3.0-or-later. Existing LuxC4D
assignment/Hierarchy/Phong and Maxon color handling notices remain in force.

## 2026-10-23 .05: geometry limits and transport

No new third-party code imported. Reused own frame mapping/handle ownership pattern for scene transport; new glue GPL-3.0-or-later. Inspected pinned SDK2026.3 c4d_baseobject.h CreatePhongNormals/CalcFaceNormal and pinned Blender intern/cycles/blender/mesh.cpp triangle/corner-normal adapter. Existing LuxC4D/Blender notices remain. c4d_shader_introspect reviewed as a shader/port reference; no geometry fix taken from it.

## 2026-10-23 .06 viewport fallback

Adapted error-handler pattern from pinned Maxon example.nodes/source/space/nodespaceviewportmaterial_impl.cpp, NodeSpaceViewportMaterialExample::GetMaterialParameters. Existing Apache-2.0 notice covers this source; omitted demo DbgStop. Connected constants use documented SDK GraphNode::GetEffectivePortValue; no third-party node evaluator copied.

## 2026-10-23 .07 prepared Area Light adapter

AreaLight setter sequence adapted from pinned Blender intern/cycles/blender/light.cpp (2011-2022 Blender Foundation, Apache-2.0); existing Blender attribution in worker/scene_builder.h retained. SDK native LIGHT_AREADETAILS fields and LuxC4D disc/rectangle dimensions inspected. IPR uses Blender session.cpp nonblocking draw principle, not copied Blender host event code. No vendor sources changed.

## 2026-10-23 .08 — persistent IPR source

Read pinned Blender 3894a0daa57f61a2c73c20156ef50817c1808170
intern/cycles/blender/session.cpp (synchronize/view_draw) and mesh.cpp; adapted
Session reuse/reset/start and dirty mesh/BVH update principles. Existing Blender
Apache-2.0 attribution in worker/scene_builder.h retained. Worker uses the actual
pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604 Session, Progress,
RenderScheduler, Mesh and Shader implementations; no new scheduler/BSDF copied.

Public editor-move notification and thread-context guards verified in SDK2026.3
ge_prepass.h/c4d_general.h. CoreMessage/CheckCoreMessage pattern reuses Maxon
example.main/source/gui/asynctest.cpp (existing Maxon Apache-2.0 notice applies).
Revision IPC, mailbox, cancellation/ACK drain, first-frame backpressure and bridge
tests are own GPL-3.0-or-later glue. No upstream files changed or new repositories
downloaded. PrevizRender code is not imported.
# Host capture cache (.09, source only)

`plugin/source/scene_export.cpp` reuses the existing attributed LuxC4D traversal,
camera selection and Cyclex material/light conversion. New cache/mapping and
invalidation glue is GPL-3.0-or-later project code. Design reference: Blender
`intern/cycles/blender/sync.cpp` at `3894a0daa57f61a2c73c20156ef50817c1808170`,
separate shading/transform/geometry dirty handling; no Blender dependency graph
implementation copied. SDK 2026.3 public dirty flags, tag info and Matrix APIs.
No changes to pinned reference repositories or SDK.
# .10 interaction reference review (no copied source)

RhinoCycles `454a5b30fa78effff33c44e0ba0464074ff71a20`, Apache-2.0:
`RenderEngines/ViewportRenderEngine.cs` and `Database/{ChangeDatabase,ObjectDatabase}.cs`
informed queued change categories and render-loop update design. CyclesForMaya
`b6b86fb605d941185420203b570faf934cb595f1`, MIT:
`plug-ins/renderer/CyclesRenderer.py` was checked and found to be a batch XML
export/render path, not a live IPR model. .10 C4D callback/worker-priority
changes are original project glue; no code imported from either repository.

## 2026-10-24 — .13 trace review and observation follow-up

Re-read pinned Blender intern/cycles/blender/session.cpp::view_draw and
synchronize for separate camera sync, ready_to_reset and try_lock semantics.
No new upstream code imported. The fixed-size C4D camera observer reuses this
project's attributed LuxC4D-derived Stage/Render View camera selection and
existing wire matrix/FOV conversion in scene_export.cpp. Trace metadata,
progress revision propagation and timing markers are Cyclex GPL-3.0-or-later
glue. SDK and reference repositories remain unchanged. Direct camera transport
is still planned; this observation work must not be described as that feature.

## 2026-10-24 — direct camera and presentation candidate .14

`shared/camera_update.h`, fixed-slot host arbitration, optional protocol feature
2048, compatibility callbacks and regression fixtures are original Cyclex
GPL-3.0-or-later glue. No SDK/STL object layout is serialized. Existing LuxC4D
camera selection and transform/FOV conversion are reused in the camera reader;
the conservative dirty guard uses public SDK2026.3 object/tag/layer APIs.

Pinned Blender session.cpp::view_draw (3894a0daa57f61a2c73c20156ef50817c1808170)
is the reference for camera sync separate from geometry and nonblocking draw.
The worker calls the actual pinned Cycles Session::reset/start/set_navigating
and native Camera setters (a456b761034dda42c32eef9f4aae0fa5a5c9f604, Apache-2.0).
Its previously attributed SyncScene camera setters are factored into SyncCamera;
no renderer/BSDF/scheduler implementation is copied or replaced. Maxon OCIO and
BaseBitmap display remain on the main thread. QueryPerformanceCounter measures
bounded presentation slices. Upstream references/frameworks are unchanged.

## 2026-10-25 — PLAN-15 foundation, source only

Production client/protocol/worker and geometry export are based on the preserved
.13 source archive, not the failed .14 camera guard. Existing attributions for
LuxC4D hierarchy/normal conversion, CCSycles accumulation and pinned Cycles
session/output code remain applicable. No upstream or SDK files are modified.
Pinned Blender session.cpp::view_draw was rechecked for camera observation and
nonblocking locking. Maxon SDK2026.3 GeUserArea::Redraw, GeDialog::SetDefaultColor,
HDIRTYFLAGS and ThreadRef::Wait(Seconds(0)) were checked in local headers.

core/preview_foundation.h, its unit fixture, local UI epoch/state, manual Reload
arbitration, shared time-window presentation accounting and trace additions are
original Cyclex GPL-3.0-or-later adapter glue. No new renderer, BSDF, scheduler
or color transform implementation is introduced. Display retains the existing
Maxon bulk OCIO/bitmap path. The new local epoch does not implement a wire ACK.

## 2026-10-25 .18-selection-r7 — Polygon Selection assignments (source only)

The existing attributed LuxC4D hierarchy/export adapter now resolves native
TextureTag restrictions across source/cache ancestry. It uses public SDK2026.3
SelectionTag::GetBaseSelect, BaseSelect::GetRange/GetDirty and BaseObject::GetCacheParent.
The local c4d_baseselect.h documented range loop and Maxon TextureTag manual were
consulted; no SDK implementation or vendor repository was changed or copied.
Reference behavior: https://help.maxon.net/c4d/2026/en-us/Content/html/TTEXTURE-ID_TAGPROPERTIES.html
and https://developers.maxon.net/docs/cpp/2025_3_0/page_manual_texturetag.html .
Field ordering, assignment resolution, tag stamps and generated polygon-path
preflight are Cyclex GPL-3.0-or-later glue. Existing LuxC4D notice is retained.
Existing prepared r6 resolution/light/transport/model edits were preserved by
three-way merge; their pending unit checks remain in tests/shared/scene_delta_tests.cpp.
The merged plugin and worker were compiled successfully. Installation and host verification are pending; tests were not run at the user's explicit choice.

## PLAN-16 M1 UV attributes (2026-10-25, source only)

Own versioned Mesh field 3, capability negotiation, validation and UV capture are
Cyclex GPL-3.0-or-later glue. The emitted polygon/corner map extends the existing
attributed LuxC4D/Cyclex triangulation in scene_export.cpp without changing its
winding, mirror or Phong conversion. UVWTag::GetDataAddressR/Get, String UTF-8
conversion and tag dirty counters use public SDK 2026.3 c4d_basetag.h/c4d_string.h.
No SDK implementation is copied. Cycles attribute APIs (TypeFloat2,
ATTR_ELEMENT_CORNER, ATTR_STD_UV) and ready tangent attribute conventions were
consulted in pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604, Apache-2.0,
Blender Foundation; upstream is unchanged. Actual MikkTSpace generation will use
Mesh::update_tangents in M7 when normal-map graphs request it; M1 invalidates stale
tangent attributes and does not implement a tangent generator. UTF-8 decoding
reuses the existing project protocol validator. No new builds or tests were run
for this source-only checkpoint, and the installed plugin/worker were not replaced.

## PLAN-16 M2a MaterialDesc and socket deltas (2026-10-25, source only)

Portable graph schema, generation-tagged values, allowlist validation, mailbox
retired-socket filtering and negotiation are original Cyclex GPL-3.0-or-later
glue. The adapter continues using the existing SDK effective constant reader and
working-space material conversion; it does not implement a BSDF or color transform.
Worker graph copying adapts the public clone/connect pattern in pinned Cycles
`src/scene/shader_graph.cpp::ShaderGraph::copy_nodes` (Blender Foundation,
SPDX-FileCopyrightText: 2011-2022 Blender Foundation, Apache-2.0), at
`a456b761034dda42c32eef9f4aae0fa5a5c9f604`. Canonical graphs remain editable;
render copies are finalized/optimized by the unchanged upstream renderer.
The exact ready Principled/Diffuse/Emission/AddClosure/Color/Value socket APIs
were read in scene/shader_nodes.cpp, shader_graph.h and graph/node.h.
No upstream/SDK implementation is changed. Prepared unit source cases have not
been executed; no compile, render, Cinema launch or installation took place.

## PLAN-16 M3 Object Tag group overrides (2026-10-25, source only)

Group inheritance, new active parameter IDs, versioned container migration,
portable Object fields 3-7, negotiation and Compositing diagnostics are original
Cyclex GPL-3.0-or-later adapter glue. Existing LuxC4D notices in tags.cpp and
the hierarchy exporter are retained. Public SDK2026.3 BaseContainer presets,
NodeData::Message, MSG_MULTI_DOCUMENTIMPORTED and native Tcompositing defaults
were read locally; no SDK implementation is copied or changed.
The ray-mask adapter follows Blender intern/cycles/blender/util.h
object_ray_visibility and object.cpp property dispatch (Blender Foundation,
SPDX-FileCopyrightText: 2011-2022 Blender Foundation, Apache-2.0). The pinned
Cycles object.h/object.cpp ready setters and native default values are reused;
the kernel visibility flags remain internal to the worker. No new shading,
shadow, matte or motion-blur algorithm is implemented. Worker Object::tag_update
handles native invalidation. New tests are source cases only, not executed.
No build, Cinema launch, visual test or installation occurred.

## PLAN-16 M4a Material Tag / UV binding (2026-10-25, source only)

The attributed LuxC4D/Cyclex FaceMaterials precedence and BaseSelect range
loops are reused in a common FaceAssignments resolver. Winning tag/owner metadata
is retained without introducing a second assignment algorithm. Own binding IDs,
split wire fields, status flags, validation and worker dispatch are original
Cyclex GPL-3.0-or-later glue. Native TextureTag::GetMl/GetScale and SDK2026.3
Ttexture parameter IDs were consulted; vendor sources are unchanged.
UVW ordering is documented by Maxon:
https://help.maxon.net/c4d/en-us/Content/html/5748.html
and the texture matrix is documented at
https://developers.maxon.net/docs/cpp/2025_3_0/page_manual_texturetag.html .
No projection or UV generator implementation is copied. Cycles' ready
Mesh::set_used_shaders, per-triangle shader indices and attribute storage are
reused. These source changes do not implement image sampling or context kernels.
Prepared binding contract cases were not compiled or executed; no new binary,
host/visual test or installation was performed.

## PLAN-16 M5a Image Texture (2026-10-26, source only)

Native node description/URL/enum resources and GraphNode GetConnections/Inhibit
use the already attributed Maxon SDK2026.3 example.nodes lazy-description and
create_node_material patterns. GenerateTexturePath, MaxonConvert, URL schemes,
and the URL GUI are public SDK mechanisms; vendor implementations are unchanged.
The allowlist reader, MaterialDesc v2, path cache, enum mapping, and per-UV shader
variant lifetime are original Cyclex GPL-3.0-or-later glue.

Cycles is pinned to a456b761034dda42c32eef9f4aae0fa5a5c9f604. Ready
scene/shader_nodes.cpp ImageTextureNode/RGBToBWNode/AttributeNode and
scene/shader_graph.cpp connect/ConvertNode/clone are used. ImageManager,
ImageHandle sharing and util/colorspace.cpp detect_known_colorspace implement
the actual loading, metadata, filtering, alpha and builtin color conversion;
no image sampler or decoder was rewritten. Cycles notices remain Apache-2.0,
SPDX-FileCopyrightText 2011-2026 Blender Foundation (see upstream file headers).

The in-process worker OCIO configuration reuses the OpenColorIO public API
from the bundled dependency headers. Its ready ExponentWithLinearTransform
sRGB curve uses gamma=2.4, offset=0.055 as in the local Blender
release/datafiles/colormanagement/config.ocio sRGB entry; the worker reference
space is linear Rec.709, so no Blender XYZ-reference matrix is copied.
No upstream, SDK or Cinema installation file is modified. No build, test,
Cinema launch, visual check or installed-binary replacement was performed.

## Geometry auto-update .24 (2026-10-26, source only)

This extends the already attributed LuxC4D/Cyclex evaluated-cache exporter,
not a second geometry translator. Public SDK2026.3 DIRTYFLAGS DATA/CACHE/MATRIX,
GetCache/GetDeformCache and existing main-thread traversal are reused. No SDK
implementation or third-party tree was changed. Per-root replacement, fresh IDs,
tombstone buffer retirement and trace counters are original Cyclex GPL-3.0-or-later
glue. The existing worker paths use ready pinned Cycles Object/Mesh deletion,
resize_mesh, tag_position_modified and tag_update for topology/attribute changes.
Existing triangle winding, corner normals and Phong conversion are retained.
No new BVH, deformation, cache-evaluation or rendering algorithm is implemented.
No build, automatic test, Cinema launch, visual check or installation occurred.

## Material capture isolation .27 (2026-10-26, source only)

IPR reuses the attributed LuxC4D/SDK Exporter in references-only mode; no second
geometry converter, Phong implementation or material precedence resolver is added.
Ready MaterialDesc LegacyGraph/LegacyParameter, mailbox generation filtering and
pinned Cycles Diffuse/Emission/AddClosure shaders provide the error placeholder.
Existing Maxon GraphNode/Result, BaseArray move/resize and BaseLink mechanisms
are reused. Explicit input-rejection marks, per-material staging, transition
diagnostics and Clay material refresh are original Cyclex GPL-3.0-or-later glue.
No SDK/upstream/Cinema installation file or worker implementation was changed.
Source review only: no compilation, automatic/host/render/UI test or installation.

## Two Surface families and image URLs .28 (2026-10-26, source only)

Standard Surface reuses our attributed Maxon example.nodes descriptions,
CreateEmptyGraph/GraphTransaction/LoadTemplate and existing Principled-to-Cycles
adapter. Its GUI groups follow the SDK example.main customgui GUI-description
group/groupid/defaultopen format. Existing asset/port IDs are preserved.
No Redshift implementation, renderer, license code or external node space is used.

Virtual image paths use the ready public SDK2026.3 core.framework maxon/urlfile_cache.h
FindOrCreateUrl/GetCacheUrl/GetSystemPath pattern, intended for libraries requiring
a physical fopen path. SDK JobRef/StrongRef own the I/O work/cache lifetime; the
bounded request queue and atomic publication are original Cyclex GPL-3.0-or-later
glue. Existing LuxC4D-style GenerateTexturePath handles ordinary files, while pinned
Cycles ImageTextureNode/ImageManager/OIIO continue to handle pixels and filtering.
Empty File bypasses an image link in our adapter; no Cycles sampler was modified.
No SDK/vendor/Cinema installation file or worker was changed. Read-only source/scene
inspection only; no build, automatic/host/render/UI test or installation in this slice.

## Family UI names and native UVW transform .29 (2026-10-26, source only)

Cycles B/C are display labels over the existing attributed own node assets; no
Redshift implementation is used. Asset, command and socket IDs remain unchanged.
LuxC4D src/luxtexturemapping.cpp::LuxUVMapping, Marcus Spranger (abstrax),
GPL-3.0-or-later, revision 7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164, supplies
the C4D GetParameter Offset/Tiles semantics: scale=Tiles, translation=-Offset*Tiles.

Read-only CCSycles audit: mcneel/CCSycles b668554798df2545eae49e76a68669f015a12d5d,
cycles submodule 492e2814a96ff7fbf35db3261c71321fd4926a09. Its C# MappingNode
and C-API mapping setters demonstrate reuse of ready Cycles coordinate nodes.
CCSycles wrapper copyright Robert McNeel and Associates, Apache-2.0; no C#/Rhino
implementation or modified kernel was copied into Cyclex.

Worker uses the already linked pinned Cycles MappingNode (POINT), shader_nodes.cpp
and kernel/svm/mapping_util.h, Blender Foundation Apache-2.0 notices retained.
Signed scale and ready MappingNode do all sampling transformations; no sampler,
projection kernel or normal conversion is reimplemented. Binding v2/capability,
stable variant cache and invalid-input diagnostics are Cyclex GPL-3.0-or-later glue.
No vendor/SDK/Cinema installation files changed. Source preparation and reading only:
no compilation, automatic/host/render/UI test, scene mutation or binary replacement.

## UV Context M6a and Normal/Bump M7 .32 (2026-10-27, source only)

Pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604, Blender Foundation,
Apache-2.0: ready scene/shader_nodes.{h,cpp} MappingNode/AttributeNode/NormalMapNode/
BumpNode and ShaderGraph clone/connect; scene/geometry.cpp + scene/mesh.cpp reuse
the bundled MikkTSpace tangent implementation for named corner UV attributes.
Worker links these existing nodes; no sampling/projection/normal/tangent kernel
is copied, modified or rewritten. Blender intern/cycles/blender/shader.cpp
(3894a0daa57f61a2c73c20156ef50817c1808170) was read for API/parameter mapping.

CCSycles b668554798df2545eae49e76a68669f015a12d5d, Robert McNeel and Associates,
Apache-2.0: csycles/ShaderNodes/{MappingNode,NormalMapNode,BumpNode,ImageTextureNode}.cs
and native ccycles setters were reviewed. No C#, Eto/Rhino API or modified old
Cycles core is introduced. Existing LuxC4D GetParameter Offset/Tiles adapter and
its GPL-3.0-or-later notices above remain the Passthrough source.

Maxon SDK2026.3 example.nodes source/gui/hybriddatatype.{h,cpp} and core.framework
datatype.h/dataserialize.h supply the native datatype registration/DescribeIO
pattern, adapted for a connection-only UV Context token. Existing attributed
node description/resource and GraphNode/transaction paths are reused. SDK
example copyright/Apache-2.0 attribution already recorded above applies.

Original Cyclex GPL-3.0-or-later glue: bounded graph reader, effective local/
global Context lowering into native allowlist nodes, portable MaterialDesc v3,
capability bit19, absolute socket fields, UV-name resolution and stable Binding
variant versions. New nodes work through the existing ImageManager/ACK/delta paths.
Only own source/resources/docs are changed; upstream/SDK/Cinema files are not.
No compilation, automatic/host/render/UI tests, application launch or install.

## Material converter .33 (2026-10-27, source only)

Original Cyclex GPL-3.0-or-later glue:
`plugin/source/material_converter{,_exchange}.inc`, options/report/Undo/menu wiring,
portable MaterialDesc v4/capability bit20 and typed image-channel/color-adjust adapter.
The Maxon SDK 2026.3 ready C++ `example.nodes/source/exchange/materialexport_command.cpp`
export configuration/parameter iteration pattern is adapted (copyright MAXON Computer
GmbH, SDK example Apache-2.0 terms, same SDK/example attribution as above).
Native GraphNode/NodesLib/GraphTransaction/document Undo APIs are used directly.

Pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604, Blender Foundation,
Apache-2.0: scene/shader_nodes.{h,cpp} SeparateColorNode RGB and VectorMathNode
MULTIPLY_ADD reused through existing linked Cycles, ready ShaderGraph conversions.
No kernels, pixel split algorithm or external Python renderer wrappers are copied.

Reference-only downloads under <local>/MatConverters are not vendored/distributed
with Cyclex. All source URLs, exact SHAs and local files are recorded in
DOWNLOADS.json/AUDIT.md. Read for concepts/API facts: renderEngine, TexToMatO,
JV/AR scripts, DazToC4D (Apache-2.0), MMD Tool (GPL-3.0), fal generator (MIT),
ColorToMaterial/ptrsuder/Maxon examples (Apache-2.0). No third-party module was imported,
installed or run, and no source from these reference checkouts was copied into the bridge.
FabLink's paid/restricted LICENSE prevents treating it as freely reusable; no code copied.
Missing root licenses in several public repos were not treated as permission to copy.
Motion-Synthesis contains a download-link README, not usable converter source.

Only own source/resources/docs changed. Source preparation/read/diff only;
no .33 build, automatic/render/host/UI/unit tests, application launch or installation.

Release follow-up 2026-10-28: .33 compiled and installed with explicit user permission;
native SDK API/macro corrections above, no new third-party code or dependencies.
No automatic/unit/host/render/UI tests or application launch performed.

## Converter source-image retention .36 — 2026-10-28

Original Cyclex GPL-3.0-or-later bounded glue in material_converter_images.inc
and material_converter_classic.inc. Uses existing public SDK2026.3 GetAllAssets /
AssetEntry, Material/ReflectionLayer/GetParameter, stored GraphNode values and
native B/C Image/GraphTransaction/Undo. No new renderer, bitmap codec or baking.
API facts/review: MatConverters TexToMatO/renderEngine, DazToC4D (Apache-2.0, SHA
ba11ada8a1db, previous audit records full download identity), local user-supplied
AR_Scripts_1.72 material/export scripts and existing pinned AR1.78 snapshot.
No code from these Python scripts was copied or executed; missing license is not
treated as permission. SDK example and Cycles attributions above remain applicable.
User-authorized live material inspection via MCP was read-only. New converter
source was not compiled or run; no tests, scene conversion, renderer or installation.

## Converter .37 native-normal correction — 2026-10-28, source only

Original Cyclex GPL-3.0-or-later glue: native Normal enable/link gating,
omission of no-op/unsupported normal chains, full SDK GetClone source backup for
Add Space, reuse of existing Undo/publication. No new BSDF, shader evaluator or IPC.
Reference-only read: local Poliigon importer (explicit proprietary LICENSE.txt;
no code copied/executed), renderEngine material_maker role/valid-path rules,
official Boghma/Poliigon pages and M-Jigar Megascans fix README. Public SDK APIs
were used directly; third-party modules were not installed, copied or run.
Read-only MCP scene diagnosis was user-requested. No scene edits, tests, build
or installation in this source-preparation step. See docs/reference/materials.md (current scope; original checkpoint in Git/backup).


## 2026-10-29 — PLAN-16 automatic PBR / Feedback / camera (.38 source)

Pinned references unchanged: Blender `3894a0daa57f61a2c73c20156ef50817c1808170`,
Cycles `a456b761034dda42c32eef9f4aae0fa5a5c9f604`, LuxC4D
`7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164`.

- Blender `intern/cycles/blender/camera.cpp` (Apache-2.0 adapter): perspective
  aperture-radius formula and analytic camera socket usage adapted to C4D units;
  original Blender Foundation attribution retained in existing worker adapter.
- LuxC4D `src/luxc4dcameratag.cpp`, GPL-3.0-or-later, Marcus Spranger: screen-window
  film-offset arithmetic adapted alongside the already attributed scene_export.cpp.
- Maxon public SDK `c4d_reflection.h`, `lib_layershader.h`, xslafilter/colorizer/fusion,
  orscamera.h; example.main layershaderbrowser; example.nodes MaterialExport and
  GeDialog/MessageData examples used as API references. No SDK implementation copied.
- Local MatConverters Redshift helpers and saved public graph export used only
  to verify asset/port identifiers (Standard/OpenPBR, texture, splitter/maker).
  No third-party converter code, proprietary scripts or assets copied/executed.
- New neutral material description/expression readers, independent BuildInfo,
  Feedback journal/queue/dialog and wire glue: original Cyclex GPL-3.0-or-later.
  Renderer remains ready pinned Cycles nodes; no new BSDF/image/normal renderer.

Status: source inspection and diff only, no build, runtime or tests.


## .46 Render Settings / PV / NET adapter — 2026-10-31

No upstream files changed. Existing pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604
(Apache-2.0) supplies Session, BufferParams/OutputDriver, integrator/film, passes,
Denoiser/RenderBuffers. Blender sync/session and CCSycles setting wrappers were
consulted as API references; their existing notices/licenses remain unchanged.
Public Maxon SDK 2026.3 DescriptionCustomGui/VideoPost/bitmap/NET APIs and example
patterns are adapted under the existing SDK example terms; no private APIs or
vendor renderer implementation was copied. New adapter/wire/task glue: GPL-3.0-or-later.
Primary references: https://developers.maxon.net/forum/topic/11774/renderengine-showing-rendering-process/4
and https://developers.maxon.net/docs/cpp/2026_3_0/page_overview_teamrender.html .
Native Team PV command number 300002144 was observed in the original command
enumeration https://gist.github.com/black1277/27f72d3f95f377d08b7a8dea0c5962ab ;
only the numeric fact is used, not code. Runtime GetCommandName guards presence;
the 2026.3/2027 launch requires host acceptance, not assumed compatibility.


## .46.1 Cubic/final capture source adaptation (2026-10-31)

Cubic uses Maxon public GenerateUVW/UVWTag on a detached native tag clone, then the
existing corner/topology UV serializer and worker binding. Native geometry is not
reimplemented; SDK code is called, not copied. New cache/publication/retry glue is
Cyclex GPL-3.0-or-later. The published opmg/texopmg contract and actual texture
axis/offset behavior still require host acceptance. No upstream files were modified.
Details: internal docs (not included)..

## B1 source receipts — 2026-11-03, source only

`tools/manual_build.ps1` extends the existing own GPL-3.0-or-later build helper.
It uses built-in PowerShell Get-FileHash, public .NET ZipArchive/SHA256/File.Replace
and read-only Git HEAD/diff commands. No archive format, compiler, installer,
third-party SDK, renderer or runtime is reimplemented or copied. The observed
working-tree snapshot does not claim isolated inputs, matching symbols or a full
Cycles runtime. Script/source preparation only: no CheckOnly/build/test/install.

## Save Here / alpha / AOV catalog — 2026-11-03, source only

Own GPL-3.0-or-later adapter reuses the existing final-frame/common-Look code and
public Maxon 2026.3 VideoPost, description, token, BaseBitmap::Save/AddChannel,
MultipassBitmap::Alloc/GRAYf APIs, and Windows MoveFileEx. The SDK example.main
vpcolorize/paint_saver_test and example.image color management patterns were
consulted as API references; no SDK implementation/private UI/codecs copied.
`shared/aov.h` records factual pass names/channels/dependencies from pinned Cycles
Apache-2.0 scene/pass.cpp/get_info. All export routes remain unavailable; no new
kernel/pass implementation or capability is claimed. Existing attribution retained.
Source reading/diff only: no compilation, script/codec/host/render/test/install run.

## M6–M8 surface nodes / Ramp — 2026-11-04, source only

Pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604 public shader node classes,
socket names/enums and RGBRamp native array setters are reused via API.
Cycles Apache-2.0 / Blender Foundation notices remain in third_party; no kernel,
SVM, BSDF/noise algorithm or upstream source was modified or copied into glue.

Maxon Computer GmbH SDK2026.3 example.nodes/source/space/gradientpreviewprovider.cpp,
nodespace_impl.cpp and example.nodes/res/nodes gradient bundle descriptions are
adapted for GradientSampler, native variadic gradient GUI, DescriptionFinalizers
and PreviewImageProvider. Existing Maxon SDK example terms apply to those adapted
patterns/resource fragments; original project glue remains GPL-3.0-or-later.
Own IDs replace example IDs; no dependency on the installed example plugin, private
API, new rasterizer or editor toolkit. Bounded extraction/LUT IPC/capability logic
and validation are original glue. SDK2026.3 is the source contract, not proof of
Cinema2027 runtime compatibility. Reading/diff only; no build/test/host/install.

## H1 Spline → native Cycles Curves — 2026-11-04, source only

Maxon SDK2026.3 public c4d_baseobject.h SplineObject/GetRealSpline/GetLineObject/
LineObject and existing TagData Description/Undo are called through API. No native
interpolation, private editor, spline solver or SDK implementation was copied.
Pinned Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604 scene/hair.{h,cpp}, attribute.h,
Object and Blender intern/cycles/blender/curves.cpp supply factual socket/API/layout
reference for native Hair geometry. Existing Apache-2.0/Blender notices retained;
SDK and third_party unmodified, no SVM/kernel/BVH fork. Own CurveDesc LE validation,
snapshot/delta/lifetime/capability glue is GPL-3.0-or-later. Native resources extend
the existing Object Tag without adopting any third-party UI code or icons.
Prepared source, not compiled/installed/tested or verified in Cinema2027.

## B2.1 process-local platform foundation — 2026-11-04, source only

Original GPL-3.0-or-later glue wraps Windows Heap/Interlocked/SRW/Event APIs and
POSIX malloc/pthread/clock_gettime plus compiler __atomic builtins. The Darwin
relative condition wait preserves a monotonic deadline; no BLI, SDK, Cycles or
other third-party implementation was copied. Existing mailbox algorithms and
Windows transport/path implementation are reused within the project. No new
runtime dependency, wire field or SDK object crosses IPC. Prepared tests are
original source and were not executed. SDK/upstream are unmodified. This is not
a verified macOS renderer, build or runtime package; Metal/OIDN remain upstream
API references pending the corresponding implementation/acceptance stages.

## B2.2 Darwin OS transport foundation — 2026-11-04, source only

Original GPL-3.0-or-later headers wrap public Darwin posix_spawn, AF_UNIX peer
credentials, shm_open/mmap, poll and waitpid APIs. Namespace/marker ownership,
read-only publication and session cleanup are original project glue. Apple XNU
spawn.h/un.h/posix_shm.h were consulted for public flags and limits; no Apple,
BLI, Blender, SDK or Cycles implementation source was copied into these headers.
BLI_subprocess/BLI_mmap remain behavior/limitations references only. Cycles
a456b761034dda42c32eef9f4aae0fa5a5c9f604 Metal/OIDN code and pinned arm64 gitlink
5a140a8ccc8c070221b1b06e2c6f89f136c5758d are unchanged. Device selection/MetalRT,
kernel status, memory observations and errors still require our worker integration.
Native fixture source is original and unexecuted; no build/runtime support claim.

## Scene Converter prototype / Blender SVG icons — 2026-11-04

prototypes/converter retains 15 original icons from local Blender
release/datafiles/icons_svg: node_material, file_image, material, duplicate,
render_still, outliner_ob_light, outliner_ob_camera, color, image_data, forward,
preferences, info, linked, viewzoom and node. Blender Foundation/contributors
notices and supplied COPYING/GPL-license.txt accompany the originals. Exact
paths and SHA-256 are in assets/icon-sources.json; no CC0 claim or relicensing.
Inline SVG sprite strips editor metadata, prefixes IDs and uses currentColor;
geometry is preserved. HTML/CSS/demo state glue is original Cyclex project code.
This is a standalone source mockup, not copied Blender UI/editor implementation.

## Native Scene Converter — 2026-11-04, source only

Public Maxon SDK2026.3 GeDialog/Group/ScrollGroup/TabGroup, SimpleListView
(example.main/source/gui/listview.cpp ownership pattern) and BitmapButtonCustomGui
API are reused; no private Cinema UI code. Existing Cyclex reader/graph/Undo glue
is extended, without worker/wire/SDK/upstream changes or pixel gamma algorithms.
Nine Blender SVGs from the prototype originals plus a brand tint are rasterized
by bundled sharp into ten64px PNG files under plugin/res/icons/converter_*.png.
converter-sources.json records original hashes/tints; supplied Blender COPYING
and GPL license text accompany the resources. Geometry unchanged, no CC0 claim.
Originals and upstream attribution are tracked in licenses/blender-icons.
Source preparation only; no build/test/host/install or visual compatibility claim.

## Compact converter — 2026-11-05

Public Maxon SDK2026.3 GeDialog, RenderData GetClone/Insert/SetActive,
Trsobject and GetParameter are API references. RS Object parameter numeric facts
are from installed Cinema2026/2027 Redshift res/description/trsobject.h; no
Redshift source implementation or proprietary header dependency is copied.
Mapping/owned preflight/Undo publication glue is original GPL-3.0-or-later.
Existing Blender icon notices remain in standalone prototype; native panel now
uses standard Cinema controls. No upstream/SDK/worker changes. Source only.

## CPU Noise/Voronoi port (N8) — 2026-11-05

`plugin/source/material_viewport_noise.inc` is a direct C++ transcription of the
pinned Cycles kernels (build/deps/cycles-source, commit
a456b761034dda42c32eef9f4aae0fa5a5c9f604): `kernel/svm/noise.h` and
`fractal_noise.h` (BSD-3-Clause, adapted by Blender from Open Shading Language;
Sony Pictures Imageworks Inc. et al., Blender Foundation), `kernel/svm/noisetex.h`,
`voronoi.h` and `util/hash.h` (Apache-2.0, Blender Foundation; Jenkins lookup3 hash
public domain, PCG 2D/3D/4D hashes after Jarzynski & Olano). 2026-11-25 (MaterialNodes=11):
extended to Perlin 1D–4D with all fractal types (fBM, Multifractal, Hybrid, Ridged,
Hetero Terrain), all Voronoi features/metrics/dimensions (smooth F1 and distance to
edge after Inigo Quilez, MIT, as credited in voronoi.h), and `checker.h`, `wave.h`,
`magic.h`, `brick.h`, `white_noise.h`, `gabor.h` (Apache-2.0, Blender Foundation; Gabor
after Lagae et al. 2009, Tavernier et al. 2019, Tricard et al. 2019) from
third_party/cycles at the same commit. One generic N-dimensional template replaces the
per-dimension kernel copies with identical hashes, loop orders and formulas; notices
kept in the file header. `tools/nodes_procedural_textures.py` only writes Cyclex node
descriptions (own code). Both
licenses are GPL-3.0 compatible. Row-parallel evaluation glue uses the public Maxon
ParallelFor API. ACEScg→linear Rec.709 matrix (worker OCIO space and viewport) is the
published ACES AP1→sRGB/Rec.709 Bradford matrix. Source only, not built.

## macOS source sync — 2026-11-05

Existing claud3 chunked-mailbox logic is reused through the existing platform
primitives. The C runtime qsort sorts the same POD Sent records by unit/id/kind/
field, replacing std::sort to preserve the shared no-STL/no-SDK boundary; no new
sort implementation or runtime dependency. MaterialNodes level negotiation is
reused in the relocated Windows client. Upstream/SDK unchanged; source only.

## 2026-12-04 — user icons

`plugin/res/icons/cyclex_camera.{svg,png}` (Camera tag, Add Camera tag, Add > Cyclex Camera),
`cyclex_ipr.{svg,png}` (Cyclex IPR) and `cyclex_ipr_viewport.{svg,png}` (Cyclex IPR (Viewport))
are artwork supplied by the user in `icons/` (Camera tag, IPR, IPR Viewport), PNGs resized from
256 to 64 px. The camera icon replaces the Blender-derived `outliner_ob_camera` copy (2026-11-02);
the light icon is still Blender-derived.

## 2026-12-28 — Cycles pin moved to v5.3.0

Pinned Cycles is now b3f6262640f1a2f2d10b55b6ffccbf310ce0f981 (tag v5.3.0, Apache-2.0),
unmodified; earlier entries keep the revision they were written against
(a456b761034dda42c32eef9f4aae0fa5a5c9f604). Precompiled libraries: lib-windows_x64
4d0478217fd7f53e785cdbac95de8f726f35cd55, lib-macos_arm64
15fb54980d88e6e1a19ae050faf5fbbd1db6364c. New shared library in the package:
KTX-Software (`ktx.dll` / `libktx.dylib`, Apache-2.0 with parts under other licenses listed by
that project), taken unmodified from those libraries. No upstream code was copied.

## 2026-12-28 — DLSS license text (planned, no code)

`licenses/third-party/nvidia-dlss/NVIDIA-RTX-SDKs-LICENSE.txt` is the unmodified `LICENSE.txt` of
https://github.com/NVIDIA/DLSS, tag v310.9.1 (commit 374959484e79a640feaba44c93ac8cfb0a03f5b5).
No SDK file or code is added or used. The structure in TODO DL1 was read from Cycles v5.3.0
(commit b3f6262640f1a2f2d10b55b6ffccbf310ce0f981, Apache-2.0): `integrator/denoiser_dlss.*`,
`denoiser*.cpp`, `render_scheduler.cpp`, `path_trace.cpp`, `scene/integrator.cpp`, `scene/film.cpp`.
Decompiled code of other products is not a source for this work.
