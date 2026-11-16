---
version: alpha
name: Cyclex native Cinema UI
description: Dense render controls using the host's established native descriptions.
omitted:
  - section: colors
    reason: Cinema theme and native descriptions own colors; no custom palette is introduced.
  - section: typography
    reason: Cinema owns native UI fonts, metrics and DPI scaling.
  - section: spacing
    reason: Native Description layout owns field spacing and tabs.
  - section: rounded
    reason: Host controls own their geometry; no custom rounding is introduced.
components:
  description-group: {}
  number-field: {}
  checkbox: {}
  cycle: {}
---

# Cyclex native Cinema UI

## Overview

Render-engine tool for Cinema artists. Native Render Settings and Object/Light/
Camera tags must remain familiar, dense and usable beside the scene. This is a
product tool, not a marketing page. No Japan-market-specific workflow is involved.
Existing RenderView design work is independent and is not redesigned by this file.

## Canonical owners and token mapping

Cinema Description resources own group/tab/checkbox/cycle/number fields and the
host owns font, focus, keyboard navigation, contrast, scrolling and DPI metrics.
Runtime mapping: res/description/*.res + strings_en-US/description/*.str → shared
TagData GetDDescription/GetDEnabling → Cinema native UI. There are no duplicate
CSS/theme tokens to generate. Existing native tag groups are the sibling pattern.

## Components and behavior

- Object Tag Curves: opt-in Render Spline as Curves, Root/Tip Radius and Shape.
  Default OFF prevents rendering Sweep profiles or changing old scenes.
- Root/Tip use native distance units. Fields disable when OFF; group controls
  disable for non-spline owners. Keep values when OFF, with Undo owned by Cinema.
- Shape uses the native Cycle, not a custom popup; labels name all three actual
  pinned Cycles shapes. Linear is default; closed curves use Root Radius.
- Feedback uses the existing addressed capture/worker messages. No per-frame modal
  popup, implicit conversion, document migration or automatic render launch.
- English native tag resources retain the project's existing locale fallback;
  missing new values in saved tags display read-only defaults without rewriting.

## Verification boundary

Source/resources/diff only in this task. No skill audit, UI, host, build or test
commands were run: workspace AGENTS requires separate authorization per run.
Keyboard/DPI/Undo/native unit and enable states remain TODO host acceptance.

## Scene Converter standalone prototype

Artifact: prototypes/converter/Cyclex-Converter.html. This named prototype variant
does not replace the native description contract above. HTML :root is the canonical
token owner for this artifact; native GeDialog keeps Cinema metrics/theme when
implemented natively below. No Qt/browser runtime or Cinema bridge is introduced.

Prototype tokens: page #191a1c, chrome #242528, panel #2b2d30, field #33363a,
raised #3b3e43, line #474b51, ink #eef0f2, muted #b6bcc4, dim #8e969f,
accent #00ffc4, select #193e36, warning #edc786, focus #80ffe2;
scroll #666d76 / track #25272a. Segoe UI/Arial 12px; Consolas data 11px.
Spacing is compact (7–18px); controls >=30px, square buttons and panels;
884px maximum width, single-column below650px, natural outer scrolling.

Target/Materials/Result remain visible radio groups. Scene toggles default ON;
tags use Override OFF. Source texture color space is a separate input policy:
From source node by default, Auto as an alternative, data maps Non-Color.
Preserve explicit unsupported profiles as an addressed mapping issue. Input
policy is separate from output/display transformation; no corrective gamma knob.
Summary/Texture audit/Log expose consequences with clearly labeled sample data.
Analyze and Convert simulate reports only. Close has a reversible reopen state.

Native labels/fieldsets, keyboard report tabs, visible focus, disabled dependencies,
reduced motion, global scrollbars and mobile stacking are in the HTML source.
Blender SVG icon geometry is reused, with monochrome currentColor inline symbols;
originals and licensing are retained beside the artifact. No external dependencies.
No browser/UI/host testing was run; source inspection does not certify rendering,
contrast, keyboard behavior or Cinema2027 implementation. The standalone prototype does not modify Cinema.

## Native Scene Converter implementation

Accepted prototype layout maps to material_converter_dialog.inc, using the same
GeDialog ASYNC/RestoreLayout command. Cinema owns palette/type/DPI/control metrics;
prototype CSS is not injected into the host. Section order and Source/Auto defaults
are shared intent; host layout uses compact border spacing, native radios/tabs,
scrolling form, borderless read-only help and a bounded SimpleListView audit.
Blender icons are prepared as64px transparent PNG (muted, brand mint #00FFC4),
loaded by native BitmapButtonCustomGui, with thin rectangular action borders.
No Qt/WebEngine/HTML runtime or custom renderer is introduced.

Analyze/Convert remain explicit. Duplicate commands and option edits are disabled
while busy; no active document disables actions. Existing source graphs are never
overwritten. Report cells own strings only, not document/graph pointers. Summary,
partial/error/cancel/skipped status and Log remain visible; changes mark captured
reports stale without re-running. Advanced toggle retains hidden option values;
reconversion needs Copies, guessed PBR needs filename matching. Family labels follow
the selected target. Report rows are limited to2000; full input decisions remain in
Log/Console. Texture policy is input decoding, separate from display/tonemapping.

SDK signatures and source/diff reviewed only. Build, skill audits, automated checks,
native UI/keyboard/DPI/docking/Undo and conversion comparisons were not run because
AGENTS requires separate explicit commands. No runtime or visual PASS is claimed.

## Compact native converter — accepted 2026-11-05

No internal heading or document row. Image texture profile is the field label.
Native GeDialog owns fonts/colors/radio/tab/button shape. No HTML runtime or
custom BitmapButtons in this panel. Root form scrolls when required; its row
groups are BFV_TOP with no vertical expansion. Summary/audit/Log are110px controls
inside a separately hidden Report group; Advanced is independent and hidden.
Window default520x420, no fixed minimum or height-growing explanatory blocks.
Render mode disables with Switch to Cyclex OFF and retains the choice. Default
Copy + activate preserves source Render Settings. RS Object tags default OFF;
existing Cyclex tags and RS source tags are retained. Unsupported fields/skips
are addressed in Log. Analyze opens the bounded Report, reads and preflights
detached allocations only; document writes remain within one explicit Undo.
Source/diff only; native layout, keyboard, DPI, Undo and cloning are unverified.

## AOV native output ownership — 2026-11-10

Cinema Description owns controls and Undo; Cyclex AOV selects passes and Z interpretation.
Cinema Save > Multi-Pass Image owns destination, format, depth and layer packaging.
Update Cinema Multi-Pass synchronizes native AOV entries; it does not start rendering or enable disk saving.
Missing buffers produce addressed Feedback before the worker starts. Legacy File/Both selections read as enabled native AOVs; retired output fields stay stored and hidden.
Source/diff inspection only; host interaction and rendering require separate permission.

AOV names follow the native field/checkbox pattern. Changes synchronize the owning Cinema Multi-Pass list within the parameter Undo block; no manual Update action remains. Cinema Save retains output path/format and decides disk saving. Read compatibility covers the two previous per-pass layouts. Build-only verification does not establish host behavior.

## Cycles IPR (test) native inspector — 2026-11-16

The user-selected baseline is a clone of the current Cyclex IPR. The test command
retains its technical ID/RestoreLayout while its label is Cycles IPR (test).
Canonical owners: GeDialog GroupBeginInMenuLine + BitmapButtonCustomGui for the
sidebar toggle, HideElement/GroupWeights for visibility/width, TabGroupBegin for
section selection and DescriptionCustomGui for Color/Output and AOV parameters.
The existing custom histogram stays inside the same hidden sidebar above the tabs.
Cinema owns native colors, typography, focus, button feedback, tooltips and DPI;
no new palette or drawn sidebar button. The public toggle uses Cinema arrow icons;
the Node Editor's private toggle is not exposed through the checked public API.
The sidebar starts hidden; View > Settings panel provides a native menu alternative.
Visibility applies after the input callback on the existing main/noDraw service;
UI show/hide does not alter render settings or start/stop the worker. Both command
backends remain separately owned. Native tab selection shows one section at a time.
Source/diff and SDK contracts only. Build, audit, UI/keyboard/DPI/docking/Undo and
histogram rendering remain unverified pending a separate authorized host run.


## Triplanar authoring controls

Use native Maxon node descriptions: Texture, Coordinates and Reference groups,
existing Cinema number/color/enum widgets and inherited host colors/fonts.
Same Image selects Image X for all axes; Reference mode selects unique Cinema
object name or manual Position/Rotation/Scale. Keep inactive values for mode
switching. Rotation values are authored in degrees. Node thumbnails depict an XY
plane; native viewport spatial baking is explicitly unsupported. Runtime layout
and dynamic field enabling have not been verified; no build/UI tests authorized.
