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
