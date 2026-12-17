# Wii Party X — Feature Plan (draft)

Pass 59 is installed as an unfinished recovery checkpoint. Do not start new features. Bounty, half-time, minigames and modes require user approval to resume. Live checks are tracked separately in design/RECOVERY.md.

Legend — how hard each thing is with SDK 0.2.0:
- 🟢 **Code only** — doable with hooks + C++, no new art needed
- 🟡 **Needs assets** — code is doable, but needs new models/layouts/textures/sounds made with external Wii tools (BrawlCrate, Benzin, etc.)
- 🔴 **Research** — the SDK doesn't document this; needs reverse-engineering or may not be possible yet

> Key SDK reality: there's no "create a new island from scratch" API. The new island is built by
> **taking over Board Game Island (`mr001`)** through its ~89 hooks — re-skinning it, changing the
> rules, and repurposing its spaces — plus new models/effects loaded with the `vfx` kit.

---

## 1. The new island: **"X Island"** (working name)

| Feature | What it does | Tier |
|---|---|---|
| **Currency: X Tokens** | Earn tokens from minigames and spaces; spend them in shops. Wii Party has no currency at all — this alone changes everything. | 🟢 logic / 🟡 HUD |
| **Shop spaces** | Land on one to buy an item with tokens. | 🟢 / 🟡 UI |
| **Item cards** (hold up to 3) | Use before rolling. See list below. | 🟢 / 🟡 icons |
| **New space types** (repurposed via `Player_stopped`) | Swap, Warp, Bounty, Trap, Duel, Chaos, Token +/−, Shop | 🟢 / 🟡 visuals |
| **Custom dice** (`Dice_face`) | 0–10 die, Gold die (even only), Cursed die (1–3), Elemental dice | 🟢 |
| **Weather each round** | Board_roundResults selects Sunny, Rain, Storm, Tailwind, Fog, Meteors or Rainbow. See current rules below. | Implemented, recovery in progress |
| **Volcano rework** | Instead of the eruption: rising tide or meteor strike that pushes the pack around | 🟢–🔴 |
| **Bounty system** | The leader gets a bounty; whoever passes/hits them steals tokens or spaces | 🟢 |
| **Comeback events** | Last place gets a "Lucky Break" item every few rounds | 🟢 |
| **Mid-game twist at half time** | Random rule flip (reverse direction, double dice for all, shop sale) | 🟢 / 🟡 cutscene |
| **New island look** | Re-textured terrain, new props, new sky, new day/night | 🟡🔴 |
| **Back to Start space** | Sends the player all the way back to the start space (`SpaceManager::getStartSpace`) | 🟢 / 🟡 space icon |
| **Deeper Volcano** | A 25% exit collapse leads to a 100-step climb. Every tenth step requires a timing challenge. | Custom GX environment, native cave anchor |

### Future board and minigame work

- Seeded layouts. Use a separate deterministic generator with a shareable seed. Start by shuffling eligible space types while retaining the regular paths, protected events and some blank spaces. Keep layout generation independent of dice and weather.
- Explore fully generated boards later. Verify route connectivity, challenge triggers, cameras and save compatibility first.
- 2v2 minigames. Investigate team assignment, controller slots and how team results feed the next turn order.

### Status

**0.2.9 recovery** is the current priority. All new development is paused pending verification. See RECOVERY.md. The 24 eligible spaces hold 10 tokens, 6 shops, two rare returns to Start and six blanks. Three blanks temporarily become hazards during a meteor shower. This table and the item list below include future ideas alongside existing mechanics.

- Sunny keeps normal rolls. Rain adds one step from an unmarked blank. Storm charges one player up to three tokens. Tailwind adds two steps. Fog uses question-mark dice and hides ordinary movement results until walking. Doubles show the pair, bonus and total in the native sequence. Meteor tiles cost up to four tokens. Rainbow doubles both token incomes. The forecast develops on the board and the outdoor effects pause in caves and eruptions.
- A skull can take a player to the regular volcano. Collapse happens only on reaching its exit. Each completed pad uses one step. Missed gates retry in place. Successful gates resume the same roll. The tenth gate clears the way out. Solo Volcano Test guarantees the collapse and skips weather.
- Double and Triple Dice replace the rank dice with two or three six-sided dice. Snail Slime uses a rival-face roll. That rival rolls a single 1 or 2 next turn. Weather can still add movement.

- Everyone starts with 5 tokens. Minigames award 10, 6, 3 or 1. A coin space pays up to 3. A spinning X coin flies into the player, the amount pops up and the balance counts toward 999.
- The shop shows four items, their prices, effects and your three inventory slots. Point or use the D-pad to choose. A buys one item and B leaves. CPUs select an affordable item when they have room.
- The item choices are Double Dice (8), Triple Dice (15), Lucky Die (10) and Snail Slime (12).
- Lucky Die replaces all movement dice with ×1 through ×6 and a standard six-sided die. Move their product without a doubles bonus.
- Install the `.wpver` through Versions. Keep the duplicate add-on disabled. Start **Play Wii Party X.bat** to use END.

### Item ideas
Double Dice · Triple Dice · Custom Die (pick 1–6) · Warp Pipe (random player swap) · Shield (blocks one hazard) ·
Thief Glove (steal tokens) · Snail Curse (rival rolls 1–3 next turn) · Mirror (reverse direction for a turn) ·
Token Magnet · Golden Ticket (skip the next hazard / guaranteed shop sale)

---

## 2. New modes (all ideas, pick favourites)

| Mode | Concept | Tier |
|---|---|---|
| **Party X** | The main new board mode with everything above | 🟢🟡 |
| **Team Island** | 2v2 on the board, shared token bank, team items | 🟢 |
| **Blitz** | 10 rounds, double dice always, events every turn — 15 min games | 🟢 |
| **Chaos Mode** | A random wild rule every single turn | 🟢 |
| **Survival** | Hazards eliminate players; last Mii standing wins | 🟢 |
| **Boss Rush** | All 4 players vs a CPU "boss" in 1v3 minigames, boss has a health bar | 🟢 / 🟡 HUD |
| **Gauntlet** | Back-to-back minigames, lives system, increasing difficulty | 🟢–🔴 (menu hooks) |
| **Tournament** | Bracket of 1v1 minigames | 🔴 |

Mode selection: first version through **launcher settings** (easy, `settings` in `wpmod.json`).
Later: in-game menu via `menu` hooks.

---

## 3. New minigames (custom RELs, `mg<id>`)

Starter wishlist — aim for ~10 in the first big release, grow from there:

**4-player**
1. **Tile Flip Frenzy** – flip floor tiles to your colour, most tiles wins
2. **Hot Potato Bomb** – pass the bomb with the Wii Remote before it blows
3. **Shrinking Arena** – bump each other off a shrinking platform
4. **Rhythm Run** – timed button presses to a beat
5. **Treasure Dig** – shake the Remote to dig; some spots are traps

**1 vs 3**
6. **Tank Boss** – the 1 player drives a tank, the 3 dodge and hit it
7. **Hide & Seek in the Dark** – the 1 has a flashlight

**2 vs 2**
8. **Tug of War X** – rapid shaking, team sync bonus
9. **Relay Race** – teammates hand off mid-course

**1 vs 1 / Duel**
10. **Quick Draw** – classic reaction showdown
11. **Penalty Shootout** – aim with the pointer, goalie guesses

**Solo (for single player / Gauntlet)**
12. **Endless Climber** – high-score mode with saved records

All 🟢 for logic, 🟡 for models/arena art, thumbnails (160×120) and rules screens.

---

## 4. Features & polish

| Feature | Tier |
|---|---|
| **Stats & records** saved (`wpSaveBlock`) — wins, best scores, most tokens | 🟢 |
| **Achievements / Unlockables** — unlock items, dice, outfits by playing | 🟢 / 🟡 UI |
| **Mii outfits & hats** (`MiiCharacter_body`, `vfx::attach`) | 🟡 |
| **New celebration animations** (`vfx::Set::play` motions) | 🟡 (anims in BrawlCrate/Blender) |
| **New title screen & logo** | 🟡 |
| **New music & sound effects** (`sound.json`, stream replacement) | 🟡 (needs WP Studio) |
| **Host character lines** (`ui::say`, new `messages`) | 🟢 |
| **Settings menu in launcher** — rounds, item frequency, mode, CPU difficulty | 🟢 |

---

## 5. Suggested build order

1. **Foundation** — tokens, item inventory, saved board state (`wpBoardSave`), debug logging. Code only.
2. **Shop + 4 items + 3 new spaces** — first playable "Party X" slice.
3. **Weather + bounty + half-time twist.**
4. **First new minigame** (from the template) to learn the pipeline.
5. **Modes** via launcher settings (Blitz, Chaos, Team).
6. **Visual overhaul** — HUD, icons, title, island re-texture (needs asset tools).
7. More minigames, boss rush, achievements, music.
