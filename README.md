# Brew It - An Alchemy Mini Game (BrewMinigame)

SKSE plugin (CommonLibSSE-NG, built from SKSE_template_QY) that adds a minigame to alchemy: heat control,
stirring rhythm or mortar grinding. The minigame screens are web views hosted by Magelight UI. Settings are on an
in-game Magelight page opened from Risa's All In One Menu, and on an SKSE Menu Framework page.

Version 1.2.0 adds a random minigame option and batch brewing. 1.2.1 turns the random minigame on by default and makes
the experience for extra batch potions a multiplier.

## Credits

Brew It - An Alchemy Mini Game was created by **kuroishitam**, who published it on Nexus Mods: [Brew It - An Alchemy Mini Game](https://www.nexusmods.com/skyrimspecialedition/mods/200901). All credit for the original mod and its design goes to them. This repository is a community-maintained source for it (Magelight UI port, in-game settings page, fixes and additions) and is not an official release by the original author. Please get the mod itself from the Nexus page and support the author there.

## Licence

The original author released this mod under the **GNU General Public License v3.0**, so this modified version is also licensed under GPL-3.0: see [`LICENSE`](LICENSE). You may use, change and share it under those terms, and any version you distribute must stay under GPL-3.0 with its source available.

Changes from the original release (GPL-3.0 section 5a):

- 2026-12: 1.1.0, ported to Magelight UI from the PrismaUI source; in-game Magelight settings page opened from Risa's All In One Menu.
- 2026-12: 1.2.0, random minigame option and batch brewing.
- 2026-12: 1.2.1, random minigame on by default; batch experience is a multiplier on the experience per potion.

Bundled third-party files keep their own licences (for example `MagelightUI_API.h`, MIT, (c) 2026 Severause).

## Random minigame (1.2.0)
With "Random minigame" on, every brew picks one of the ticked minigames (heat control, stirring rhythm, mortar
grinding), never the same one twice in a row when there is a choice. On by default; turn it off to always play the chosen minigame.

## Batch brewing (1.2.0)
After a craft, if you have the ingredients for more of the same potion, a "Batch brewing" window asks how many to make
in total (arrow keys or the slider, Enter to brew, Esc for just the one). One minigame then decides the quality of the
whole batch. The ingredients for the extra potions are taken from your inventory. Each extra potion gives the Alchemy
experience of one crafted potion times "Experience per extra potion" (1.0 by default; 0 gives none). The largest batch is set in the settings (25 by
default, up to 100); batch brewing can be switched off.

## Look
All three minigame screens use a Skyrim-style menu look: dark translucent panels with thin white lines, spaced capital
letters, health/stamina/magicka-colored bars and a key legend at the bottom. The styling lives in the `<style>` block
of each page's `index.html`. Skyrim's own font cannot be shipped with a mod like this, so the pages use a similar
system font (Futura / Century Gothic / Segoe UI).

## Stirring rhythm (alternative minigame)
Arrows fall toward a line, one lane per stirring direction. Press the matching arrow key (Arrow keys or WASD, or click
the buttons) as a note crosses the line. Perfect hits count fully, Good hits count half, missed notes and stray key
presses cost quality, and too many of them spill the brew. Higher Alchemy widens the timing windows; potions with more
effects play faster and with more notes. Results use the same tiers as heat control.

## Mortar grinding (alternative minigame)
The lumps are the ingredients you picked: each one is drawn as its own ingredient (flowers as blossoms, salts as
crystals, claws as claws, and so on) and shown in a list beside the bowl. Soft ingredients such as flowers and
berries grind quickly, hard ones such as salts, claws and chitin need more passes. If the plugin cannot tell which
ingredients were used, it falls back to generic colored lumps. Move the mouse in circles around the bowl and the pestle
follows, crushing every lump it passes over. Circling around the bowl grinds at full strength; dragging straight in
or out grinds much less, so scribbling does not work. Tougher lumps need several passes and shrink as you grind.
Higher Alchemy gives a bigger pestle and fewer passes; potions with more effects have more and tougher lumps.
The share of the mixture ground when time runs out sets the result (grinding everything is a perfect brew).
Mouse only.

Two optional add-ons can be switched on separately in the settings (both are on by default since 1.1.0):
- Rim hazard: pushing the pestle into the rim of the mortar counts as a hit and costs a little quality. Too many hits
  crack the mortar and the brew is lost.
- Pressure: hold the left mouse button to grind faster. Pressing heats the mixture; when the heat bar fills, pressing
  is locked for a few seconds, so you have to let go now and then.

## How heat control plays
1. Craft a potion at an alchemy table as usual.
2. A "Brewing" screen opens. Hold Space (or the mouse button) to raise the heat, release to let it cool.
3. Keep the needle inside the green zone. The zone wanders, is wider at high Alchemy, and gets smaller and faster
   for potions with more effects. Random gusts kick the heat up or down.
4. The red band at the top of the gauge is too hot. Every second spent there removes progress, and if the total
   time too hot reaches the boil-over limit the brew boils over and the potion is lost.
5. At the end, the share of time in the zone (minus the overheat penalty) sets the result:
   Failed (potion destroyed), Success x1.00 (the normal potion), Great x1.25, Excellent x1.50, Perfect x1.75.

Boosted potions are new potion forms named like `Potion of Healing (Excellent)`.
Magnitude is scaled; for effects without magnitude (e.g. Invisibility) the duration is scaled instead.

## Settings
Open Risa's All In One Menu and pick "Brew It Settings" for the in-game Magelight page; changes are saved as you make
them. The same settings are on the SKSE Menu Framework page "Brew Minigame / Settings" (saved when you press Save or
close the menu). Everything is stored in `Data/SKSE/Plugins/BrewMinigame.json`.

- General: enable, brew duration, minigame choice, random minigame, batch brewing
- Difficulty: sweet spot size at Alchemy 0 and 100, sweet spot speed, extra speed and shrink per additional effect, gusts
- Overheating: overheat level, penalty per second, boil-over time (0 = never)
- Mortar grinding: duration, lump count and toughness, pestle size, grinding needed per pass, circling requirement,
  plus the rim hazard and pressure add-ons (on/off and their numbers)
- Stirring rhythm: tempo, note density, fall time, timing windows, stray penalty, spill limit
- Results: minimum score and potency multiplier for each tier (tier names are edited in the JSON)

## Requirements
- Skyrim SE/AE, SKSE, Address Library
- [Magelight UI](https://github.com/Severause/MagelightUI) 1.5.0 or newer (hosts the minigame pages)
- Risa's All In One Menu (optional, opens the in-game settings page)
- SKSE Menu Framework (optional, for the Menu Framework settings page)
- To build: Visual Studio 2022, vcpkg and a CommonLibSSE-NG checkout. `MagelightUI_API.h`, `RisaMenuIntegrationAPI.h`
  and `SKSEMenuFramework.h` are already in `include/`. `build.ps1` builds the release DLL (paths are parameters at the top).

## Build
```
cmake --preset release
cmake --build build/release
```
Then install the DLL together with the contents of `dist/`:
- `dist/SKSE/Plugins/BrewMinigame.json`  -> `Data/SKSE/Plugins/`
- `dist/Magelight/BrewMinigame/views/` (BrewMinigame, BrewRhythm, BrewMortar, BrewBatch, settings) -> `Data/Magelight/BrewMinigame/views/`

## Testing the minigame without the game
Open any page under `dist/Magelight/BrewMinigame/views/` in a browser. With no plugin attached each one runs a demo
(a brew, the batch window or the settings page) and logs the result to the console.

## Known limits
- The vanilla craft happens first (ingredients are consumed, the potion is added), then the minigame decides
  whether the potion is removed or swapped for a boosted version.
- Keyboard and mouse only; no gamepad input yet (mortar grinding needs a mouse).
- Not yet tested in game.

## Licences
`include/MagelightUI_API.h` is from Magelight UI (MIT, (c) 2026 Severause); its licence text is in `MagelightUI-LICENSE.txt`.
