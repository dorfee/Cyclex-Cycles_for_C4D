# Host prototype verification

Default early-stage host verification is automated and headless. Use
`tools/run_tests.bat` or `tools/check.ps1 -Target plugin -Suite host` with explicit
Cinema installation and plugin paths. See `docs/HEADLESS_TESTING.md` for arguments,
generated scenes, expected prototype refusal and result logs.

The CLI suite validates native API initialization, registration, DLL origin,
VideoPost persistence, Standard smoke rendering and Cinecycles refusal. It does
not certify a functional Cycles renderer, worker lifecycle, color output or GPU.

Commander, render-settings dropdown appearance and localized labels remain
separate manual UI checks for a later explicit UI request. They are not a
prerequisite for running the CLI suite. No GUI automation or modal commands are
part of the default testing workflow.
