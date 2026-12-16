// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Temporary development IDs. Replace all with Maxon-issued IDs before publishing.
inline constexpr cinema::Int32 kCinecyclesStatusCommandId = 1987654321;
inline constexpr cinema::Int32 kCinecyclesRendererId = 1987654322;
inline constexpr cinema::Int32 kCinecyclesCameraTagId = 1987654330;
inline constexpr cinema::Int32 kCinecyclesLightTagId = 1987654331;
inline constexpr cinema::Int32 kCinecyclesObjectTagId = 1987654332;
inline constexpr cinema::Int32 kCinecyclesEditorProbeId = 1987654333;
inline constexpr cinema::Int32 kCinecyclesCameraCommandId = 1987654340;
inline constexpr cinema::Int32 kCinecyclesLightCommandId = 1987654341;
inline constexpr cinema::Int32 kCinecyclesObjectCommandId = 1987654342;
inline constexpr cinema::Int32 kCinecyclesMaterialCommandId = 1987654350;
inline constexpr cinema::Int32 kCinecyclesStandardMaterialCommandId = 1987654351;
inline constexpr cinema::Int32 kCinecyclesConvertMaterialCommandId = 1987654352;

inline constexpr cinema::Int32 kCinecyclesFeedbackCommandId = 1987654353;
inline constexpr cinema::Int32 kCinecyclesFeedbackEventId = 1987654354;

inline constexpr cinema::Int32 kCinecyclesViewportDiagnosticsCommandId = 1987654355;
inline constexpr cinema::Int32 kCinecyclesViewportDiagnosticsEventId = 1987654356;

inline constexpr cinema::Int32 kCinecyclesViewportProbeCommandId = 1987654357;

inline constexpr cinema::Int32 kCinecyclesRenderCommandId=1987654358;
inline constexpr cinema::Int32 kCinecyclesAdvancedCommandId=1987654359;
// Private completion notification, not a command or a worker protocol ID.
inline constexpr cinema::Int32 kCinecyclesPreviewEventId = 1987654334;

// 1987654360: retired (second IPR window, removed 2026-12-01). Do not reuse.
// Explicit creation only: does not assign or replace a particle group material.
inline constexpr cinema::Int32 kCinecyclesParticleMaterialCommandId=1987654361;

// Development VideoPost ID; replace with issued ID before public distribution.

// Development material preset commands (BSDF -> Material Output); local IDs.
inline constexpr cinema::Int32 kCyclexToonMaterialCommandId=1987654363;
inline constexpr cinema::Int32 kCyclexGlassMaterialCommandId=1987654364;
inline constexpr cinema::Int32 kCyclexMetallicMaterialCommandId=1987654365;
inline constexpr cinema::Int32 kCyclexTranslucentMaterialCommandId=1987654366;
// Development node-editor helper: selected nodes -> new connected UV Context.
inline constexpr cinema::Int32 kCyclexAddUvContextCommandId=1987654367;
// Opens the project's donation page in the default browser.
inline constexpr cinema::Int32 kCyclexSupportCommandId=1987654368;
// Material container key written by the Scene Converter: total texture file size in MB
// (shader-ball queue hint; -1/absent = unknown). Development ID like the others here.
inline constexpr cinema::Int32 kCyclexBallCostId=1987654369;
// V1 volume presets (RenderView Material menu, Material Manager Create).
inline constexpr cinema::Int32 kCyclexVolumeMaterialCommandId=1987654370;
inline constexpr cinema::Int32 kCyclexVolumeScatterMaterialCommandId=1987654371;
inline constexpr cinema::Int32 kCyclexVolumeAbsorptionMaterialCommandId=1987654372;
inline constexpr cinema::Int32 kCyclexPrincipledHairMaterialCommandId=1987654373;
inline constexpr cinema::Int32 kCyclexHairBsdfMaterialCommandId=1987654374;
// VP1 prototype: IPR image inside the editor view (toggle and its message pump).
inline constexpr cinema::Int32 kCyclexViewportIprCommandId=1987654375;
inline constexpr cinema::Int32 kCyclexViewportIprEventId=1987654376;
// Commands of the Cyclex IPR menu in the view panel: first ID + ViewportIprAction. IDs are permanent, append only.
enum ViewportIprAction : cinema::Int32 {
 kViewportPause,kViewportReload,kViewportStop,kViewportFinalQuality,kViewportDenoise,kViewportClay,
 kViewportRgba,kViewportRgb,kViewportAlpha,kViewportGreyscale,
 kViewportNav192,kViewportNav384,kViewportNav768,kViewportNavFull,kViewportCopyImage,kViewportNavAuto,kViewportActionCount
};
// Commands of Cyclex > Add: first ID + AddKind. IDs are permanent, append only.
enum class AddKind : cinema::Int32 { Camera, Area, Spot, Sun, SunSky, Dome, Count };
inline constexpr cinema::Int32 kCyclexAddBase=1987654411; // ..416 used, keep free up to 430
inline constexpr cinema::Int32 kCyclexViewportActionBase=1987654377; // ..392 used, keep free up to 410
// Node-editor helper: selected Triplanar nodes -> new Reference Null linked in Reference Object.
inline constexpr cinema::Int32 kCyclexTriplanarReferenceNullCommandId=1987654431;
// Dockable Cyclex Toolbar dialog (also its preferences key for the first-run open).
inline constexpr cinema::Int32 kCyclexToolbarCommandId=1987654432;
// Asset Browser selection -> load into the scene -> Scene Converter on the new materials.
inline constexpr cinema::Int32 kCyclexImportAssetCommandId=1987654433;
// About Cyclex dialog: installed version, user guide, project page.
inline constexpr cinema::Int32 kCyclexAboutCommandId=1987654434;
// Send Diagnostics: user-confirmed anonymous report to cyclex.tech (Cyclex menu, IPR window menu).
inline constexpr cinema::Int32 kCyclexSendDiagnosticsCommandId=1987654435;
// Import *.blend (early): Python command shipped in python/blend_import (prototype); 437 = its preferences.
inline constexpr cinema::Int32 kCyclexImportBlendCommandId=1987654436;
