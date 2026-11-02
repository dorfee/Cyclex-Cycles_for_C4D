# PLAN-16: Cyclex authoring and presentation

## Goal

Native image drag-and-drop, a Cyclex node category and consistent presentation
names: Cinecycles → Cyclex, Cycles C → Cyclex, Cycles B → Cycles (Blender).
Keep all existing plugin/node/space/port IDs, paths and saved graph compatibility.

## Implementation

- Reuse the existing Image Texture, URL reader/cache, worker and viewport provider.
  Register native image-node asset/port tuple; add optional Int frame service ports.
- Supply the category with stable ID org.cinecycles.assetcategory.cyclex through
  the public built-in asset loader, and set UI Menu Category on all own node assets.
- Rename EN/RU labels, full visible interface, new material names and converter
  suffixes; preserve user-authored names and technical identifiers.
- Diagnose unsupported image sequences/UDIM. Keep filename guessing explicit in
  the converter. Preserve .47; do not include Ramp/OpenPBR/OSL/icons here.

## Status

Source changes prepared on 2026-11-02; no build/install/runtime tests executed.
[Implementation details and acceptance](CYCLEX_AUTHORING_CHECKPOINT.md).
Build, installation and each automated run require separate user commands.
