# Wii Party X • 0.2.9

Use **Wii-Party-X-0.2.9.wpver** in PartyLauncher → **Versions**. Select Wii Party X there and leave its entry in **Mod library** off. Only the Island is built.

This release needs the PAL game (`SUPP01`) and English for the new board messages. It changes Board Game Island. Your disc stays intact.

## Playing

Everyone starts with 5 X Tokens. Minigame places pay 10, 6, 3 and 1. The gold X flies into each player at the start of their turn. Watch the amount above the player and the balance at the bottom of the screen. The wallet holds 999.

| Space | Result |
|---|---|
| Gold X coin | Collect up to 3 tokens. |
| Pink bag | Point at a card or use the D-pad. A buys one item. B leaves. |
| Blue arrow | The crane takes you back to Start. |
| Meteor | Lose up to four tokens. |
| Plain tile | The turn ends normally. |

The shop shows your balance and three item slots. Double Dice costs 8, Triple Dice 15, Lucky Die 10 and Snail Slime 12. Before rolling, choose A to use an item or B to keep it. You can use one item each turn.

## Weather and Deeper Volcano

Phil announces the round weather before the first player's payout. Rain adds one step from a plain tile, Tailwind adds two, Fog hides ordinary rolls behind question marks until movement and reveals doubles with the bonus included, Storm costs one player up to three tokens, a meteor shower puts three hazards on plain tiles, Rainbow doubles earnings and Sunny keeps the normal rules.

At the regular volcano exit, the ground gives way one time in four. Climb 100 pads. At every yellow gate, press A when the marker is in the green zone. A miss retries that gate. A success spends the remaining roll on the next pads. Beat the last gate to leave.

Choose A for a normal game or B at the welcome for solo Volcano Test. This repeats Player 1 and skips minigame play after the initial draw. The first two staged rolls lead to the skull and a guaranteed collapse. In normal play, holding Wii Remote 1 through payout or choosing Queue volcano test in END stages a single test without switching to solo rules. In END, Next round overrides the next regular weather draw once. A warp waits for turn preparation.

## Development

Run these commands in the WiiPartyX project root. The repository includes the generated mod assets. Supply your own PAL disc image.

```powershell
python -B tools\build_release.py
python -B -m unittest discover -s tools -v
```

The build uses Wii Party Mod SDK 0.2.0 in `Downloads` or `WPMOD_SDK`. The Island goes in `mod\build`. The wrapper installs and verifies the Island automatically when Dolphin is closed. The PC helper dependencies are in `tools\requirements.txt`. The required compiled board tests use `unicorn==2.1.4`.

To debug, open `Play Wii Party X.bat`. Press END to toggle the helper. For an existing session use `tools\run_debug.bat`. The next-landing control is a one-shot override for testing. The all-shops option also changes normally blank tiles until switched off.

## Artwork

The original models in `assets\models` are rendered by `tools\art\models.py` in Blender 5.3. The script accepts piece names after `--`, such as `coin` or `snail`. Regenerating the models is optional. Use the included renders for a reproducible asset build.

```powershell
npm.cmd ci --prefix tools\art --ignore-scripts
node tools\art\build.cjs
node tools\art\build.cjs --check
```

The compiler uses Play (SIL Open Font License) through `@expo-google-fonts/play` and resvg. It writes the shop and pickup layout, four board textures and six multiplier faces, and launcher artwork. Rebuild the version package after editing artwork or `include\x_catalog.inc`.
