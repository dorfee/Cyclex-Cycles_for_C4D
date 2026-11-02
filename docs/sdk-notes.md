## 2026-11-02 — native image drop and categories

SDK2026.3 node_spaces.h: IMAGENODEASSETID + IMAGENODEPORTS register native
canvas/connector image drop. Tuple requires Color output, Url input and two
Int frame inputs, with relative NodePaths. BuiltinAssetLoadersNew supplies
module-owned assets to the built-in repository; CategoryAsset plus UI INFO
MENUCATEGORY controls the browser category. NODE::BASE::CATEGORY is distinct.
Service ports default to zero and are optional when reading old graphs.
Multi-file/Asset Browser drop, category display, provider invalidation and
old-scene upgrade in C4D 2026/2027 remain UNVERIFIED; no host runs performed.
[Checkpoint](CYCLEX_AUTHORING_CHECKPOINT.md).

## 2026-11-01 — particle source contracts

SDK2026.3 lib_particlegroupobject.h: positions accessor is equivalent to
GetPointR(); Radius/Color channel count=0 with positions present means the
attribute was not allocated. ColorA32 uses float RGBA, not byte RGBA.
Pinned Cycles PointCloud stores position as packed_float3 (12 B), not float3
(16 B); VertexColor is not among PointCloud's supported standard attributes.
Use named TypeColor/TypeFloat + ATTR_ELEMENT_VERTEX. AttributeNode scalar value
is Fac; Alpha is 1 for an existing Float attribute. No Default Value socket exists.
Particle color-space and GPU Download/cache behavior in C4D: UNVERIFIED.
[Prepared fixes](PARTICLES_REVIEW_FIXES_2026_11_01.md). No build/run performed.

# SDK notes — Cinema 4D 2026.3

## 2026-10-30 — missing image asset / typed repository absence

SDK AssetRepository::FindLatestAsset documents a null description for no match;
GetDependencyFromAssetUrl provides type and IdAndVersion Tuple<Id,Id>, and
GetRepositoryScope preserves scoped/project resources. assets.h states name/db
query items only aid diagnostics. Do not turn query filename into a disk lookup.
Use this public lookup on the existing IO job before UrlFileCache. Missing asset
is recoverable input data; repository/OOM/protocol failures retain strict policy.
MCP Social_v7: asset normalization fails, FindLatestAsset file_3bb2f80ecccebc51
IsNullValue=true; Python bool(null AssetDescription wrapper) misleadingly true.
The C++ APIs are verified in headers; Python maxon lacks some of these bindings.
[Source changes/limits](ASSET_IMAGE42_FIX.md).


## 2026-10-30 — Flat / color domain / shared Color Layer

MCP C4D2027 same session b4d0408e2481: detached factory TextureTag.GetMl basis
is diagonal 100, GetScale=(100,100,100); no insertion/evaluation or scene edits.
Binding raw matrices retain native lengths; scale axis+translation to Cycles units
once and owner translation only. Default size must not be multiplied twice.
Cycles public TextureCoordinate Object output is object-local at shading time;
inverse tag frame yields C4D UV (.5+.5*x,.5-.5*y), prior graph flips image V once.
Binding metadata hash must include axes, not just UV offset/tiles. Pinned kernel
closure.h accepts scene-linear RGB then performs closure-specific max/min;
OCIO RGB outside [0,1] is not itself an invalid scalar weight. NaN/Inf/ranges for
other socket types remain errors. Bit26 negotiates paired native shading semantics.
Public maxon::Id::GetConcatenated has three arguments; layer ports concatenate
in two steps. Color Layer supports color-only Normal/Add/Multiply with masks;
advanced alpha/Porter-Duff and implicit premult details are explicitly approximate.
Sources/restrictions and pending checks: [Office fixes](OFFICE_MATERIALS42_FIXES.md).


## 2026-10-30 — L0 live descriptions / GeData / loader observation

Untitled 2, C4D2027: Orslight=1036751, REDSHIFT_LIGHT_TYPE=10000, enums 0..7;
all 8 objects CheckType(Olight)=false. Native Olight=5102/LIGHT_TYPE=90002.
119 RS + 79 native runtime rows; description defaults often absent, custom
RS texture/IES values inaccessible through Python remain unknown. Python int
does not prove C++ DA_LONG/DA_LLONG. Public c4d_gedata.h defines DA_LLONG/GetInt64;
legacy lux::Integer calls GetInt32 unchecked. Do not conflate it with corrected
maxon::Data Int64 material reader. L0 source logs actual boundary GeData.
Pinned Cycles exposes virtual OIIOImageLoader load_metadata/load_pixels/
load_pixels_tile, and ImageManager add_image(loader, params, builtin=false).
ImageLoader::equals checks typeid before filepath equality. Thin observer
delegates decoding/cache/color and return values; handles still share manager
resources. First consumer attribution is explicit, not a full resource-use graph.
New Diagnostic19/bit25 negotiated; bounded UTF-8 packets, control-thread pipe
publication, drain before terminal frame, stale revision/epoch rejection.
Source/API/diff review only; compile/host/CPU/OptiX acceptance pending.
[Parameters](LIGHT_PARAMETERS.md), [checkpoint](LIGHTS_L0_CHECKPOINT.md).


## 2026-10-29 — .41 Int64 / RS weight / canonical URLs, compile exit0; host pending

RsConstant теперь читает maxon::Int64 тем же публичным typed Get API, что Int32;
enum не сравнивается с Python/int32 по предположению. RS Standard использует
base_color_weight, OpenPBR сохраняет прежнее имя base_weight; связанное значение
обрабатывает прежний RsWeight. Loose retention использует тот же SourceImageReference,
что inventory, без загрузки пикселей и объединения разных color/data вариантов.
Release plugin compiled exit0 (1 attempt(s)) and installed; worker unchanged.
No tests/host/worker/render launched. Host acceptance pending.
[Build report](BUILD_2026_10_29_41.md), [срез](MATERIAL_READER41_CHECKPOINT.md).

## 2026-10-29 — read-only binding audit: direct material reference и early return

TextureTag.GetMaterial доступен в Python2027. Ссылка совпала с TEXTURETAG_MATERIAL,
GetDocument и единственным равным материалом документа для44 прочитанных тегов.
C4D UniqueID creator200000219 raw bytes совпали с adapter GUID; wall/Steps object
equality=True. GUID клонированных документов не использовать как глобальный ключ.
NeedsBinding учитывает принятые ImageTexture/UvMap/NormalMap; Bump/UV Context сами
по себе не достаточны. BindingShader early return !hasBindings предшествует flags.
GetRoot/GetViewRoot children содержат pseudo port roots >/<: в диагностике перед
GetInputs/GetValue нужен фильтр NODE_KIND.NODE. Новый обход18 CC-графов успешен.
Wall source Bump.inputtype=Int64(0), поэтому fallback0 здесь не меняет его тип.
Это source/authoring evidence, не дамп принятых shader/flags. Launcher не сохраняет
stderr, CSV хранит лишь счётчики; CINECYCLES_WORKER_TRACE_DIR сейчас не задан.
[Полный аудит](OFFICE_MATERIALS40_BINDING_AUDIT.md).

## 2026-10-29 — read-only MCP .40: RS Int64 enums, Base Weight и проекции

Host2027 session0ad060e4000e: RS bumpmap.inputtype GetPortValue возвращает
maxon.interface.Int64, значения normal1/height0 у обеих Monstera source graphs.
Текущий RsConstant поддерживает Int32, но не Int64; это подтверждённое несоответствие
runtime datatype, не ошибка Phong/Normal Tag меша. RS Standard имеет
standardmaterial.base_color_weight, на 27" Monitor - Screen значение0;
reader сейчас ищет base_weight и получает fallback1. OpenPBR mapping проверить
отдельно. TextureTag runtime enums: Spherical0, Cylindrical1, Flat2, Cubic3, UVW6;
Decoration Wall использует Flat2. C++/SDK/reference sources не менялись.
[Полная диагностика и пределы проверки](OFFICE_MATERIALS40_DIAGNOSIS.md).

## 2026-10-29 — .40 typed light fallback / image identity, compile exit0; host pending

- Public olight.h: native Area Shape Disc0/Rectangle1; other shapes are currently
  unsupported by this adapter. Exporter now reports this capability separately
  from invalid values and allocation failures; live LightFields can skip one
  entity using existing presence/tombstone records and recover with a full record.
- Public orslight.h + live MCP: RS TYPE parameter10000=3 Area and
  AREA_GEOMETRY parameter11010=4 Mesh for the office Retro03 source. RS source
  is not IsInstanceOf(Olight); evaluated native Light caches pass the old bridge.
  Native and RS shape enum integers must not be confused or guessed by name.
- Preview Begin returns Bool; a normal false bypasses iferr_scope_handler.
  The common StartExplicit failure boundary is needed for Error Feedback on
  both Bool failure and Result-error, with actual document/epoch.
- GenerateTexturePath canonicalization used by RememberImage was absent from
  status comparison. Shared SourceImageReference plus emitted-node/source URL
  identity handles relative/absolute and asset/cache paths without loading loose maps.

MCP reads were inspection only, no scene edits, evaluation or render. Release
plugin .40 compiled exit0 (1 attempt(s)) and installed; worker unchanged.
No tests/host/worker/render launched. Host acceptance remains pending.
[Build report](BUILD_2026_10_29_40.md), [evidence and limits](SCENE_TOLERANCE40_CHECKPOINT.md).

## 2026-10-29 — .39 viewport / normals, compile exit0; host UNVERIFIED

DLL Release собрана и установлена, 2 попытки. Windows macro RGB потребовал
SampleRgb; SDK iferr declaration scope — отдельное имя effectiveSpecular.
Тесты/Cinema/worker не запускались. [Отчёт](BUILD_2026_10_29_39.md).

- `c4d_baseobject.h`: CreatePhongNormals requires a Phong tag. Maxon Normal Tag
  manual says Normal Tag also requires Phong; with both, authored normals override
  the Phong angle. Preserve authored corners, inverse transpose and mirror rules.
  `PolygonObject::GetPhongBreak()` returns EdgeBaseSelect (BaseSelect subclass),
  whose GetDirty can participate in the existing geometry-state hash.
- `c4d_reflection.h`: TRANS_COLOR/BRIGHTNESS/TEXTURE/MIX_MODE/MIX_STRENGTH are
  the public layer mask offsets (live MCP parameter526930: Layer Mask Amount=.5).
  PBR lobe coverage is our explicit approximation, not a C4D equivalence claim.
- `nodematerialexchange.h:Initialize/GetMaterialParameters`: original graph access
  safe here; **ConfigureTextureProviderRequest is called during redraw and graph
  access is unsafe**. New provider/configure only use copied native dictionaries.
  No retained BaseMaterial/GraphNode/BaseDocument in the texture provider.
- `datadescription_node_bundles.h`: native viewport TYPE is static; there is no
  dynamic Metallic, Coat/Sheen/SSS or height-Bump channel. BASE/SPECULAR_NORMAL
  are OpenGL tangent RGB in [0,1], neutral (.5,.5,1), each with a weight.
- `previewimageprovider.h`: SamplesFloat32 is RGBA Vec4<Float32>; publish strong
  const refs, exact positive dimensions. Host owns FLIPVERTICALLY; don't flip
  buffers again. TEXTURE_RESIZE requests are honored within documented safety caps.
- `gfx_image.h`/`gfx_image_pixelhandler.h`: LoadTexture/GetPixelHandler row access,
  RGBA F32. FORCECOLORPROFILECONVERSION is needed to guarantee profile conversion
  even within RGB; data maps keep source values. URL cache pins decoded files;
  buffers live independently after decode. Cancellation cannot interrupt inside
  a blocking decoder/cache API itself.
- `datetime.h`: IoGetTime(MODIFIED) returns seconds-resolution UniversalDateTime.
  It contributes to the snapshot hash on exchange queries, not a file watcher.

Adapted lifecycle/image APIs: installed SDK2026.3 `example.nodes/source/space/`
and `example.image/source/examples_color_management.cpp` (exact hashes in provenance).
[Source slice and pending checks](VIEWPORT_TEXTURES_CHECKPOINT.md).

## 2026-10-29 — .38 source facts, no compile/host validation

- Public `lib_layershader.h`: GetFirstLayer/GetNext/GetType/GetParameter; shader
  link is `BaseLink*` in GeData::GetVoid, folder first child is LayerShaderLayer*.
  Inspector reference: example.main/source/gui/layershaderbrowser.cpp. Activation,
  blend and folder state are read via API, never by choosing first child Bitmap.
- `xslafilter.h`, `xslacolorizer.h`, `xslafusion.h` supply explicit source DescIDs.
  Fusion Normal + Blend + Mask maps to native Cycles color Mix/Math. Other modes
  are deliberate Base fallback with source-path diagnostics.
- `c4d_reflection.h` supplies Fresnel mode 1 Dielectric / 2 Conductor, data ID
  offsets and layer flags. Layer display-order assumption (index0 top) requires
  manual Livery.2 verification; no acceptance claimed from source inspection.
- `orscamera.h` supplies BOKEH_ENABLED=8002, FOCAL_LENGTH=500, effective APERTURE=1006,
  virtual FOV_HORIZONTAL=1008/FOV_VERTICAL=4600, focus/target/offset and analytic
  aperture properties. No public autofocus mode in pinned header. Manual/link
  policy and image-bokeh/distortion/exposure limitations are explicitly reported.
- Reuse public RS virtual FOV getters for sensor fitting. LuxC4D screen-window
  offset convention applies positive film Y downward. Blender camera.cpp uses
  lens_mm*1e-3/(2*fstop) for perspective aperture radius. Units remain existing .01.
- Maxon graph reads use stored PortValue and explicit connections outside Draw.
  RS output asset in saved Monstera evidence is `...redshift4c4d.node.output`
  (not only `...nodes.core.output`). Channel Splitter/Color Maker + scalar ramps
  were read from existing evidence, without a new host/MCP run.
- GeDialog + MessageData/GetTimer/SpecialEventAdd implement Feedback. UTF-8 queue
  holds only copied values; main event writes JSONL and updates UI. Core protocol
  Hello/HelloAck remains exactly8 bytes; BuildInfo is a separate negotiated type18.

[Implementation/status/limitations](NATIVE_PBR38_CHECKPOINT.md).

## 2026-10-28 — hidden Orscamera, graph stamps, UV image boundary (.37 source)

Pinned SDK ge_prepass.h defines Orscamera=1057516. Live MCP in mercedes.c4d:
GetEditorCamera has that type, is absent from object roots, standard camera DescIDs
read aperture36/focal35/projection0 or orthographic/shift0. GetSceneCamera may return
that same editor pointer. Only Ocamera is downcast to CameraObject; Orscamera editor
uses the existing GetParameter adapter. Authored RS camera features remain unsupported.
GraphModelInterface.GetModificationStamp is public (graph.framework/maxon/graph.h:700).
The source observer uses it only outside Draw, with per-material fallback polling.
Pinned Cycles util/image_metadata.h:76 defaults oiio_load_pixels flip_y=true; cpp:666+
uses negative read_y_stride. Adapter adds native Mapping (u,1-v) AFTER C4D tag/context,
preserving raw UV/tangent/Phong buffers. MappingNode defaults to POINT in shader_nodes.cpp.
These are source facts, not host rendering or orientation test PASS.
[Full checkpoint and pending manual matrix](IPR_UV_CAMERA37_CHECKPOINT.md).

### 2026-10-28 — Preview data read context, source inspection

- `c4d_general.h`: GeIsMainThreadAndNoDrawThread means the main thread itself is
  outside drawing; it does not prove no parallel viewport thread is running.
  StopDrawViewsThread is the public draw-thread barrier; StopAllThreads remains
  explicit-start only. Never wait/stop editor tasks from SceneHookData::Draw.
- `ge_prepass.h` EVENT includes NO_PREPARE_SCENE and NO_MANAGER_UPDATES; a
  redraw after the protected read need not execute generators/expressions anew.
- `c4d_baselist.h`: BaseList2D GetHDirty exists on objects, not just documents.
  Coarse object/ancestor data guards must be host-verified for cache/tag edits.
- `thread.h` Wait forwards to ThreadServices::Wait; `threadservices.h:99` states
  false on timeout. Existing zero-time drain is a real completion check, not a
  substitute for freeing resources while a job is still running. No thread
  cleanup change inferred from the shortened ThreadInterface comment alone.
- Public references: [Thread Utility Manual](https://developers.maxon.net/docs/cpp/2024_0_0/page_manual_threadutility.html),
  [UVWTag R/W handles](https://developers.maxon.net/docs/cpp/23_110/page_manual_uvwtag.html).
  A const/read-only UV getter is not by itself proof of a write; .33 concurrent
  capture/viewport stacks justify a guarded candidate, not a proven causal claim.

### 2026-10-28 — explicit material output, source inspection only

- SDK 2026.3 `nodespace.framework/source/maxon/node_spaces.h:96–102` documents
  MATERIALENDNODEIDS as a priority-ordered array: first asset ID wins ambiguity.
  New Output is first; saved B/C Surface end IDs remain fallback. Multiple explicit
  Output nodes are rejected by capture, not selected by incidental traversal order.
- GraphNode::GetId returns InternedId; its Id conversion is explicit in fid.h.
  The capture entry uses an explicit cast instead of relying on implicit conversion.
- Connection-only Shader token follows the existing typed Context/DescribeIO
  pattern. No closure evaluation or document mutation is requested during capture.
  Both native data and GUI descriptions are supplied. Host/load/save remains pending.
- Pinned Cycles `scene/shader_nodes.cpp` declares MixNode (Fac/Color1/Color2),
  MathNode MULTIPLY (Value1/Value2), MixClosure (Fac/Closure1/Closure2) and
  Transparent BSDF (Color). Native modes and readback use these socket names.
- `util/image_metadata.cpp` IGNORE writes alpha=1 before sampling; SVM image Alpha
  is sampled f.w. Thus an auxiliary native ImageTexture IGNORE + Clip separates
  image-domain coverage from file alpha, retaining Cycles filtering. Actual output,
  edge behavior and supported formats still require user visual acceptance.

### Renderer integration and reuse (2026-10-21)

- `VideoPostData::Init(GeListNode*, Bool isCloneInit)`, `GetDDescription(const GeListNode*, Description*, DESCFLAGS_DESC&) const` are verified in pinned `c4d_nodedata.h`. LuxC4D Init/LoadDescription blocks are adapted to these signatures. Detached allocation cannot assume a document or active RenderData. Clone initialization must not reset saved settings.
- The full resource package must include `res/c4d_symbols.h` and `strings_en-US/c4d_strings.str`, even when empty; description/container/STRINGTABLE names must agree and renderer controls belong under `ID_VIDEOPOSTPROPERTIES`. The GUI host probe caught missing fields despite successful DLL loading/default initialization. See [Maxon on mandatory global resources](https://developers.maxon.net/forum/topic/10824/14272_could-not-initialize-global-resource) and [VideoPost description parent](https://developers.maxon.net/forum/topic/13401/setting-node-dirty-does-not-trigger-an-update/14). `tools/check.ps1` now checks required source resource files before plugin builds; runtime parsing still needs a real host check.
- `VideoPostData::RenderEngineCheck` (`c4d_videopostdata.h`, lines 653–689) can disable render-settings tabs for our renderer. Disable unsupported multipass, AA, Options, stereo, NET and material override; keep Output/Save. This callback does not intercept arbitrary commands or disable Redshift toolbar buttons.
- `CommandData::GetState` (`c4d_commanddata.h`) controls the registered command's own enabled/hidden state. No supported global foreign-command state setter was found in the pinned SDK or the [Maxon explanation](https://developers.maxon.net/forum/topic/12849/disable-a-command-plugin). Do not modify private plugin structures/vtables or Redshift installation and do not claim that all Redshift actions are blocked.
- CCSycles tiled output was isolated as a worker-only `PassBuffer`; linear float values and row direction are retained as supplied. Validation covers dimensions/overflow, exact tile length, destination bounds, atomic rejection, owned snapshots and concurrent publication. No Cycles-to-C4D orientation or color correctness is proven until actual OutputDriver/IPC/display integration exists.
- User explicitly stopped CLI crash/licensing investigation: do not relaunch native CLI tests until asked. Build/unit checks and ordinary GUI-host MCP checks remain independent.

Local reference: official extended SDK `E:\VIBECODE\Cinema_4D_CPP_SDK_2026_3_0`.

- `frameworks/cinema.framework/source/c4d_videopostdata.h`: `RegisterVideoPostPlugin` takes ID, name, flags, allocator, description, disk level and priority. `PLUGINFLAG_VIDEOPOST_ISRENDERER` marks a render engine.
- Same header: Execute receives borrowed `BaseVideoPost*` and `VideoPostStruct*`; opening/closing callbacks are paired. The `error` pointer may be null. `thread->TestBreak()` detects cancellation. Do not retain these pointers.
- `plugins/example.image/source/plugin_image_api_examples.cpp:117` and `examples_ocio.h:56`: official registration and allocator signatures used as API references. `examples_ocio.cpp:639` shows Execute and render-space buffer access; the buffer/color implementation is not copied into Cinecycles.
- `frameworks/cinema.framework/source/ge_prepass.h:424`: `RENDERRESULT::FAILED` is 11, `USERBREAK` is 6, `OK` is 0. Host refusal tests must inspect the actual result.
- Description resources include `VPbase`; a description is needed for settings UI/persistence checks. Cinecycles currently has no device or sampling controls.
- SDK `CMakeLists.txt`: `MAXON_SDK_CUSTOM_PATHS_FILE` selects an external module list; SDK generates project files and links a plugin `res` directory into the build output. Install resources alongside the DLL.
- UNVERIFIED: 2026.3 host loading/behavior (only a 2027.0 host is available), 2027 SDK compilation, rendering/OCIO output, worker lifecycle and external image handoff. A shared ABI value alone is insufficient proof of compatibility.

## Headless testing

- `c4dpy` starts its native runtime and loads plugins before the script. No manual c4d initialization, editor document or GUI loop should be fabricated. Python `unittest` is part of the runtime; no mock `c4d` or separately installed dummy SDK is accepted.
- Official CLI help requires `-nogui` as the first argument. Render tests use `-render`, frame/output overrides and `g_logfile`. The saved scene selects the renderer; do not override `-engine` to make a failing plugin scene render in Standard.
- `g_additionalModulePath` is process-local and set before c4dpy starts. `BasePlugin.GetFilename()` checks which DLL actually registered the IDs. Adding a path does not disable other installed plugins.
- Python `SaveDocument` without dialog flags and `LoadDocument` without `SCENEFILTER_DIALOGS` are the headless persistence path. Fresh detached documents avoid dependency on `doc`/`op` editor globals.
- API/manual references and exact local runtime evidence: `docs/HEADLESS_TESTING.md`, `docs/STATE.md`. The current CLI startup/shutdown crash remains unresolved; build success is not evidence of a passing native test.

### Local CLI recovery evidence (2026-10-21)

- Windows Application Error (event 1000) consistently points to `resource/modules/io_usd.module/libs/win64/xzlib0.dll`, exception `c0000005`, offset `0x2f5c` in the earlier CLI attempts. This is crash-site evidence, not proof of the original cause.
- Installed `resource/config.txt` documents `g_moduleNegatives` as a semicolon-separated list of module names without path/suffix. Its runtime override is process-local in the test runner; installed configuration is not edited.
- Diagnostic exclusions `io_usd;io_usd.module` let c4dpy reach `Enter the license method:`. No Python completion report was produced. Startup licensing must be configured by the user before claiming a native test pass.
- Explicit exclusions and inherited module configuration are recorded in JSON. A restricted run is never presented as full-installation compatibility.

### Native scene bridge (2026-10-22, compile verified)

- `c4d_basedocument.h:1867–1923`: Hierarchy callbacks and Run(BaseDocument*, Bool, Float, Bool, BUILDFLAGS, void*, BaseThread*) remain available; use EXTERNALRENDERER. The SDK builds evaluated caches. LuxC4D's traversal is adapted rather than duplicated.
- `c4d_videopostdata.h:448–477`: callback order includes INNER/close before shader cleanup. Historical bridge selected this callback. Superseded below by the custom-renderer RENDER/open and INNER/open pattern; output remains UNVERIFIED for the new build.
- `c4d_tools.h:2576+`: VPBuffer::GetBw/GetBh/GetBt/GetCpp, SetLine(...,32,false) provide the output path. First bridge requires RGBA with four components.
- `c4d_shader.h:237+`, `InitRenderStruct::TransformColor`: ready SDK transforms handle OCIO rendering↔linear and classic workflow. No second display transform is applied by bridge. Visual/alpha correctness still requires host testing.
- Windows headers must be followed by `maxon/utilities/undef_win_macros.h` before Maxon headers. Include order is intentional; formatter include sorting is disabled. New plugin sources use Maxon containers, no STL; native client uses Win32 and plain callbacks.
- SDK 2026.3 plugin build passes without warnings; SDK 2027 and host behavior for the new DLL have not been checked. Earlier settings-only host results do not validate this bridge.

### Live 2027 native parameters (2026-10-22)

- Confirmed by live host: Omni public parameters LIGHT_COLOR=(1,1,1), LIGHT_BRIGHTNESS=1 while backing BaseContainer getters returned zeros. Use the already existing LuxC4D GetParameter helpers, adapted to SDK 2026.3, for built-in parameter semantics. Container access remains valid for our own persisted settings, not a universal getter for native nodes.
- DLL loaded/settings PASS does not imply rendering PASS. First host image was black, auto-light worker frame was nonblack but the host produced GUI/null ACCESS_VIOLATION. GUI root cause is unresolved; new host tests stopped.

### Custom renderer lifecycle, compile verified (2026-10-22)

- Maxon SDK specialist Manuel's [custom renderer example](https://developers.maxon.net/forum/topic/11774/renderengine-showing-rendering-process/4) calls VolumeData::SkipRenderProcess at RENDER/open and fills VPBUFFER_RGBA at INNER/open. SDK 2026.3 c4d_tools.h documents SkipRenderProcess as useful for custom renderers; c4d_videopostdata.h documents both callbacks and their order. Cinecycles now follows that existing pattern.
- The OCIO sample on [official GitHub](https://github.com/Maxon-Computer/Cinema-4D-Cpp-API-Examples/blob/55bd2ff16df7e4ade24c5aed9aba8433dbfb5432/plugins/example.image/source/examples_ocio.cpp) remains the source for color/output handling, not the custom-renderer lifecycle. No SDK files were edited.
- This is a lifecycle correction, not a proven GUI crash fix. New DLL compiled but was not installed or executed in the host; no new host render was attempted.

### Native preview panel (compile-only host integration, 2026-10-22)

- User explicitly chose native C4D docking over Qt. Maxon FAQ says other GUI systems are unsupported: https://developers.maxon.net/docs/cpp/2024_4_0/page_maxonapi_faq_application.html . GeDialog async docking pattern is adapted from existing memstat.cpp/asynctest.cpp, not private window handles.
- Main thread owns cloned document, OcioConverter use, bitmap and GeUserArea. ThreadRef owns only IPC execution and writes a private pixel array. The main thread observes Interlocked completion and calls Wait before reading arrays/result/freeing state. Closing cancels and joins before freeing any capture.
- c4d_plugin.h explicitly requires threads/dialogs to be freed on C4DPL_ENDACTIVITY before other plugin shutdowns. Also handle C4DPL_SHUTDOWNTHREADS. PluginEnd provides idempotent cleanup.
- New code compiles with SDK 2026.3 with no warnings. New DLL has not been installed; layout restore, camera fallback on document clones, OCIO image/monitor behavior, Stop/close/host-exit require actual host testing. No new render was started in Cinema.

### Progressive output (2026-10-22)

- Pinned Cycles RenderScheduler::work_need_update_display explicitly returns false for headless mode. For the streaming worker only, background=true/headless=false enables OutputDriver intermediate updates while terminating at the sample limit. No DisplayDriver is installed; no OpenGL window/context is requested by this adapter. CPU and OptiX have been tested, but broader driver compatibility is not implied.
- PassBuffer update/snapshot/mutex from existing CCSycles adaptation is linked into the actual worker. The client confirms consumption only after UnmapViewOfFile and mapping handle close. One immutable mapping in flight is enforced/tested; frame queue growth is avoided by dropping stale unpublished intermediate snapshots.
- Host color conversion and UI remain on main thread under a private pixel read lock; IPC callback does not touch the document/UI. The new progressive panel is compiled, not host-verified. User screenshot verifies only the prior final-frame OptiX path in C4D 2027.

## 2026-10-23: material creation menu and degenerate Phong data

Read from live C4D2027: GetMenuResource("M_MATERIAL_MANAGER"), Create submenu subtitle IDS_MATERIAL_MANAGER_FILE. Reuse C4DPL_BUILDMENU/InsData and guard repeated insertion. CreatePhongNormals can return zero corners for zero-area imported triangles with distinct vertex indices; a zero corner must not abort the whole scene. Current Monstera contains 2201 such triangles. Skip zero-area triangles before reading corners; preserve valid authored normals, use emitted geometric Ng for invalid surviving corners.

## 2026-10-23: connected constant nodes and viewport fallback

GraphNode::GetEffectivePortValue returns a constant computed through incoming nodes/connections; do not blanket-reject connections first. Live C4D2027 ColorA-to-Color conversion verified at Cinecycles base_color. Official example.nodes NodeSpaceViewportMaterialExample::GetMaterialParameters catches errors and returns LoadMaterialDefaults; adopted without DbgStop to isolate unsupported/transient graphs. Dynamic textures still require a separate renderer adapter.

## 2026-10-23 — persistent IPR API research (source only)

- SDK ge_prepass.h documents EVMSG_ASYNCEDITORMOVE for manager updates during
  editor movement. example.main/source/gui/asynctest.cpp demonstrates
  CoreMessage/CheckCoreMessage. Actual modal-drag delivery is UNVERIFIED in .08.
- c4d_general.h requires GeIsMainThreadAndNoDrawThread for operations unsafe
  during drawing. SceneHookData::Draw is a threaded/draw context; do not clone,
  evaluate a document or invoke the dialog's export from it.
- Pinned Cycles RenderScheduler uses background display intervals 1/2s versus
  interactive early 0.1s. Headless suppresses display updates. Interactive Session
  waits for more work at completion; use final OutputDriver tile as completion,
  wake the pause condition and wait before reset. Runtime validation pending.
- Mesh::clear(true) resets baked-transform bookkeeping and retains shader refs;
  tag_position_modified plus tag_update(scene, rebuild) follows Blender mesh sync.
  Shader deletion does not actually remove shaders in this Cycles revision, so
  avoid creating orphan graphs on every IPR edit; reuse nodes or recreate Session
  on layout changes. Background document access remains prohibited.
## Capture cache SDK facts (.09 source, not host-verified)

SDK 2026.3 `ge_prepass.h`: DIRTYFLAGS separates MATRIX, DATA, CACHE,
SELECT and VISIBILITY; HDIRTYFLAGS has document hierarchy/tag/material/shader
and render settings categories. `c4d_baselist.h` exposes GetInfo; `c4d_basetag.h`
defines TAG_EXPRESSION. These support conservative cache admission, not a
replacement dependency graph. Dirty notification timing during modal dragging
is still UNVERIFIED. Reused scene capture must not call Hierarchy::Run on the
live document; the existing evaluated clone remains the fallback.

## 2026-10-27 — UV Context M6a and Normal/Bump, source-only facts

- Maxon core.framework/source/maxon/datatype.h: MAXON_DATATYPE_LOCAL is valid in
  a cpp file and includes declaration plus registration. example.nodes
  gui/hybriddatatype shows DescribeIO/PrepareDescribe/Describe for persistence.
  Own UV Context uses a typed connection token; the capture adapter reads its ports.
- DataDescriptionDefinitionDatabase uses separate _descriptions and
  _guiDescriptions. Both were extended for new nodes; native UiNumber/UiEnum/
  UiBool/UiString controls and Surface C groups are retained. Numeric Vector is
  net.maxon.parametrictype.vec<3,float64>; connection-only Context/Normal have no
  invented custom editor. Plugin/worker compilation verified in .32 (exit 0);
  save/reopen and actual UI remain unverified until manual acceptance.
- Pinned Cycles shader_nodes.cpp: MappingNode POINT inputs Vector/Location/Rotation/
  Scale; NormalMapNode Space/Attribute/Convention and Color/Strength, BumpNode
  Height/Normal/Strength/Distance/Filter Width plus Invert. Native DirectX convention
  is available; no green-channel or V flip added by our adapter.
- Geometry::device_update_attributes calls Mesh::update_tangents(scene,true);
  mesh.cpp requests ready MikkTSpace for named corner Float2 UV attributes and
  normal maps. Named UVs require matching .undisplaced_tangent/sign names when
  NormalMap uses original base. Do not calculate a second tangent basis in C4D.
- Mapping uses POINT: location + rotation(vector*scale), so existing tag mapping
  is scale=Tiles and location=-Offset*Tiles, followed once by Context Mapping.
  Native Object transform/corner normals/winding are untouched in this slice.

## Material converter .33 — verified headers, not host-tested

- SDK 2026.3 `plugins/example.nodes/source/exchange/materialexport_command.cpp`:
  `MaterialExportInterface::Export(BaseMaterial, DataDictionary)`, DIRECT Standard
  Surface and explicit source NODESPACEID. Our call requests IMAGEREFERENCE only,
  resize OFF. Public API may delegate to an installed renderer exporter/mapping;
  this does not prove every renderer provides an exporter or preserves every graph.
  Missing fields are filled by ParameterStorageInterface::LoadDefaults as in the
  SDK simplematerialimport/export examples; no guessed Standard Surface default table.
- `exchange.framework/.../materialparameter.h`: `_parameters` is DataDictionary
  of InternedId/PackedConstantParameter; `_textures` maps Id to typed Data;
  ImageReference carries `_absolutePath`. Missing varying image is an explicit omission,
  not a random filename search or Python library import.
- `datadescription_material_standard_surface.h`: Surface Normal is tangent RGB in
  [0,1], neutral [.5,.5,1], OpenGL/Unity frame. Specular weight is distinct from IOR
  Level, diffuse roughness distinct from specular roughness. Approximation is reported;
  Cycles/Standard Surface equivalence is not asserted.
- `datadescription_instructions.h` + core `fid.h`: enum values are members of the
  attribute object, e.g. `INSTRUCTIONS::COLORSPACE.ENUM_SRGB` (not a flattened name).
  SCALE/OFFSET payload may be Float/Color/Vector; other payloads are reported.
  UV Scale/Offset are Vector2d, per-axis wrapping/mirroring is independently defined.
- `graph.h`: AddChild(empty Id, template) auto-generates a unique UUID. BaseMaterial
  NodeSpace graph creation/removal uses existing public SDK, source graph untouched.
  GraphTransaction/document Undo integration still needs host Undo/Redo acceptance.
- Pinned Cycles `SeparateColorNode` defaults RGB and exposes Red/Green/Blue. Native
  VectorMath MULTIPLY_ADD takes Vector1/2/3 and outputs Vector; ShaderGraph inserts
  ready Color/Vector conversion nodes when linked. Existing ImageManager and socket
  delta update paths are retained, MaterialDesc v4 / capability bit20 gates compatibility.

Reading/diff only for .33: no build, automatic tests, worker or Cinema launch.

### .33 compile corrections and release (2026-10-28)

Verified by successful SDK plugin compilation: InternedId::Create for dynamic option
IDs; NODE::BASE::NAME is declared by maxon/datadescription_nodes.h; escape cancellation
uses GeGetEscTestThread()->TestBreak. Conditional iferr expressions with else require
braced branches, finally declarations require trailing semicolons. Plugin exit0 on
attempt3, worker exit0 on attempt1. No tests or host/worker execution.

## 2026-10-28 — converter image inventory, source .36

SDK2026.3 c4d_basedocument.h: public C++ GetAllAssets (Python GetAllAssetsNew),
GETALLASSETSRESULT OK/MISSING/FAILED. AssetEntry c4d_baselist.h exposes _owner,
_paramId, _nodePath, _nodeSpace, _filename; do not associate by material name.
ge_prepass.h: MULTIPLEUSE and DONOTRESOLVE preserve usage/original references;
do not use NOMISSING when the user wants missing references retained.
Native Material::GetReflectionLayerIndex/GetDataID in c4d_basematerial/reflection.h
avoids fixed layer IDs; REFLECTION_FLAG_ACTIVE controls shading, not inventory.
Diffuse Reflectance + disabled Color was observed read-only over MCP in Livery.2.
Graph stored PortValue/typed URL/path fields can be inspected without evaluating
shader output. SetPortValue writes DESCRIPTION::DATA::BASE::DEFAULTVALUE: read
that authored value for transaction-local filename retention, not a possibly
deferred synthesized/effective PortValue. New implementation is unbuilt/untested.
See MATERIAL_IMAGES36_CHECKPOINT.md for scope and provider limitations.

## .36 compilation follow-up — 2026-10-28

SDK2026.3 DescID has no Int32 constructor: dynamic IDs use CreateDescID(DescLevel(id));
compile-time bitmap parameter uses ConstDescIDLevel. NodesGraphModelRef exposes
GetViewRoot, not GetRoot. Native enum/flag GeData is read as Int32 to avoid C5055.
Verified by successful plugin compilation (second attempt), not host execution.
Build/install: BUILD_2026_10_28_36.md. No automatic tests were run.

## 2026-10-28 — native normal enable / existing converted graph (.37 source)

Live read-only MCP: Porsche native EXT_Carpaint_Inst.1 has Normal OFF/no shader;
converted EXT_Carpaint_Inst has a connected NormalMap with constant black input,
while its Base Color image exists and is connected. For classic materials, native
MATERIAL_USE_NORMAL plus MATERIAL_NORMAL_SHADER gates normal translation; an
arbitrary exchange constant is insufficient. SDK SURFACE_NORMAL documents neutral
RGB (0.5,0.5,1), tangent OpenGL. Raw MaterialExport output was not measured here.
Existing graph SKIP is intentional; a new DLL does not repair stored graphs.
Add Space now prepares a full SDK GetClone backup before creating a graph on
the source. Retention of native data inside the switched source card was not proven;
Undo/backup behavior still needs host acceptance. No source graph was modified live.

## .38 compilation follow-up — 2026-10-29

SDK SourceProcessor requires a separate declaration of an instance after a class
definition and separate value-initialized char-array members. Cinema String and
maxon String concatenation can be ambiguous; native UI/reader diagnostics now
use explicit cinema::String operands. Native String::FindFirst takes a position
pointer. GraphNode::GetValue(PortValue, ...) returns ConstDataPtr: Get<Data>()
provides the explicit value copy for the shared numeric reader. Dynamic RS port
IDs use public Id::GetConcatenated(asset.GetCString(), ".", suffix); Id does not
accept a cinema::String. Slot(Result<void>) now returns maxon::OK explicitly.
All verified by final Release plugin compilation, not host execution.
Worker compiled successfully on its first attempt. No automatic tests were run.
See BUILD_2026_10_29_38.md for paths, independent identities and pending acceptance.

## .38.1 startup lifecycle — 2026-10-29

Never instantiate GeDialog globally in a module: c4d_gui.cpp:188 immediately
uses C4DOS_Cd->Alloc, before the host initializes that API during DLL loading.
Own the dialog in registered CommandData (existing PreviewCommand pattern).
Global Feedback Display was replaced by a nullable pointer to the command-owned
dialog. Auxiliary Feedback registration no longer rejects all PluginStart.
Source/API finding; DLL compiles, but host reload was not executed by the agent.
Installation is now flat plugins/Cinecycles with one DLL. See BUILD_2026_10_29_38_1.md.


## .46 source API findings (2026-10-31; runtime UNVERIFIED)

SDK 2026.3: GeDialog::DestroyWindow returns void; BaseArray uses CopyFrom;
OcioConverter::Init creates an owned converter; DeleteObj releases it.
VPBuffer can be cast to MultipassBitmap; progress SetData constants are public.
SetLine's documented contract does not specify alpha association: acceptance gate.
RDATA_RENDERREGION borders are Int32; their edge inclusivity needs host acceptance.
lib_net.h defines native NET callbacks, NetRenderGetAssetFromServer and NetSendData.
NET frameBmp is the destination, not an assumed local render buffer. Headless main
queue and custom message delivery need explicit host tests.
Core progress callbacks retaining revision must capture it by value across reuse.
