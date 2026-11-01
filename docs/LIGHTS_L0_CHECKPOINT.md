# Light diagnostics .42 — L0 checkpoint

2026-10-30. Source preparation only. Installed plugin remains .41 and its
compatible worker. No build, installation, automated tests, host restart or IPR
was executed. The user provided Untitled 2 with eight RS light objects; no user
objects or settings were changed. A detached native default object was allocated
only for metadata inspection and never inserted or evaluated.

## Completed

- Merged PLAN-16 lighting proposal and PLAN-17 execution instructions, including
  all eight agreed corrections. Canonical order remains L0a/L0b -> report/review
  -> L1 -> L2 -> L3 -> L4. Materials B/C and outstanding PLAN-16 bugs remain open.
- Captured 119 RS and 79 native runtime description rows and the complete pinned
  olight/orslight symbol catalog. Unknown defaults/custom values remain explicit.
- Confirmed all eight RS source types are Orslight, not instances of Olight.
- New optional capability bit25 and Diagnostic packet19, version1, max2048 bytes;
  epoch/scene/render/object/material/binding/parameter/flags/UV + validated UTF-8.
  Preview requests the feature and refuses an older worker before sending scene
  data. Old clients do not receive the new packets. Scene/material/light wire
  meanings and rendering choices are unchanged.
- Worker records binding refusal and recovery with actual flags, projection and
  UV ordinal/name. Public Cycles OIIO loader adapter observes metadata/pixel/tile
  failures and recovery, preserving decoding/cache/color/return values. Shared
  resources identify their file and first material/node consumer; no assertion
  that this is their only consumer. Loose images are not loaded for diagnostics.
- Main-thread path registry retains owned strings/IDs only. Transport queues
  observations; main Feedback writes them. Current render revision and active
  epoch/document protect a new session; bounded queues report overflow.
- Light source diagnostics read GeData GetType and values, report Int64 without
  claiming the legacy GetInt32 conversion is correct, and record actual exported
  strengths/sizes when native conversion succeeds. This does not implement RS
  lights or new physical types yet.
- Rejected material parameters now include captured and translated numeric values
  and validation stage, to diagnose Printer without hiding it with clamp.

## Source files

shared/{worker_diagnostics.h,protocol_v1.h,build_identity.h}; core/worker_client.h;
worker/{main.cpp,delta_scene.h,diagnostic_image_loader.h};
plugin/source/{feedback.cpp,feedback.h,preview.cpp,scene_export.cpp,
scene_incremental.inc,scene_generated_lights.inc,build_version.h}.

Plugin candidate: 2026.10.30.42-light-diagnostics-l0.
Worker candidate: 2026.10.30.worker-diagnostics-l0.
Pinned Cycles: a456b761034dda42c32eef9f4aae0fa5a5c9f604.

## Verification and limits

Source/diff review only; public signatures and IDs cross-checked in the pinned
SDK/Cycles. This is not compile, CPU/OptiX, wire-fuzz or host PASS. The protocol
extension and asynchronous loader observer require the separately authorized
paired build and manual acceptance before L1. Installed .41 is untouched.

No vendor code changes, new shader evaluator, scene mutation or new renderer.
No resolution of Flat/RS layers/plant magenta is claimed before the diagnostic
candidate produces evidence. No photometry formula is invented from descriptions.
Working Multiplier/Radius/Spread are preserved; no tag resource was changed in L0.

Manual acceptance (NOT RUN): tests/manual/light-diagnostics42.md.
Parameter evidence: LIGHT_PARAMETERS.md / LIGHT_PARAMETERS.json.
Merged plan: E:/VIBECODE/plans/PLAN-17-lights.md.
