# 0002 — Register a fail-closed VideoPost prototype

- Date: 2026-10-21.
- Use SDK 2026.3 `RegisterVideoPostPlugin` with `PLUGINFLAG_VIDEOPOST_ISRENDERER`, following the API shape in the official OCIO renderer example.
- Name the engine `Cinecycles (Prototype)` and use temporary dev ID 1987654322; the existing status command keeps 1987654321. Both require issued Maxon IDs before distribution.
- Until the worker exists, every opening Execute call returns `RENDERRESULT::FAILED`; closing calls are harmless. Preserve an existing error and user cancellation. No image or successful render is fabricated.
- The prototype retains no document/callback pointers, creates no thread or worker, and leaves color profiles unchanged. Worker ownership and image handoff remain separate work.
- Status output goes to Console, allowing safe nonmodal MCP invocation. Commander/UI inspection is tracked separately from automated host checks.
