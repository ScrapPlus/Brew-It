#include "SettingsMenu.h"

#include <format>

#include "Settings.h"
#include "SettingsPage.h"

// Brew It's pages on the shared Magelight settings menu (SettingsPage), opened from Risa's All In One Menu.
// Same settings as the SKSE Menu Framework page in MCP.cpp; every change is saved to BrewMinigame.json at once.
namespace SettingsMenu {

    namespace {
        namespace SP = SettingsPage;

        // Tiers stay sorted: each needs a little more than the one below it.
        void SanitizeTiers() {
            auto& tiers = Settings::cfg.tiers;
            if (tiers.empty()) tiers = Settings::DefaultTiers();
            for (std::size_t i = 1; i < tiers.size(); ++i) {
                tiers[i].minScore = std::clamp(tiers[i].minScore, std::min(tiers[i - 1].minScore + 0.01f, 1.f), 1.f);
                tiers[i].multiplier = std::clamp(tiers[i].multiplier, 0.5f, 3.f);
            }
        }

        std::vector<SP::Page> Build() {
            auto& c = Settings::cfg;
            std::vector<SP::Page> pages;

            std::vector<SP::Item> general{
                SP::Toggle("enabled", "Enable brewing minigame", c.enabled, "Off = vanilla alchemy."),
                SP::Header("Minigame"),
                SP::Toggle("randomMinigame", "Random minigame each brew", c.randomMinigame,
                           "Every brew picks one of the ticked minigames below, never the same one twice in a row."),
            };
            general.push_back(SP::Header("In rotation"));
            general.push_back(SP::Toggle("randomHeat", "Heat control", c.randomHeat,
                                         "Ticked minigames are the ones a random brew can pick."));
            general.push_back(SP::Toggle("randomRhythm", "Stirring rhythm", c.randomRhythm,
                                         "Ticked minigames are the ones a random brew can pick."));
            general.push_back(SP::Toggle("randomMortar", "Mortar grinding", c.randomMortar,
                                         "Ticked minigames are the ones a random brew can pick."));
            if (!c.randomMinigame) {
                general.push_back(SP::Note("Random minigame is off: the rotation is not used."));
            } else if (!c.randomHeat && !c.randomRhythm && !c.randomMortar) {
                general.push_back(SP::Note("Nothing ticked: the minigame chosen below is used."));
            }
            general.push_back(SP::Choice("minigame", c.randomMinigame ? "Minigame when random is off" : "Minigame", c.minigame,
                                         {"Heat control", "Stirring rhythm", "Mortar grinding"},
                                         "Which minigame opens when you craft a potion. Each has its own page."));
            general.push_back(SP::Header("Batch brewing"));
            general.push_back(SP::Toggle("batchEnabled", "Batch brewing", c.batchEnabled,
                                         "After a craft, choose how many of the same potion to brew from the ingredients you have. "
                                         "One minigame decides the quality of the whole batch."));
            if (c.batchEnabled) {
                general.push_back(SP::SliderI("batchMax", "Largest batch", c.batchMax, 2, 100, " potions",
                                              "The most potions one batch can make, the first one included."));
                general.push_back(SP::SliderF("batchExperienceMult", "Experience per extra potion", c.batchExperienceMult,
                                              0, 3, 0.05, 2, "x",
                                              "Alchemy experience for each extra potion in a batch, as a multiple of what one "
                                              "crafted potion gives. 1 = as if each were crafted on its own, 0 = none."));
            }
            general.push_back(SP::Header("Defaults"));
            general.push_back(SP::Button("reset", "Reset to defaults", [] { Settings::ResetToDefaults(); },
                                         "Puts every Brew It setting back to its default.", true));
            pages.push_back({"General", std::move(general)});

            pages.push_back({"Heat Control", {
                SP::SliderF("durationSeconds", "Brew duration", c.durationSeconds, 5, 30, 1, 0, " s", "How long the heat has to be controlled."),
                SP::Header("Difficulty"),
                SP::SliderF("zoneWidthAtSkill0", "Sweet spot size at Alchemy 0", c.zoneWidthAtSkill0, 0.05, 0.6, 0.01, 2, "",
                            "Size of the green zone as a share of the heat gauge."),
                SP::SliderF("zoneWidthAtSkill100", "Sweet spot size at Alchemy 100", c.zoneWidthAtSkill100, 0.05, 0.6, 0.01, 2, "",
                            "The zone grows with your Alchemy skill up to this size."),
                SP::SliderF("baseDrift", "Sweet spot speed", c.baseDrift, 0.3, 3, 0.05, 2, "", "How fast the green zone wanders up and down."),
                SP::SliderF("driftPerExtraEffect", "Extra speed per additional effect", c.driftPerExtraEffect, 0, 1, 0.05, 2, "",
                            "Potions with more effects are harder to brew."),
                SP::SliderF("zoneShrinkPerExtraEffect", "Zone shrink per additional effect", c.zoneShrinkPerExtraEffect, 0, 0.25, 0.01, 2, "",
                            "Share of the zone lost for every effect beyond the first."),
                SP::SliderF("gustStrength", "Heat gusts", c.gustStrength, 0, 2, 0.05, 2, "", "Random kicks to the heat while brewing. 0 turns them off."),
                SP::Header("Overheating"),
                SP::SliderF("overheatLevel", "Overheat level", c.overheatLevel, 0.5, 0.98, 0.01, 2, "",
                            "Heat above this line is too hot. The green zone never reaches it."),
                SP::SliderF("overheatPenalty", "Overheat penalty", c.overheatPenalty, 0, 5, 0.1, 1, "",
                            "Seconds of good brewing lost for every second spent too hot."),
                SP::SliderF("boilOverSeconds", "Boil-over time", c.boilOverSeconds, 0, 15, 0.5, 1, " s",
                            "Total seconds too hot before the brew boils over and is ruined. 0 turns boil-over off."),
            }});

            pages.push_back({"Stirring Rhythm", {
                SP::SliderF("rhythmDurationSeconds", "Brew duration", c.rhythmDurationSeconds, 6, 40, 1, 0, " s", "Length of the note chart."),
                SP::SliderF("rhythmBpm", "Tempo", c.rhythmBpm, 60, 200, 1, 0, " bpm"),
                SP::SliderF("rhythmBpmPerExtraEffect", "Extra tempo per additional effect", c.rhythmBpmPerExtraEffect, 0, 40, 1, 0, " bpm",
                            "Potions with more effects are stirred faster."),
                SP::SliderF("rhythmDensity", "Note density", c.rhythmDensity, 0.1, 1, 0.01, 2, "", "Chance of a note on every half-beat."),
                SP::SliderF("rhythmDensityPerExtraEffect", "Extra density per additional effect", c.rhythmDensityPerExtraEffect, 0, 0.2, 0.01, 2),
                SP::SliderF("rhythmTravelSeconds", "Note fall time", c.rhythmTravelSeconds, 0.6, 3, 0.1, 1, " s",
                            "How long a note takes to reach the line. Lower is harder."),
                SP::SliderF("rhythmPerfectMsAtSkill0", "Perfect window at Alchemy 0", c.rhythmPerfectMsAtSkill0, 15, 150, 1, 0, " ms",
                            "Timing error still counted as Perfect (plus or minus)."),
                SP::SliderF("rhythmPerfectMsAtSkill100", "Perfect window at Alchemy 100", c.rhythmPerfectMsAtSkill100, 15, 150, 1, 0, " ms",
                            "The window grows with Alchemy skill up to this."),
                SP::SliderF("rhythmGoodMultiplier", "Good window multiplier", c.rhythmGoodMultiplier, 1.2, 4, 0.1, 1, "x",
                            "A Good hit is allowed this many times the Perfect window. Good counts half."),
                SP::SliderF("rhythmStrayPenalty", "Stray press penalty", c.rhythmStrayPenalty, 0, 2, 0.05, 2, "",
                            "Notes worth of quality lost for pressing a key when no note is there."),
                SP::SliderI("rhythmMissLimit", "Spill limit", c.rhythmMissLimit, 0, 40, "",
                            "Missed notes plus stray presses before the brew spills and is ruined. 0 turns spilling off."),
            }});

            std::vector<SP::Item> mortar{
                SP::SliderF("mortarDurationSeconds", "Brew duration", c.mortarDurationSeconds, 6, 40, 1, 0, " s",
                            "Time to grind everything. Finishing early counts as fully ground."),
                SP::SliderF("mortarLumpsBase", "Lumps", c.mortarLumpsBase, 3, 24, 1, 0),
                SP::SliderF("mortarLumpsPerExtraEffect", "Extra lumps per additional effect", c.mortarLumpsPerExtraEffect, 0, 8, 1, 0),
                SP::SliderF("mortarMaxPasses", "Toughest lump (passes)", c.mortarMaxPasses, 1, 6, 0.1, 1, "",
                            "Each lump needs between 1 and this many passes."),
                SP::SliderF("mortarPassesPerExtraEffect", "Extra toughness per additional effect", c.mortarPassesPerExtraEffect, 0, 2, 0.05, 2),
                SP::SliderF("mortarPestleRadiusAtSkill0", "Pestle size at Alchemy 0", c.mortarPestleRadiusAtSkill0, 10, 60, 1, 0, " px",
                            "A bigger pestle covers more lumps at once."),
                SP::SliderF("mortarPestleRadiusAtSkill100", "Pestle size at Alchemy 100", c.mortarPestleRadiusAtSkill100, 10, 60, 1, 0, " px"),
                SP::SliderF("mortarPassPxAtSkill0", "Grinding per pass at Alchemy 0", c.mortarPassPxAtSkill0, 60, 400, 5, 0, " px",
                            "How far you circle over a lump for one pass. Lower is easier."),
                SP::SliderF("mortarPassPxAtSkill100", "Grinding per pass at Alchemy 100", c.mortarPassPxAtSkill100, 60, 400, 5, 0, " px"),
                SP::SliderF("mortarCircleBias", "Circling requirement", c.mortarCircleBias, 0, 1, 0.05, 2, "",
                            "0 lets any movement grind, 1 grinds only when moving around the bowl."),
                SP::SliderF("mortarSpeedCap", "Speed cap", c.mortarSpeedCap, 200, 2000, 25, 0, " px/s", "Moving faster than this adds no extra grinding."),
                SP::Header("Add-ons"),
                SP::Toggle("mortarRimHazard", "Rim hazard", c.mortarRimHazard,
                           "Pushing the pestle into the rim of the mortar counts as a hit and costs quality."),
            };
            if (c.mortarRimHazard) {
                mortar.push_back(SP::SliderI("mortarRimHitLimit", "Rim hits before the mortar cracks", c.mortarRimHitLimit, 1, 20, "",
                                             "Reaching this many rim hits cracks the mortar and ruins the brew."));
                mortar.push_back(SP::SliderF("mortarRimPenalty", "Quality lost per rim hit", c.mortarRimPenalty, 0, 0.2, 0.01, 0, "%",
                                             "Share of the ground mixture lost for every rim hit.", 100));
            }
            mortar.push_back(SP::Toggle("mortarPressure", "Pressure (hold left mouse button)", c.mortarPressure,
                                        "Pressing grinds faster but heats the mixture. Overheating locks pressing for a while."));
            if (c.mortarPressure) {
                mortar.push_back(SP::SliderF("mortarPressureMult", "Pressure grinding bonus", c.mortarPressureMult, 1, 4, 0.1, 1, "x",
                                             "Grinding speed while pressing."));
                mortar.push_back(SP::SliderF("mortarHeatPerSecond", "Heat gained while pressing", c.mortarHeatPerSecond, 0.05, 1.5, 0.05, 2, " /s",
                                             "The heat bar fills from 0 to 1."));
                mortar.push_back(SP::SliderF("mortarCoolPerSecond", "Cooling while not pressing", c.mortarCoolPerSecond, 0.05, 1.5, 0.05, 2, " /s"));
                mortar.push_back(SP::SliderF("mortarLockoutSeconds", "Lockout after overheating", c.mortarLockoutSeconds, 0, 8, 0.5, 1, " s",
                                             "How long pressing is disabled after the mixture overheats."));
            }
            pages.push_back({"Mortar Grinding", std::move(mortar)});

            std::vector<SP::Item> results{
                SP::Note("The share of the brew done well decides the result. The first tier is the failure. "
                         "Each tier needs a little more than the one below it."),
            };
            for (std::size_t i = 1; i < c.tiers.size(); ++i) {
                auto& t = c.tiers[i];
                results.push_back(SP::Header(t.name));
                results.push_back(SP::SliderF(std::format("tier{}.min", i), "Needs at least", t.minScore, 0.05, 1, 0.01, 0, "%", "", 100));
                results.push_back(SP::SliderF(std::format("tier{}.mult", i), "Potency multiplier", t.multiplier, 0.5, 3, 0.05, 2, "x"));
            }
            pages.push_back({"Results", std::move(results)});

            pages.push_back({"About", {
                SP::Header("Brew It"),
                SP::Note("Craft a potion at an alchemy table and a minigame opens. How well you play decides the potion's quality: "
                         "botch it and the brew is ruined, nail it and you get a stronger, more valuable potion."),
                SP::Note("Esc leaves a brew unfinished; the plain potion stays."),
                SP::Note("Settings are saved to Data/SKSE/Plugins/BrewMinigame.json as you change them. Requires Magelight UI."),
            }});
            return pages;
        }
    }  // namespace

    void Setup() {
        SP::Spec s;
        s.magelightModId = "BrewMinigame.Settings";
        s.risaMenuId = "kuroishitam.BrewIt.Settings";
        s.title = "Brew It";
        s.subtitle = "Alchemy mini games";
        s.modFolder = "BrewMinigame";
        s.settingsFile = "Data/SKSE/Plugins/BrewMinigame.json";
        s.iconCodepoint = 0xf0c3;  // fa-flask
        s.accent = "#6aa84f";
        s.build = &Build;
        s.commit = [] {
            SanitizeTiers();
            Settings::Save();
        };
        s.rebuildOnChange = true;  // the mortar add-ons show their own settings when switched on
        SP::Setup(std::move(s));
    }

}  // namespace SettingsMenu
