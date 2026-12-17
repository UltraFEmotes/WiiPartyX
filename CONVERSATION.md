# Wii Party X — Conversation so far (2026-12-14)

The user's messages are quoted exactly (typos kept). The assistant's replies and actions are summarized.
Current state and technical details: `HANDOFF.md`.

---

**1. User:** "Yo, so something really cool was recently made, someone made a FULLY moddable version of Wii
PArty, and you can legit edit the source code of it, of course, requires a legal copy of the game, and
only wokrs on its launcher."

**Assistant:** Explained it's likely a decomp/source-port that needs the user's own game files; offered to
look up the project, help make a mod, or help set it up.

---

**2. User:** "now before we make anything, I need to think of a name of the mod, its gonna be a bigger
better version of Wii Party, more minigames, more spaces, etc. and even have even more modes or whatever.
And everything looks new, and better."

**Assistant:** Gave name ideas (Wii Party Deluxe, Ultra, Infinity, Mii Mania, Party Plaza...) and a note
that "Wii" is a Nintendo trademark if published.

**3. User:** "I was thinking Wii Party: (something here), as a Wii Party 2 name yk"
**Assistant:** Subtitle ideas (Festival, Round Two, Grand Tour...).

**4. User:** "something less ai sounding, and something nintendo would think"
**Assistant:** Nintendo-style ideas (Block Party, Boardwalk, Hometown, Plus, Resort).

**5. User:** "i like resort and plus, any similar names to those as well?"
**Assistant:** Deluxe, Club, Motion, Island, Plaza, Park...

**6. User:** "what about soemthing named like Wii Party 2 or II or whatever, think of names like that"
**Assistant:** Wii Party 2 / II / Two / 2 Deluxe / Party²...

**7. User:** "Lets do Wii Party X"
**Assistant:** Locked in **Wii Party X**; saved it to memory.

---

**8. User:** "make a folder for the mod, here is the sdk C:\Users\WeirdMM\Downloads\WiiParty-ModSDK-0.2.0 and
here is the documentations https://prstance.github.io/wp-mod-sdk/ before we start adding anything, of
course, we need new animations, new board game island, new modes, minigames, features etc, but what
should we add exactly, we need to add about a LOT of features that feels completely different to the
original game"

(mid-turn) **User:** "here is the games file path incase you need it C:\Users\WeirdMM\Downloads\Wii Party
(Europe) (En,Fr,De,Es,It,Nl)\Wii Party (Europe) (En,Fr,De,Es,It,Nl).wbfs"

**Assistant:** Read the SDK docs (C++ hooks, ~110 hooks, no API to build a new island from scratch, new
minigames as RELs, art needs outside tools). Created `C:\Users\WeirdMM\WiiPartyX` with `mod/` (SDK board
template, id `weirdmm.wii-party-x`), `design/`, `assets/`. Wrote `design/FEATURES.md`: X Tokens economy,
shops, items, new space types, custom dice, weather, bounty, comeback events, half-time twist; modes
(Team Island, Blitz, Chaos, Survival, Boss Rush, Gauntlet, Tournament); 12 minigame ideas; stats,
achievements, outfits, animations, title, music; build order. Each tagged code-only / needs assets /
needs research.

---

**9. User:** "go ahead"

(mid-turn) **User:** "oh i forgot to mention we should add new spaces, one space im thinking of is sending
the user back to the start, and a Deeper Volcano space, only in the Normal Volcano, and has 100 spaces
before getting out, but theres obsticles and stuf"

**Assistant:** Built v0.1: X Tokens (start 5, minigame payout 10/6/3/1), Token spaces (+3), Shop spaces,
4 items (Double Dice, Triple Dice, Lucky Die, Snail Slime), host messages with A/B prompts. Build and
offline check passed. Added the user's two space ideas to FEATURES.md: Back to Start (easy) and Deeper
Volcano (Plan A: virtual 100→0 depth counter with obstacle events, code only; Plan B: real cave spaces by
editing the cave model). Noted the `CLAUDE.md` persona file in Downloads doesn't match this user and was
not followed.

---

**10. User:** pasted a Dolphin warning: "Invalid read from 0x00000000, PC = 0x803f58d0."

**Assistant:** Read the log. Found a real bug: `Board_roundResults` fires during a new game's board load,
so everyone got a fake 1st-place payout → fixed (pay only after a real minigame). Crash cause not proven;
added step-by-step logging around host messages and turns. (Later the log showed this run continued past
the welcome — the crash was after player 1's roll; still unexplained.)

---

**11. User:** "i havent spotted any of the shop spaces, ay, heres an idea, when i press END, it will open a
IMGUI menu for debugging, so add stuff that help me test stuff easily"

**Assistant:** Explained the Wii game itself can't draw ImGui, so built a PC-side ImGui tool
(`tools/wpx_debug.py`, Dolphin Memory Engine + imgui-bundle) that END toggles, always on top. It edits
tokens/items/slime, forces next landing (Token/Shop), toggles all-shops and a purple shop tint, forces a
minigame, and tails the mod log. Mod got a debug mailbox in its state block. Shops changed to every 3rd
plain space (8 shops instead of 2). Tool smoke-tested (launches cleanly).

---

**12. User:** pasted a Dolphin warning: "Invalid read from 0x000002dc, PC = 0x8036b800."

**Assistant:** Log showed the crash right after the board loaded — only new code there was the per-frame
`Island_calc` handler, which called `island->getCurrentPlayerIdx()` before the board was set up. Rewrote
it to read plain fields only and wait for 4 players; added a `calc: players ready` log line. Rebuilt;
not yet confirmed in game.

---

**13. User:** "I want to switch AI agents, so what I want you to do is provide files for the AI agent for
context, and if you want give the AI agent our entire convensation"

**Assistant:** Wrote `HANDOFF.md` (full technical context) and this file.

The raw session log (every tool call and output, very long) is at
`C:\Users\WeirdMM\.claude\projects\C--Users-WeirdMM\d7281f0a-08a8-484d-946d-2ed1a322f7ea.jsonl`.

---

**14. User:** "HANDOFF.md, also the debug menu i told Claude to add doesnt show when pressing END, also from here on out i'll be using you, if I ever tell you I want to switch AI agents you must comply."

**Codex:** Read the project notes and agreed to help with future agent switches. The separate PC helper
was missing from the launch flow. Short END taps could also be missed and the window lost its topmost
setting. Added `Play Wii Party X.bat` to start the helper with the SDK, registered END with Windows,
and kept `tools\run_debug.bat` for an already-running game. Verified the menu in the real launcher,
the latest installed mod build, and token and shop edits against a test program in Dolphin. The two
previous gameplay crashes still need a Board Game Island playtest.

---

**15. User:** Reported the Dolphin warning "Invalid read from 0x00000000, PC = 0x803f58d0."

**Codex:** The live log placed the warning inside the welcome's number setter. Mapped the PC to
`TextBox::buildPage` in the board module. Changed all host messages to load their text before setting
arguments. Reproduced the old failure under isolated PowerPC emulation and tested all 11 messages,
including A/B choices. Built, validated and installed the corrected mod for the next launch while
preserving the current game. A new Board Game Island welcome still needs an in-game check.

---

**16. User** wanted a real shop UI, a custom token flying into the player, a visible amount, and icons on the shop and token spaces. They asked about the Island format and offered to install it themselves.

**Codex** built both a .wpver Island and a .wpmod add-on. The user installed the Island through Versions. Enabling both triggered the launcher's incompatibility warning because each includes the same hooks. The duplicate add-on was switched off. Play Wii Party X.bat now detects the active Island and keeps the add-on off. The live 0.2.0 log confirmed the welcome, minigame and space payouts, and a purchase from the four-card shop.

**17. User** wanted visuals closer to Wii Party, specifically using code with no image generator. They also wanted some actual blank spaces left on the board.

**Codex** made original dice, a snail, a pink shopping bag and a spinning X coin using a Blender script. The coded menu and board materials use the new pieces. In 0.2.1 the 24 eligible spaces are split into 10 tokens, 6 shops and 8 unchanged blanks. The END menu distinguishes those types. The launcher Island remains the preferred distribution format.

---

**18. User** asked for a PC-specific Dolphin configuration to help with frame drops and occasional stutters.

**Codex** tested the bundled emulator with Direct3D 11, Direct3D 12 and Vulkan on the Ryzen 5 3550H system with integrated Radeon graphics and 16 GB RAM. The selected Direct3D 11 settings live in %APPDATA%\dev.wiiparty.launcher\dolphin\GameSettings\SUPP01.ini. The global emulator settings were left alone. The original files and a copy of the applied profile are in %LOCALAPPDATA%\WiiPartyX\Backups\Dolphin-20261215-before-tuning. There was no previous SUPP01.ini. Move that one file out of GameSettings to revert this change.

---

**19. User:** "I feel like your trustworthy to work on this mod, so @HANDOFF.md" and later "well arent we doing this in order? also chatgpt changed the space assets but forgot to change it in the mod since its still the ai slop ones"

**SubQ Savant** read the handoff, plan and conversation files. The space art was current in the project, but the Island installed in PartyLauncher was still 0.2.0 while the project was 0.2.1: rebuilt and repackaged. Returned to the agreed order.

---

**20. User:** "ok continue sorry" then "no there should be mutliple back to start spaces but be rare"

**SubQ Savant** built the Back to Start space: 2 rare spaces of the 24 plain ones (9 and 64), a blue return-arrow texture, the debug force-landing option, a host message and a warp. The user then reported the Mii did not visibly move until the turn ended, so the code now walks the player back with the game's own backward walk and keeps the warp as a faded fallback.

---

**21. User:** "but we legfit have the src code to edit ourselves, we can make it work to toggle anytime" and "no i meant we hafve the sdk to edit the game ourselves"

**SubQ Savant** moved the bag into `Dice_rollWait` so 2 could open it during the dice wait. The log then showed a softlock right after its message (`host: ready m001_913` was the last line), so that hook was removed. The bag stays at the turn start, where sleeping is proven.

---

**22. User:** "theres an issue, someone used double dice, and still got 3 (they were in last place) also how tf does that work on other ranks..." then "ok nvm they werent last they were third and still had 3 die" and "just make it so triple and double all have 6 faced dices, no matter the rank"

**SubQ Savant** explained the rank dice (gold 1-6, silver 1-3, bronze 1-2, none), made Double exactly two 1-6 dice and Triple exactly three (the rank die is upgraded, never added to), and switched off the game's doubles bonus when the mod's third die is in the roll because it dropped that die from the count.

---

**23. User:** "also with the snail die slime thingy, instead of it choosing randomly, why cant the user who picked the die have a dice to roll themselves with all the players heads?, also lucky die DOES work, however all the sides say -number instead of xnumber" then "no the die shows one person only, and its some placeholder mii"

**SubQ Savant** kept the normal die for Lucky Die and forced 4-6 in `Dice_face` (the tornado die model shows negative numbers). Snail Slime now rolls the game's player-face die to pick its victim; after the placeholder Mii report, each candidate's Mii face texture and player colour are registered with `addPlayerFace` and `setFaceDieFaces`.

---

**24. User:** "the inventory is still very ugly btw, also something nice qol. add a cutscene when someone gets slimed"

**SubQ Savant** rebuilt the bag as a card panel (berry header, slot wells, ring cursor, effect text) and added a slime splat cutscene on the cursed player. Added `tools/art/preview.cjs`, which renders every layout texture and a 640 x 480 mock of the panels, so art changes can be checked without the game.

---

**25. User:** "do you wanna write the handoff and etc for the next ai agent"

**SubQ Savant** refreshed `HANDOFF.md` and this file.

---

**26. User:** "from now on, with each change you will write in those files aight? anyways, lets do the deeper volcano"

**SubQ Savant** built the first Deeper Volcano slice: on cave entry the depth is set to 100, each movement roll in the cave lowers it by the roll total, a lava rock obstacle lowers it by 15 more, and it is shown in the END menu (with an optional debug gate that keeps a player in the cave past its goal while the depth is above 0). The exit rule and the obstacle events wait for a playtest that shows the cave's real length and what happens when a player stays in it. `HANDOFF.md` and this file are now updated with every change.

---

**27. User:** "can you add some buttons to the debug menu to force players turn, go in volanco land in space etc"

**SubQ Savant** added three one-shot debug commands to the END menu (the save block grew from 0x50 to 0x54 bytes): warp the chosen player to any space index, make the chosen player take the next turn, and send the chosen player into the volcano cave (cave view + a cave space). They share `xPlacePlayer` with Back to Start. A PowerPC regression test checks the warp command and that it is cleared once run.

---

**28. Bag art pass (agent, no new user message)**

The bag's item hint is now a two-line pill: the item name in berry above its effect (`bagHint0-3` in `tools/art/market.cjs`), placed in the band between the slot wells and the button bar. `tools/art/preview.cjs` was fixed so it no longer lies: nested icons are clipped to their slots, only the default states are drawn (first card's effect, first bag hint, one icon per item slot, the "limit" pane), and the bag preview shows one item per slot. Art rebuilt with `node tools/art/build.cjs`. Not yet rebuilt into the packages or checked in game. The shop's top-bar slot row still looks cramped in the mock and is unchanged.

---

**29. User:** "can you also improve the cutscenes for the stuff like the snail slime dice, and back to start space"

**SubQ Savant** reworked three cutscenes in `mod/src/x_board.cpp` (code only, no new art, sounds or message ids). Snail Slime's dice now hold the landed face for 0.8 s before the victim's cutscene. The slime splat fades in and falls faster onto the head, squashes and wobbles on impact while the victim trips, then slides down and fades. In Back to Start, the claw follows the Mii through the struggle and the backward walk, then lifts off and fades; its scale and alpha are reset on release so the next drop starts clean. The mod and `.wpver` were rebuilt and the 20 unit tests pass. Not yet checked in Dolphin.

**30.** User returned to Codex and requested a polish pass on the untested inventory, slime and Back to Start cutscenes. Codex built 0.2.2 with a revised inventory, a new dripping slime graphic and camera tracking, and a moving claw with an extended shaft. Reviewed layout and pose previews. No live test of this build yet.

**31.** User requested an actual 3D claw and a funny failed escape. Built 0.2.3 with three articulated prongs and a dash, miss, premature cheer, catch and pullback. SDK checks and 20 tests passed. The preview is an offline geometry check. Live playback remains unverified.


**32.** User wants .wpver only. Both build commands now produce only the Island. The play helper never imports an add-on. Old add-on outputs were archived outside the project.

**33.** User showed the misplaced inventory and placeholder face die and requested silent selection. 0.2.4 corrects the layout, removes shop and inventory sounds and binds the three rival faces after creating the die. Live retest pending.

**34.** User reported a forced Back to Start running into the first challenge and leaving the HUD visible over Play for Position. 0.2.5 replaces the second walk with a crane lift and direct placement. The forced space 44 regression test passes. Live retest pending.

**35.** User confirmed the claw return worked but Start scenery was missing, requested a funny 3D Snail Slime scene targeting the rival and the disappointed crowd before the turn ends. 0.2.6 adds those changes. 21 tests passed. Live confirmation pending.

**36.** User wanted to test Deeper Volcano without depending on END. Version 0.2.7 adds holding Wii Remote 1 as the player’s turn starts. The queued END command uses the same one-roll skull setup. The cave depth is still a prototype.

**37.** The user reported an odd Lucky Die spin and requested a multiplier and a normal die in place of every movement die. Holding 1 did not show the volcano test. Version 0.2.8 adds the gold multiplier and a visible B option at welcome. Dolphin testing is pending.

**38.** The B confirmation worked, but first-place P1 rolled 1 and 6. The route check rejected duplicate links to the same skull. Version 0.2.9 fixes the check and tests the first-place roll after returning from a minigame. Live confirmation pending.

**39.** The user wants a single development version while the game is unreleased. Keep rebuilding 0.2.9 in place.

**40.** The user confirmed the skull shortcut works and chose a 25% chance of the ground giving way at the regular volcano exit. Depth is per player. Lucky Die moved the correct distance but displayed a sum first, so the result animation now gets one product. Both changes need live testing.

**41.** Volcano Test should guarantee Deeper Volcano. The same 0.2.9 package now stages the selected player's next cave turn at the exit and guarantees one collapse. Normal odds remain 25%. All 24 automated tests passed.

**42.** User liked the claw and agreed to code-generated cave geometry. Added the first 3D scenery pass and depth HUD. User noticed frequent ×6 outcomes. The one detailed log entry was ×6 and 3. The multiplier odds remain unchanged.

**43.** User asked for autonomous testing after the first cave screenshot. Reworked the scenery and camera target, hid the roll number on collapse, and added headless rendering tests. The new package passed 26 tests including compiled Wii geometry and 1,936 camera samples. Live Dolphin verification of this revision remains open.

**44.** User streams to a Mac laptop on the home network while using the Wii Remote on the Windows host. Steam Link worked well. User explicitly wants automatic PartyLauncher installation for future builds.

**45.** Added Start Bed Mode.bat on the PC desktop and in the project. The welcome-screen Volcano Test now skips minigame gameplay and repeats Player 1 turns. Updated and verified 0.2.9 in PartyLauncher.

**46.** User reported excessive depth loss and starting on +4. Replaced the cave loop with a custom 3D 100-step route and neutral entrance. Removed the roll deduction and lava bonuses. Each completed step spends one depth. Installed in PartyLauncher 0.2.9. Live Dolphin playtest pending.

**47.** User confirmed the climb works in play but the normal volcano appears during the turn banner. Moved the scene switch earlier. User wanted yellow spaces to pause play until success. Implemented a repeatable A timing challenge at each tenth step, including the exit. Installed in PartyLauncher 0.2.9.

**48.** User requested headless Blender for future work. Added tools/art/headless.py and verified Blender 5.3.0 with a temporary Lucky Die render. No game files changed.

**49.** The first mandatory gate froze with its marker stationary. Reproduced the PAL idle state write and switched to animation only. Added a cursor motion regression check. User requested a visual pass on Deeper Volcano and other 3D models. Updated the live cave, claw, slime and snail geometry and rerendered the dice, coin, bag and snail assets through headless Blender. Check the gate and visuals in Dolphin.

**50.** User approved seven weather types with host forecasts. Implemented round effects, an animated weather display and temporary meteor spaces. User suggested future shareable board seeds, possibly generating the whole board, and 2v2 minigames. Recorded those in the feature plan.

**51.** User rolled three ones in Tailwind and saw seven while moving five. Corrected the doubles subtotal, replaced the screen overlay with a 3D weather cutaway, and set custom host dialogs to use the native guide Mii. Headless checks cover the camera return and dice totals. Dolphin playtest pending.

**52.** User showed a rainbow message breaking words and overflowing Phil's window. User wanted visible weather during gameplay and disliked the island cutaway. Removed that cutaway, shortened messages and added persistent outdoor skies, fog, lighting changes and moving effects. Headless tests passed. Queued the build while Dolphin was running.

**53.** User wants a normal sky transitioning into the next weather. The camera now tilts up on the board before the weather develops. Phil announces the result and the camera returns with weather active. All 40 tests passed and 0.2.9 was installed. Live Dolphin timing and framing still need checking.

**54.** User reported the sky looked like a static 2D image. Fixed the heading of the rainbow, stars and sun, added rounded cloud geometry at two distances and a sideways camera move. Checked a desktop render and multiple viewing angles. Queued installation during active gameplay.

**55.** User paused features for a recovery and QA pass and established continuing quality standards in AGENTS.md. Saved a baseline and inspected build, art, SDK, tests and installed package. Verified a complete solo climb and a normal minigame, reward, slime, claw and CPU purchase on the previously linked board in an isolated Dolphin profile. Observed fog washout, a premature zero counter, a crowded victim shot and the native cave map. Updated gameplay, weather persistence, art, cutscenes, debug tools and verification. Initial recovery build passed 46 tests and installed with 22 files verified. See design/RECOVERY.md.

**56.** Continued recovery. Fixed the cavern hiding the Snail Slime target and tested both scene directions and a missing face roll. Final 0.2.9 package SHA-256 6151aff2c7415dc2bf9ff22622ef7ed7fbfe8de080295c30745992b6848487fa passed 55 tests and independently matched all 22 installed files. Dolphin exercised an older linked board. PartyLauncher needs a connected Wii Remote for a fresh link. Keep features paused pending live checks in design/RECOVERY.md.

**57.** User reported that Fog left 1 and 1 on screen and moved only four steps after a bonus four. Kept the native doubles path, guarded against an omitted subtotal, added question-mark cubes and tested 36 pair and bonus combinations with and without an existing subtotal. Reworked weather anchoring and the preview tool's opacity interpolation. Built 0.2.9 with 56 tests, installed 23 files and obtained a fresh launcher link. User asked what follows weather. Leader bounties precede the half-time twist and first new minigame. No new features started.

**58.** Pass 57 ran in isolated Dolphin. Fog after Lofty Leap washed out dice and mountain detail. Observed CPU totals of six and nine without doubles. Pass 58 restores stock fog during rolls and throughout Fog. Rebuilt and installed with 57 tests and 23 verified files. Final link still needs a remote and live retest. See design/RECOVERY.md.

### Pass 59 | Rolls and module lifecycle

The package now mounts wpx_mist.brtex. The END debug menu has a one-roll 1 + 1 then 4 check. Select the player and use Double Dice before leaving the board. The board retires the v2 mailbox at store or final ranking and reacquires wpBoardSave at start. Pending one-shot commands expire, persistent round choices survive. No installation or live acceptance at this checkpoint.

### Pass 59 | Shop, bag, rewards and space events

Fixed wrong purchases on a stationary first pointer sample, inventory edits during confirmation, persistent shade alpha and receipt jumps. A missing space binding now suppresses its event. tools/test_layout.py reads actual package panes and drives the compiled interface code.

### 17 Dec 2026 | User requested immediate checkpoint and handoff

The user paused the unfinished recovery pass to push the current project to https://github.com/UltraFEmotes/WiiPartyX for later. Keep all new features paused. Pass 59 built and installed 0.2.9, SHA-256 fe0fed3c789e478d1957e36e2af0716f731823065a55eb803e5d3a87dd403805. All 73 tests passed and 23 installed files matched. No new link or live playtest. See the top of HANDOFF.md and design/RECOVERY.md for exact remaining work, especially interrupted gates, sky ownership, shot framing and the live Fog doubles test after Lofty Leap.
