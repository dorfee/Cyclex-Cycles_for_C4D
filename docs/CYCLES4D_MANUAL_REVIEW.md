# Cycles 4D manual — local archive and Cinecycles decisions

2026-10-30. User-requested public manual archive completed: 795 files / 170 HTML
pages / 75,418,678 original bytes. Three server-side image 404s are explicit in
the manifest; no pending crawl URLs. No manual scripts, host, worker or render run.

- [Local manual](E:/VIBECODE/cycles4d-manual/index.html)
- [Detailed Russian review / priority / source links](E:/VIBECODE/cycles4d-manual/CINECYCLES_NOTES_RU.md)
- [Contents](E:/VIBECODE/cycles4d-manual/CONTENTS.md)
- [Manifest, original/local hashes and failures](E:/VIBECODE/cycles4d-manual/DOWNLOAD_MANIFEST.json)
- [Upstream manual](https://insydium.ltd/cycles4d-manual/)

Adopt as roadmap evidence: Texture Tag vs explicit UV coordinates, Normal/UV
diagnostic passes, SDK viewport textures separate from IPR viewport overlay,
Alpha/Clip decal preset, partial converter transparency, per-light overrides and
IES/World via ready Cycles nodes, physical units, camera-only delta and named
attributes. Review current .39 viewport adapter rather than build a second one.

These are ideas/acceptance inputs, not newly completed renderer features. Public
manual is not the closed INSYDIUM adapter source. Port against pinned Cycles
a456b761034dda42c32eef9f4aae0fa5a5c9f604 / SDK2026.3/2027; do not inherit old
OpenCL/branched/PT samples/MIS/color defaults as present-day requirements.
Local archive is not redistributed with the plugin. PLAN-16/17 gates remain.
Previously requested Office source fixes are saved separately in .42; installed
version remains .41. [Scope/acceptance](OFFICE_MATERIALS42_FIXES.md).
