# Wii Party X

Wii Party (PAL) overhaul mod built with the Wii Party Mod SDK 0.2.0 (C++). Before doing anything, read:

1. `HANDOFF.md` — paths, commands, current code, open bugs, SDK gotchas, next steps.
2. `CONVERSATION.md` — what the user asked for and what was decided.
3. `design/FEATURES.md` — the feature plan.
4. `design/RECOVERY.md` for acceptance evidence and open live checks.

Keep development builds at 0.2.9 until the user requests a version change. Rebuild the same `mod/build/Wii-Party-X-0.2.9.wpver` in place. Ship only the .wpver.

Run `python -B tools\build_release.py` for development builds. The user wants each successful build installed automatically into PartyLauncher Versions. This wrapper calls the SDK, checks the package, runs tests and verifies the installed files. Leave active Dolphin games alone.

## Recovery and development standards

New features stay paused until explicit approval. Never bypass the launcher's source-image warning. With an active Dolphin session use the package-only path and leave the install pending. Follow design/FEATURES.md in order. Preserve approved rules and silent selection. Never edit or ship disc data. Keep a recoverable baseline outside the shipping folder. If the user requests an agent change, refresh the handoff and comply.

- Investigate causes against current code, actual SDK declarations, templates and hook lifecycles. Verify which contexts can yield. Never block per-frame or roll-wait hooks. Reacquire the board block after module reloads. Check camera, controller, layout, scene and model cleanup on every exit.
- Use original procedural art and headless Blender, never image generation. Review multiple angles, poses and resolutions, including actual converted GX geometry and packed layouts. Refine before shipping. Check performance and visibility in play.
- Exercise compiled code and failure paths, including cross-turn and minigame state. Preserve test coverage. Validate source, generated art, package and installed bytes. Use real Dolphin captures where possible with an isolated profile. Cached linked code can be older than Versions.
- Report implementation, compilation, simulated tests, previews, package checks, installation and real gameplay separately. Record exact build identity, unresolved evidence and next checks. Update HANDOFF.md, CONVERSATION.md and design/RECOVERY.md after each substantive change and keep design/FEATURES.md current. Never declare a feature finished on a test count.
