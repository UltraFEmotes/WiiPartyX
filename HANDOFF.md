# Wii Party X — Agent Handoff

Read this first, then `CONVERSATION.md` (what was said and decided) and `design/FEATURES.md` (the plan).

## Stop here | 17 Dec 2026 | recovery pass 59, PAL 0.2.9

The user asked to wrap up, push the checkpoint to https://github.com/UltraFEmotes/WiiPartyX and leave explicit instructions for the next agent. Recovery is **unfinished**. Bounty, half-time, new minigames and modes remain paused until the user explicitly approves. Read design/RECOVERY.md before running anything. This section supersedes all older pass numbers below.

- The normal release wrapper built mod/build/Wii-Party-X-0.2.9.wpver, SHA-256 fe0fed3c789e478d1957e36e2af0716f731823065a55eb803e5d3a87dd403805. It passed SDK validation and 73 automated tests without skips. It installed seven changed files. A separate comparison matched every byte and the exact set of 23 files in PartyLauncher Versions. The selected version is weirdmm.wii-party-x-island with no enabled add-ons.
- No fresh link, live v2 heartbeat or Dolphin playtest on this build. Cached mr001.rel.lz SHA-256 1934850cc662b25788af4b2caac1c299a41ed9c0f66475ef542e0d40652af8dd predates this build. A linked file alone proves nothing about the running code. Do not bypass a source-image warning, modify disc data or interrupt an active Dolphin game.
- First live check when safe. Use a clean, verified SUPP01 PAL source in PartyLauncher, a connected remote and a new isolated profile. Verify the new board hash, wpx_mist.brtex mount, then the moving v2 heartbeat. Force next round Fog before Lofty Leap. After re-entry give P1 Double Dice and arm the 1 + 1 then 4 check with END before rolling. Record PAL bonus, total, walk and the next HUD. The one-roll check uses offset 0x5b and resets across a module change.
- First unresolved code issue. In mod/src/x_board.cpp xAdvanceClimb commits depth before a gate succeeds. Interrupting STATE_RESERVED can skip the gate, even at 100. Reproduce and fix this before other polish. Also fix eruption/normal sky ownership and lost-camera restoration in mod/src/x_claw.cpp. The complete next-agent checklist, blockers, acceptance evidence and local backup paths are at the top of design/RECOVERY.md.

## Pass 59 implementation notes

### Pass 59 | Shop, bag, rewards and space events

Fixed wrong purchases on a stationary first pointer sample, inventory edits during confirmation, persistent shade alpha and receipt jumps. A missing space binding now suppresses its event. tools/test_layout.py reads actual package panes and drives the compiled interface code.

### Pass 59 | Rolls and module lifecycle

The package now mounts wpx_mist.brtex. The END debug menu has a one-roll 1 + 1 then 4 check. Select the player and use Double Dice before leaving the board. The board retires the v2 mailbox at store or final ranking and reacquires wpBoardSave at start. Pending one-shot commands expire, persistent round choices survive. No installation or live acceptance at this checkpoint.

See design/RECOVERY.md for the active recovery pass and evidence. No new feature work until the user approves it. Never bypass a source-image warning. Previous package at the start of this pass follows.

Pass 58 was installed. SHA-256 7999e1b1e4305e20a71350b4f5ff19f906b240d35402b91b442a929022c0aeb1. 57 automated tests passed and 23 files verified. Stock fog slot 0 is now preserved during gameplay and throughout Fog. The previous link exposed washed-out dice and mountain detail. A connected remote is needed for a fresh link. Recheck question marks, complete 1+1+4 movement and the next turn's HUD in Dolphin.

Pass 57 history. Fog doubles must reach the native DiceNumber2 bonus and total animation. Never suppress mShowResult for doubles. The question-mark cube preserves the die kind. The new 0.2.9 SHA-256 is 276581287a89a81c99365546be017c437fa2a7a7e7d0b7830002bef7be87f4a0. All 56 tests passed and 23 files were verified. Freshly linked mr001.rel.lz SHA-256 C8F674156EE9F24B9E1B8E4FB4A8E6B162043028C215537F4D448EA1450D78B6. See design/RECOVERY.md for evidence. Next planned feature after acceptance is the leader bounty.

Pass 56 history. All 55 tests passed. All 22 installed files match the package with SHA-256 6151aff2c7415dc2bf9ff22622ef7ed7fbfe8de080295c30745992b6848487fa. The cached linked Island tested in Dolphin predates this build. Start with a fresh PartyLauncher link after a Wii Remote connects, verify the loaded board and work through design/RECOVERY.md before resuming features.

New features paused. See design/RECOVERY.md for test scope and the local baseline. The board block now occupies 0x5c bytes, with a layout-compatible 0x54 prefix, version 2 debug signature and weather at 0x54 through 0x5a. Board saves survive minigames in memory only. Verify the mIsMinigameSpace resume branch live. Warp runs at turn preparation. The END menu requires a moving heartbeat and supports a one-round weather choice.

Normal rules and the solo test are in mod/README.md. The claw, slime and cavern use GX vertex streams. Regenerate the baked parts with python -B tools/art/headless.py --python tools/art/solids.py. Run node tools/art/crane.cjs to preview the streams. The package check verifies generated files and compiled objects.

**Wii Party X** is a total-overhaul mod of *Wii Party* (PAL, disc `SUPP01`): "a bigger, better Wii Party 2" —
more minigames, more board spaces, new modes, new look. The name was picked by the user ("Wii Party X").

It is built with the **Wii Party Mod SDK 0.2.0** (C++ against the decompiled game, compiled with
CodeWarrior `mwcceppc`) and runs through **PartyLauncher**, which rebuilds the game from the user's own
disc at launch and links mods in, then starts a bundled Dolphin. The disc image is never modified.

## Paths (Windows)

| What | Path |
|---|---|
| Project root | `C:\Users\WeirdMM\WiiPartyX` |
| Mod source (SDK mod folder) | `C:\Users\WeirdMM\WiiPartyX\mod` (`wpmod.json`, `src/`, `include/`) |
| Built package | `C:\Users\WeirdMM\WiiPartyX\mod\build\Wii-Party-X-0.2.9.wpver` |
| Feature plan | `C:\Users\WeirdMM\WiiPartyX\design\FEATURES.md` |
| Play with END enabled | `C:\Users\WeirdMM\WiiPartyX\Play Wii Party X.bat` |
| Debug tool (PC, ImGui) | `C:\Users\WeirdMM\WiiPartyX\tools\wpx_debug.py`, `run_debug.bat` |
| Art source and renders | `tools\art\`, `assets\models\`, `assets\textures\`, `assets\launcher\` |
| SDK | `C:\Users\WeirdMM\Downloads\WiiParty-ModSDK-0.2.0` (docs in `docs/`, headers in `include/`) |
| SDK docs online | https://prstance.github.io/wp-mod-sdk/ |
| Game disc | `C:\Users\WeirdMM\Downloads\Wii Party (Europe) (En,Fr,De,Es,It,Nl)\Wii Party (Europe) (En,Fr,De,Es,It,Nl).wbfs` |
| PartyLauncher | `%LOCALAPPDATA%\Wii Party Launcher\wp-launcher.exe` (Dolphin: `...\tools\dolphin\Dolphin\Dolphin.exe`) |
| Dolphin log (mod's `WP_LOG` lines) | `%APPDATA%\dev.wiiparty.launcher\dolphin\Logs\dolphin.log` |

Machine: Windows 11, PowerShell 5.1, Python 3.15.1. The Island ID is `weirdmm.wii-party-x-island` and the retired add-on ID is `weirdmm.wii-party-x`.

## Using the Island

Wii Party X is distributed only as a **.wpver** Island. The user wants automatic installation. Run `python -B tools\build_release.py` to build, check, test, update the installed Island in PartyLauncher Versions and verify every package file. The installer skips unchanged files and stops before changing a running game. Use `--no-install` for explicit package-only checks. Leave any old Wii Party X add-on disabled.

The Windows desktop shortcut Wii Party X - Bed Mode runs `tools/bed_mode.py`. It uses Steam Remote Play on the host, leaves the Wii Remote connected locally and holds the display awake while the helper window is open. The client is Steam Link on the user's Mac laptop.

1. Open **Play Wii Party X.bat** and leave its console open. This opens PartyLauncher with logging and never builds or imports an add-on.
2. Press **END** to toggle the debug window. Start Board Game Island to enable edits. In a combined session the window's X hides it. Closing the launcher ends the helper.
3. If a game or launcher is already open, the batch file opens only the debug window. **tools\run_debug.bat** also opens a standalone window. X closes that helper.

The PC helper owns the hotkey. The Island never runs a Windows process on its own. If global END registration fails, the window opens with fallback key detection. Windowed Dolphin works best if exclusive fullscreen covers the debug window.

## Builds and tests

Run from the project root in PowerShell. The SDK path can be set with `WPMOD_SDK`. Both the direct SDK build and the release tool produce only the Island. The SDK requires the filename wpmod.json even for a version package. It contains the launcher theme. Generated theme images live in mod/files/theme. The release tool additionally validates the archive.

```powershell
python -B tools\build_release.py
python -B -m unittest discover -s tools -v
```

The debug helper needs `python -m pip install -r tools\requirements.txt`. The required PowerPC regression tests use `unicorn==2.1.4`. They run the compiled project objects against simulated game functions. They never attach to Dolphin.

Use `python -B tools/art/headless.py --check` for an isolated 256 x 256 Lucky Die test. Verified with Blender 5.3.0. The wrapper runs in the background with four threads and factory settings. It accepts standard Blender arguments. Set BLENDER_EXE to override the executable. Append `-- snail` to the model generation command to render just that piece.

For art changes, use `npm.cmd ci --prefix tools\art --ignore-scripts`, then `node tools\art\build.cjs` and `node tools\art\build.cjs --check`. Rebuild the packages afterwards. The art compiler generates the Wii archives, board textures, and launcher icons from original models and code. The Blender outputs in `assets\models` are inputs to that compiler. `node tools\art\preview.cjs` renders every layout texture and the Bag / Shop / Reward / Depth panels to `tools\art\preview\*.png` (a 640 x 480 mock), which is the way to check a visual change without launching the game. To regenerate the Blender models, run the following command.

```powershell
python -B tools/art/headless.py --python tools/art/models.py
```

## Current code in mr001

- `mod/include/x_state.hpp` defines the 0x5c-byte board save block `weirdmm.wii-party-x/game`. The debug header starts at 0x00 and the four player records start at 0x30. Keep those offsets in sync with `tools/wpx_debug.py`. The payout flag at 0x29 is a mask of players who still need an animation. Player byte 7 stores depth (0 ordinary, 1-100 deep, 255 cleared until exit). 0x2F bit 0 forces the next collapse for testing.
- The regular cave exit still has a 25% collapse chance including plus jumps. Deeper Volcano starts on a neutral teal pad at 100 remaining. Blank PAL space 123 is the save anchor. X_climbStep holds the prepared walk to goal 132 in STATE_RESERVED. xAdvanceClimb spends exactly one depth per completed pad, with no rock bonuses. STOP ends intermediate turns. WALK resumes the native exit when cleared. Check the transition on PAL hardware or Dolphin before release.
- Debug commands (XGame 0x50-0x53, warp at turn preparation, other commands during frame updates, cleared after dispatch, buttons in the END menu): `X_CMD_WARP` puts a player on any space index, `X_CMD_TURN` swaps the chosen player into the next turn slot, `X_CMD_VOLCANO` queues the selected player’s next turn using the high nibble of mCaveFlags. Hold Wii Remote 1 during the token payout to trigger the same test without END. The mod places the player at 18 and forces one normal roll of 1 onto skull 19. B at welcome queues this too. Volcano Test sets a per-player bit at 0x2E after successful placement. On the next cave turn it skips the escape shortcut by placing the player at 123, rolls 1 to goal 132 and forces one collapse. Normal exits remain 25%. Test in Dolphin. The warp and volcano test use `xPlacePlayer` (`setSpace` + `setPlayerSpaceIdx` + `placeAllPlayers` + `syncBody` + camera), the same placement Back to Start falls back to.
- `x_board.cpp` starts each player with 5 X Tokens. Round results pay 10/6/3/1 when the board returns from a minigame. Each turn presents that player's actual gain once. A wallet caps at 999. The effects of a normal landing come from the same assignment as its tile. Debug force-landing tags override the next landing once. A Back to Start landing (`X_BACK`) plays a short cutscene at `Island_turnEnd`: `m001_911`, surprised, a three-finger 3D crane misses, the player celebrates too early, then the crane catches them, the crane lifts the body and a fade covers one direct move to Start with zero steps left. Then `m001_912` and a dizzy/disappointed sequence. A disappointed native crowd appears after m001_912. The camera and both scenery layers now switch to Start during black. Snail Slime uses a 3D droplet, splash and snail in x_claw.cpp. The camera stops following the thrower during the gag and restores the saved pose afterward. The current crane in x_claw.cpp uses DrawObject and direct GX geometry. The old Grab and Slime images were removed. Cutscene timing is code-only (no new models, sounds or message ids).
- `x_spaces.cpp` assigns only unflagged `SPACE_BLANK` tiles. On the stock PAL board, coins are at 1, 8, 11, 16, 23, 33, 54, 61, 65 and 66. Shops are at 4, 10, 28, 44, 58 and 67. Back to Start spaces are at 9 and 64 (2 of the 24: rare). The remaining plain tiles have no event. The all-shops override temporarily saves those original textures for restoration. Debug tint is optional. Four textures are loaded including wpx_meteor.brtex and `wpx_token.brtex`, `wpx_shop.brtex`, `wpx_back.brtex`.
- `x_market.cpp` shows four illustrated items, their prices and effects, three inventory slots and the wallet. Aim over a card or use any D-pad direction. A buys one item if the player can afford it and has room. B leaves. CPU players automatically choose an affordable item. IR input returns to its previous state on leaving the shop. `xVisitBag` (same file) is the item bag shown at the turn start: a panel with the three slots, a cursor and the chosen item's name and effect on a white pill (`bagHint0-3` textures in `tools/art/market.cjs`), D-pad to choose, A to use, B or 2 to leave.
- A bag opened from `Dice_rollWait` (during the dice wait, on button 2) SOFTLOCKED the game right after its message: the log stopped at `host: ready m001_913`. Do not block inside the dice-wait hook. The bag stays at the turn start, where sleeping is proven.
- `x_catalog.inc` supplies item names, costs and descriptions to the code and art compiler (the descriptions are drawn on the shop cards, so rebuild the art when they change). Double Dice (8) makes the next roll exactly two 1-6 dice (the rank die is upgraded, never added to). Triple Dice (15) makes it exactly three 1-6 dice. Lucky Die (10) replaces all dice with a gold ×1–×6 cube and a normal die. xMultiplyRoll multiplies their values and disables doubles. Never use printed values as physical face indices. Snail Slime (12) rolls a player-face die to pick the target (`startEventRoll(DIE_PLAYER)` then `setFaceDiePlayers`, the leading rival if the roll cannot be made): that rival's next roll is 1 or 2. Players can use one item before a roll.
- `x_reward.cpp` projects the player's head joint and position through the live board camera. A 16-view coin sprite sheet loops through one full spin in flight. The impact shows the amount actually credited, or a full-wallet indicator. The player can cheer from an idle pose. `x_ui.cpp` shares one non-resident layout between the shop and pickup, closed on island teardown.
- `x_host.cpp` loads the message label before the first setter. All three setters rebuild the text box. Use `XHostMessage("m001_910").number(5).wait()`. A second constructor argument selects a player's remote for an A/B question. Never yield between constructing a message and adding its arguments.
- `tools/debug_window.py` uses a dedicated Windows hotkey thread with `MOD_NOREPEAT` and a named event for reopening a hidden window. `wpx_debug.py` recognizes both log IDs and validates the mailbox before every edit. Check current-session log lines and timestamps. Dolphin can append to a previous log.

## Verification and remaining checks

See design/RECOVERY.md. The false welcome payout, null player at 0x8036b800, null message text at 0x803f58d0 and stationary gate marker are regression risks. Keep the four-player guard, label-before-argument order and STATE_RESERVED during timing. The native setIdle writes STATE_IDLE. Never open a blocking bag from Dice_rollWait. Use Camera::getLookAt for the aim point. On PAL getLookAtPos returns the eye.

## SDK facts that matter (learned the hard way)

- Headers for your own code go in `mod/include/` (the build adds `-i <mod>` and `-i <mod>/include` only).
- Hook kinds: `void` (all handlers run), `bool` (first `true` wins, skips the game's code), exclusive.
  Only hooks documented "may sleep" (`Island_intro`, `Island_introWelcome`, `Island_turnStart`) may wait
  (`NdProcess::sleepV`, `ui::waitA`, host messages). The shop and pickup loops at `Island_turnEnd` were also tested successfully in Dolphin.
- `Board_roundResults` is ALSO called while a new game's board loads (all places 0) — ignore it then.
- mr001 is unloaded during every minigame: statics reset; persistent game state goes in `wpBoardSave`
  (re-fetch at every `Board_start`); cross-game data in `wpSaveBlock`.
- Board flow: each round = minigame first (it sets dice bonuses), then each player's turn.
- Settings variables must be `WP_EXPORT` and initialized non-zero.
- Limits: 6 KB `main` code shared, 8 handlers per main.dol hook, 1 MB save data, sound heap 8 MB.
- No API to create a new island or new space nodes: the island is Board Game Island (`mr001`) changed
  through ~89 hooks; real new spaces need editing map models (`m001_77` board spaces, `m001_78` cave).
- New minigames are new RELs `mg<id>` (template `templates/minigame`), ids e.g. 113–199, 225–299,
  305–399, 447–499, 510–999. Need rules archive, thumbnail (160×120 RGB565), texts `MG<id>`, `_rule`, `_cont`.
- Art (models `.brres`, layouts `.brlyt/.brlan`, effects `.breff`) must be made with outside Wii tools
  (BrawlCrate, etc.); the SDK only loads them (`ui`, `vfx`, `cs` kits in `include/wp/mod/`).
- Useful headers: `include/wp/mr001/{Island,IslandProc,PlayerManager,SpaceManager,SpaceTypes,DiceRoller,IslandMessageWindow}.hpp`,
  `include/wp/GameData.hpp`, `include/wp/mod/{hooks_mr001,save,ui,vfx,sound}.h`; `docs/hooks.md`.

## Next steps

Finish the open recovery checks before bounty, half-time twist, first minigame, modes or other additions. Confirm PartyLauncher regenerated the board REL before crediting gameplay evidence to a build.

## Working with this user

- Casual, excited, types fast with typos; wants big, "completely different from the original" features.
- Prefers you to just proceed ("go ahead"); keep them posted briefly while working.
- They test in game and paste Dolphin warnings; read the log yourself rather than asking them to.
- They push back when a plan skips steps ("arent we doing this in order?"): follow the agreed order
  unless they say otherwise, and say where each change sits in it.
- The user moves between agents (Claude, Codex, SubQ Savant/OpenCode). If they request a switch,
  refresh this file and `CONVERSATION.md` with the current state.
- A `CLAUDE.md` in `C:\Users\WeirdMM\Downloads` describes a persona ("Nyx") for a different person on a
  Mac — it does not match this user's setup and was not followed. Ask the user before adopting it.
