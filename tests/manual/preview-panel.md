# Preview panel host checks — NOT RUN

Run only after explicit approval to update our plugin and an agreed host session. Build/unit/native-worker results do not satisfy this checklist.

- Verify actual loaded new DLL path and SHA. Open Cinecycles Status without rendering; check panel controls and C4D responsiveness.
- Dock/undock/resize; aspect ratio preserved. RestoreLayout should reopen without auto-rendering or modifying documents.
- Use a separate saved fixture: perspective camera, one diffuse mesh, one Omni. CPU, 160 pixels wide, 8 samples. Verify nonblack, nonconstant frame and unchanged editor document/renderer.
- Compare worker capture with panel orientation/camera/light/color. Check Basic and OCIO separately; a matching raw buffer is not a color-appearance pass.
- Stop an expensive render; UI stays responsive, owned worker disappears, subsequent render succeeds.
- Close panel during render; no stale job, callback, clone or UI reference. Reopen and rerender.
- Switch/close editor document during a running render: snapshot completes without retaining original document pointers. User scene edits must not be discarded.
- Exercise missing worker and unsupported material/camera/light errors without crashes or silent Standard/CPU fallback.
- Verify app exit cancellation separately; no automatic app restart or crash recovery. Stop on host crash and preserve report without changing Cinema files.
