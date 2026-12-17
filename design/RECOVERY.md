# Recovery checkpoint | 0.2.9 PAL

## Pass 59 checkpoint | 17 Dec 2026 | resume recovery only

The user stopped work to save the current state. Build and installation succeeded. Live acceptance, remaining bug fixes and visual refinement are open. Treat older notes as history.

- Package mod/build/Wii-Party-X-0.2.9.wpver SHA-256 fe0fed3c789e478d1957e36e2af0716f731823065a55eb803e5d3a87dd403805. Installed version.json SHA-256 9a86f64f5897c306c9eba317b8defc8944f66c64c68da75c12ae38f8e3cbf0c8. The matching x_board.o SHA-256 is 239bd425a9c83fd30e94dc5edcf3e515be308b650fa9821dbd142dd9bced45d1.
- The normal python -B tools/build_release.py wrapper passed SDK checks and 73 automated tests with zero skips. It updated seven files and verified 23. Separate archive vs installed member hashes and the exact file set matched. The sole shipping format remains .wpver. No new launcher link or live heartbeat was obtained. The existing cache is unchanged.
- Local evidence under %LOCALAPPDATA%/WiiPartyX/Backups/recovery-20261217-1525 includes checkpoint.txt, installed-pass59.json, baseline.zip, baseline.sha256.json and source-check.txt. Backup SHA-256 4ce1fc67bb70cd52452537e262f2b828c6c44431ed099a77d978475555eb7a97. Private captures, SDK, linked modules and local dependencies stay outside Git.
- The read-only GPT-6.3 Astra review reproduced gaps in mounting, CPU Triple, input, commands, cave and sky state. Existing historical Dolphin frames in %TEMP%/WPX-Recovery-0039 show an oversize green ball over the target, the target off centre, the Left 0 panel and the claw catching a player facing away. These were inspected as old reference only. No new Blender pass or gameplay visual approval this session.

### Next agent, in order

1. Reproduce interrupted gates in xAdvanceClimb, X_climbStep and X_caveGoal. Interrupt an active, missed and just-cleared challenge, including depth 1 to 255. Ensure a failed or interrupted gate cannot award completion. Keep a moving marker, exact remaining steps and one exit. Cover lost layout, model and camera, actor switches, CPU retries, turnover, re-entry and the final gate. Preserve 100 steps and ten mandatory gates. Check normal 1-in-4 collapse and a guaranteed Volcano Test, with correct restoration of stock cave and outdoor scenery.
2. In x_claw.cpp restoreBoard must respect the eruption's ownership of the normal sky. xCavernTick must restore concealed models when the camera disappears or the climber changes. Exercise loss and teardown with active forecasts. Verify xReturnToStart clears forced versus state, movement counters, camera follow and HUD. Check xSlimeCutscene across cave boundaries. Revisit xEscape and xSlimeGag framing, scale, idle/rate restoration and reaction timing. Never sleep in Island_calc or Dice_rollWait.
3. Use the existing headless Blender wrapper and procedural sources. Inspect actual converted geometry from multiple poses and distances. Compare the packed menu, gate, shop, bag, credit and all seven weather transitions in 4:3 and widescreen. tools/art/packed.py and tools/test_layout.py decode the installed-format archive and sample real PPC pane changes, but the visual compositor and new art pass are still outstanding. Check readability and live frame time. The automated geometry sweep reported 75 figure views, 126 sky samples, 603 climb views and a peak 9,804 cavern vertices.
4. For the first live run follow HANDOFF.md. If the launcher warns about the image, stop and request a verified PAL source via Another ISO. Never choose Start anyway. After a fresh link verify X_boardStart and the moving WPXD v2 heartbeat after a minigame and versus reload. On Fog ordinary results stay hidden until walking. The controlled 1 + 1 + 4 must use the native doubles panel, show six, move six before modifiers and leave the next player clean. Verify normal, Double, Triple, Lucky, face dice, CPUs, minigame and turn transitions, shops, awards, all seven weather states, both cutscenes and the full cave path. Save captures and hashes outside the repo. Simulated SDK screens lack the real roller, walk, animation callbacks and renderer.
5. Rebuild only 0.2.9. If Dolphin is active use --no-install and run python -B -m unittest discover -s tools separately. Otherwise use the normal release wrapper. Check module linkage and installation separately after changes and update all handoff files before changing agents.

### Baseline

No live acceptance yet. The pre-edit backup under %LOCALAPPDATA%/WiiPartyX/Backups/recovery-20261217-1525 contains baseline.zip and its member hashes. The original checkout had no Git metadata. The user requested GitHub backup, so Git was initialized here after the baseline. The 238 checkout and 23 installed files were saved before edits. Package, installed bytes, objects, generated images and source art agreed at baseline. All 57 old tests ran. None detected the missing Fog mount. The pre-existing mr001.rel.lz SHA-256 was 1934850cc662b25788af4b2caac1c299a41ed9c0f66475ef542e0d40652af8dd. It was not a live run. Read-only DolphinTool verification reported three low-severity source-image issues. No bypass is authorized.

### Pass 59 | Rolls and module lifecycle

Reproduced missing mount, CPU Triple doubles eligibility and stale writes. Fixed these and protected normal Fog reveal, native pair ownership, product totals, aborted rolls, invalid warps and turn order. The release verifier now rejects missing, redirected and duplicate mounts, altered hooks and object mismatch. Six focused compiled tests pass with the real SDK Screen.o number panels, simulated game callbacks, mounted texture binding, simulated player changes and a relocated board block. Twelve debug tests pass including frozen v2, concurrent edit and disconnect. DiceRoller, real input, movement and the rendering of the face textures still need a fresh live run.

### Pass 59 | Shop, bag, rewards and space events

Thirty-six board tests and four new layout tests passed at this checkpoint. Pointing at each card from the first sample buys that card in both aspects. PPC tests mount the packaged market.arc, decode 91 panes and 47 textures, check silent selection, missing and recreated layout handling, 999-token credit limits and receipt position across a moving projected player. Simulated NW4R resource lookup and camera projection do not prove final drawing.

## Previous installation, pass 58

Package SHA-256 7999e1b1e4305e20a71350b4f5ff19f906b240d35402b91b442a929022c0aeb1. Release wrapper passed 57 tests and verified all 23 installed files. The original evidence below is historical.

- Pass 57 added a shared mystery-face texture, preserved the native doubles result and tested all 36 pair/bonus inputs with both subtotal states. The tests exercise the mod's compiled hooks. The native bonus display and walking still require live observation. Mist and wind now use world coordinates. The desktop rasterizer interpolates alpha per vertex.
- PartyLauncher warned of a damaged or modified source image. Used Start anyway with the existing PAL image unchanged. Pass 57 linked board SHA-256 C8F674156EE9F24B9E1B8E4FB4A8E6B162043028C215537F4D448EA1450D78B6 ran in an isolated profile. A live v2 command selected Fog before Lofty Leap. Observed clear sky, transition, Phil, pale mountain silhouette, overexposed dice, ordinary CPU totals 6 and 9 and movement. No doubles occurred in those two throws. Local samples in %TEMP%\WPX-Fog-1238\fogplay. The isolated game and input helper have stopped.
- Pass 58 preserves the game's shared fog settings during play and throughout Fog. Weather still draws its own mist. Recheck in a fresh link, especially a bonus four after double ones, the next player's HUD and the visibility of all die kinds. Launcher currently requests a remote.

## Historical baseline and pass 56

**Installed, awaiting live acceptance.** Keep new features paused. The version string alone cannot identify a build.

- Baseline archive with CRC checked at %LOCALAPPDATA%\WiiPartyX\Backups\recovery-20261217-003907\source.zip. It includes the original project, package and installation. At intake, code/mr001/x_claw.o differed in Versions while installation was queued during gameplay.
- Release command was python -B tools\build_release.py. The sole release is mod/build/Wii-Party-X-0.2.9.wpver, SHA-256 6151aff2c7415dc2bf9ff22622ef7ed7fbfe8de080295c30745992b6848487fa.
- The SDK build succeeded. The release wrapper checks art generation, seven compiled objects and the mod files against the archive, rejects unexpected or duplicate entries and blocks installation on test skips. A second read after installation confirmed exact filename and byte equality for all 22 files under PartyLauncher Versions.
- The separate Dolphin profile and captures are temporary local evidence under %TEMP%\WPX-Recovery-0039. Keep game captures and linked data out of the release.

## Changes in priority order

1. **Turn and module lifecycle.** The saved board block retains the old field offsets and adds round weather, pending strike, meteor assignments and the next forecast override. The minigame-space resume path restores the round without a second reward or weather draw. Persistence is in memory across module reloads. The END helper checks the live heartbeat, validates pending commands and defers warp until turn preparation.
2. **Movement and economy.** Double and Triple normalize the active dice across ranks. Lucky checks die pointers during result display. Rain applies to eligible plain spaces. Token flight and the displayed credit stay inside the frame. The wallet cap still applies. Selection stays silent.
3. **Player and camera safety.** Slime checks roll startup, target and slot before consuming the item. It suspends the deep scene as needed and switches areas for the victim before restoring the thrower. The camera pushes toward the hit and recoils. The snail glances over and drips. The crane uses the camera target correctly, keeps the failed escape and skid, and avoids a second lift at arrival.
4. **Cavern.** The route climbs through bends above receding lava. Crystal colors vary by location. Carved lanterns, the guardian and the exit arch mark progress. The challenge sits lower, hides conflicting HUD elements and has a geometry fallback when the layout fails with the cavern active. The final message fades back to the ordinary cave. Keep 100 steps, a gate every ten including 100, normal 25% collapse and guaranteed test collapse.
5. **Weather.** Cloud layers move at different speeds, heights and scales. Storm streaks, meteor trails, sun visibility and the fog ramp changed. The forecast returns to the saved camera. Removed the premature zero counter. END can request one weather draw in a regular game.
6. **Readability.** Updated tile marks, Lucky badge, item sizes, card spacing, selection alignment, descriptions and challenge art. Removed redundant flat gag panels. The layout archive shrank from 4,622,016 to 4,472,800 bytes. The preview tool now composes separate menu states.

## What was checked on this package

All 55 automated tests passed with no skips. Compiled PowerPC tests execute project objects with simulated native functions. Cases include 36 Double, 216 Triple and 36 Lucky combinations under Tailwind, ordinary doubles, face selection across four players and six faces, stale rolls, CPU waits, cross-area Slime, gate retries and the final gate, weather reload, credit limits and packed layout coordinates. These cannot establish native callback ordering, actual die animation, visibility or input latency.

[Offline preview sheet](../tools/art/preview/recovery.png) shows converted geometry and composed UI states. Headless Blender generated the updated solid data. Multi-angle inspection used the converted GX streams in the desktop renderer. The sampling pass covered 75 figure views, 126 sky samples and 603 climb views. A first cave revision exceeded the vertex budget. After refinement the peak was 9,804 vertices versus 11,772 at baseline. This measures geometry cost only. Native lighting, depth testing, frame time and widescreen composition remain open.

## What ran in Dolphin

The isolated test used cached linked board SHA-256 D68EEF4C3BAB85226A3D233E3E19DC7DEEFF64956568CAFFD44D700F0A59CC0E from before recovery. These are baseline observations only.

- Solo B repeated P1, skipped minigame play, staged the skull and collapse, climbed from 100 to the exit and returned outdoors. Captures showed the moving marker, retry, remaining movement and late depth 4. Individual successes at all ten gates were not separately observed.
- Normal A included Lucky Launch, a return in fog, a wallet rising from 37 to 47, inventory, a face roll targeting P2, a normal challenge and forced claw return from space 5 to start 72 with movement cleared. Observed a CPU affected by Slime, an 8-token CPU Double purchase and another CPU receiving 3 tokens.
- Fog washed out the scene, the zero counter appeared early and the victim shot was crowded. The native cave map was visible. Recheck these on the revised build.

## Live acceptance still required

PartyLauncher showed no connected controller and disabled Start. Phone support was restored to off. The isolated input helper has stopped. Leave active games alone. Once a remote connects, launch the installed version through PartyLauncher, record a fresh linked board hash and confirm the v2 heartbeat. Do not reuse the baseline link as proof.

1. Run normal A and solo B. Check board reload after a round and a versus space, including rewards, meteor IDs, one pending strike, inventory, depth and next player. Confirm no duplicate announcements. Check END during pause, reconnect and module unload.
2. Use Next round for Sunny, Rain, Tailwind, Fog, Storm, Meteor and Rainbow. Capture clear sky, onset, Phil, board, roll, movement and next forecast. Check wrapping, parallax, exposure and visibility from several angles. Compare displayed totals with actual movement, including Lucky x6 and 3, triples and bonus dice. Check payout caps, temporary space cleanup and weather exclusion inside the cave.
3. Exercise every gate, miss repeatedly and retry, carry surplus steps through a gate, finish exactly and overshoot 100. Include CPU turns, disconnect and resume, turn banners, map, normal cave exit without collapse and outdoor restoration. Watch the marker throughout. Check frame times in dense scenes.
4. Check all four items, every slot, empty and full inventories, zero, short, exact and capped wallets, pointer and D-pad, B cancel, silent selection, CPU purchase and token flight. Verify the face shown matches the actual victim across areas. Check claw near a challenge and far from loaded scenery, reaction audio, movement reset and next turn.
5. Save evidence for each failure and rerun the affected paths after fixes. Keep acceptance open until the new linked build passes in play.
