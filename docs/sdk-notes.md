# SDK notes — Cinema 4D 2026.3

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
