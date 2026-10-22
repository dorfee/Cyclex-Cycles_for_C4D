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
