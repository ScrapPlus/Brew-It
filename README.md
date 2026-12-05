# BrewMinigame

SKSE plugin (CommonLibSSE-NG, built from SKSE_template_QY) that adds a minigame to alchemy: heat control,
stirring rhythm or mortar grinding (pick one in the settings). The minigame screens are web views rendered by Prisma UI; settings live on
an SKSE Menu Framework page.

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

Two optional add-ons can be switched on separately in the settings (both are off by default):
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
Open the mod control panel (SKSE Menu Framework) and pick "Brew Minigame / Settings". Changes are saved when you press
Save or close the menu. Everything is also in `Data/SKSE/Plugins/BrewMinigame.json`, which is used on its own if the
Menu Framework is not installed.

- General: enable, brew duration
- Difficulty: sweet spot size at Alchemy 0 and 100, sweet spot speed, extra speed and shrink per additional effect, gusts
- Overheating: overheat level, penalty per second, boil-over time (0 = never)
- Mortar grinding: duration, lump count and toughness, pestle size, grinding needed per pass, circling requirement,
  plus the rim hazard and pressure add-ons (on/off and their numbers)
- Stirring rhythm: tempo, note density, fall time, timing windows, stray penalty, spill limit
- Results: minimum score and potency multiplier for each tier (tier names are edited in the JSON)

## Requirements
- Skyrim SE/AE, SKSE, Address Library
- Prisma UI (https://www.nexusmods.com/skyrimspecialedition/mods/148718)
- SKSE Menu Framework (optional, for the settings page)
- To build: everything in the template README. `PrismaUI_API.h` and `SKSEMenuFramework.h` are already in `include/`.

## Build
```
cmake --preset release
cmake --build build/release
```
Then install the DLL together with the contents of `dist/`:
- `dist/SKSE/Plugins/BrewMinigame.json`  -> `Data/SKSE/Plugins/`
- `dist/PrismaUI/views/BrewMinigame/`, `BrewRhythm/` and `BrewMortar/` -> `Data/PrismaUI/views/`

## Testing the minigame without the game
Open `dist/PrismaUI/views/BrewMinigame/index.html` or `.../BrewRhythm/index.html` or `.../BrewMortar/index.html` in a browser. With no plugin attached it runs a demo brew
and logs the result to the console.

## Known limits
- The vanilla craft happens first (ingredients are consumed, the potion is added), then the minigame decides
  whether the potion is removed or swapped for a boosted version.
- Keyboard and mouse only; no gamepad input yet (mortar grinding needs a mouse).
- Not compiled yet: see the notes in the chat about the craft listener and `CopyMagicItemData`.
