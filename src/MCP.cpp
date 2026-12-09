#include "MCP.h"

#include "Settings.h"
#include "SKSEMenuFramework.h"

namespace {
    bool g_dirty = false;
    SKSEMenuFramework::Model::Event* g_menuEvents = nullptr;

    void MarkIfChanged(bool changed) { g_dirty = g_dirty || changed; }

    bool Slider(const char* label, float* value, float min, float max, const char* format, const char* tooltip) {
        const bool changed = ImGuiMCP::SliderFloat(label, value, min, max, format);
        if (tooltip && ImGuiMCP::IsItemHovered()) ImGuiMCP::SetTooltip("%s", tooltip);
        return changed;
    }

    bool SliderI(const char* label, int* value, int min, int max, const char* format, const char* tooltip) {
        const bool changed = ImGuiMCP::SliderInt(label, value, min, max, format);
        if (tooltip && ImGuiMCP::IsItemHovered()) ImGuiMCP::SetTooltip("%s", tooltip);
        return changed;
    }

    void __stdcall OnMenuEvent(SKSEMenuFramework::Model::EventType type) {
        if (type == SKSEMenuFramework::Model::kCloseMenu && g_dirty) {
            Settings::Save();
            g_dirty = false;
        }
    }

    void RenderGeneral(Settings::Values& cfg) {
        ImGuiMCP::SeparatorText("General");
        MarkIfChanged(ImGuiMCP::Checkbox("Enable brewing minigame", &cfg.enabled));
        ImGuiMCP::Text("Minigame");
        MarkIfChanged(ImGuiMCP::RadioButton("Heat control##game0", &cfg.minigame, 0));
        ImGuiMCP::SameLine();
        MarkIfChanged(ImGuiMCP::RadioButton("Stirring rhythm##game1", &cfg.minigame, 1));
        ImGuiMCP::SameLine();
        MarkIfChanged(ImGuiMCP::RadioButton("Mortar grinding##game2", &cfg.minigame, 2));

        MarkIfChanged(ImGuiMCP::Checkbox("Random minigame each brew##random", &cfg.randomMinigame));
        if (ImGuiMCP::IsItemHovered()) {
            ImGuiMCP::SetTooltip("%s", "Every brew picks one of the ticked minigames, never the same one twice in a row.");
        }
        ImGuiMCP::Text("In rotation:");
        ImGuiMCP::SameLine();
        MarkIfChanged(ImGuiMCP::Checkbox("Heat control##rheat", &cfg.randomHeat));
        ImGuiMCP::SameLine();
        MarkIfChanged(ImGuiMCP::Checkbox("Stirring rhythm##rrhythm", &cfg.randomRhythm));
        ImGuiMCP::SameLine();
        MarkIfChanged(ImGuiMCP::Checkbox("Mortar grinding##rmortar", &cfg.randomMortar));

        ImGuiMCP::SeparatorText("Batch brewing");
        MarkIfChanged(ImGuiMCP::Checkbox("Batch brewing##batch", &cfg.batchEnabled));
        if (ImGuiMCP::IsItemHovered()) {
            ImGuiMCP::SetTooltip("%s", "After a craft, choose how many of the same potion to brew from the ingredients you have. "
                                       "One minigame decides the quality of the whole batch.");
        }
        if (cfg.batchEnabled) {
            MarkIfChanged(SliderI("Largest batch##batchmax", &cfg.batchMax, 2, 100, "%d potions", nullptr));
            MarkIfChanged(Slider("Experience per extra potion##batchxp", &cfg.batchExperienceMult, 0.f, 3.f, "x%.2f",
                                 "Alchemy experience for each extra potion, as a multiple of what one crafted potion gives. "
                                 "1 = as if each were crafted on its own, 0 = none."));
        }
    }

    void RenderHeatGeneral(Settings::Values& cfg) {
        ImGuiMCP::SeparatorText("Heat control");
        MarkIfChanged(Slider("Brew duration##duration", &cfg.durationSeconds, 5.f, 30.f, "%.0f s",
                             "How long the heat has to be controlled."));
    }

    void RenderMortar(Settings::Values& cfg) {
        ImGuiMCP::SeparatorText("Mortar grinding");
        MarkIfChanged(Slider("Brew duration##mdur", &cfg.mortarDurationSeconds, 6.f, 40.f, "%.0f s",
                             "Time to grind everything. Finishing early counts as fully ground."));
        MarkIfChanged(Slider("Lumps##mlumps", &cfg.mortarLumpsBase, 3.f, 24.f, "%.0f", nullptr));
        MarkIfChanged(Slider("Extra lumps per additional effect##mlumpsfx", &cfg.mortarLumpsPerExtraEffect, 0.f, 8.f,
                             "%.0f", nullptr));
        MarkIfChanged(Slider("Toughest lump (passes)##mpass", &cfg.mortarMaxPasses, 1.f, 6.f, "%.1f",
                             "Each lump needs between 1 and this many passes."));
        MarkIfChanged(Slider("Extra toughness per additional effect##mpassfx", &cfg.mortarPassesPerExtraEffect, 0.f,
                             2.f, "%.1f", nullptr));
        MarkIfChanged(Slider("Pestle size at Alchemy 0##mp0", &cfg.mortarPestleRadiusAtSkill0, 10.f, 60.f, "%.0f px",
                             "A bigger pestle covers more lumps at once."));
        MarkIfChanged(Slider("Pestle size at Alchemy 100##mp100", &cfg.mortarPestleRadiusAtSkill100, 10.f, 60.f,
                             "%.0f px", nullptr));
        MarkIfChanged(Slider("Grinding needed per pass at Alchemy 0##mpx0", &cfg.mortarPassPxAtSkill0, 60.f, 400.f,
                             "%.0f px", "How far you have to circle over a lump for one pass. Lower is easier."));
        MarkIfChanged(Slider("Grinding needed per pass at Alchemy 100##mpx100", &cfg.mortarPassPxAtSkill100, 60.f,
                             400.f, "%.0f px", nullptr));
        MarkIfChanged(Slider("Circling requirement##mcirc", &cfg.mortarCircleBias, 0.f, 1.f, "%.2f",
                             "0 lets any movement grind, 1 grinds only when moving around the bowl."));
        MarkIfChanged(Slider("Speed cap##mspeed", &cfg.mortarSpeedCap, 200.f, 2000.f, "%.0f px/s",
                             "Moving faster than this adds no extra grinding."));

        ImGuiMCP::SeparatorText("Mortar add-ons");
        MarkIfChanged(ImGuiMCP::Checkbox("Rim hazard##mrim", &cfg.mortarRimHazard));
        if (ImGuiMCP::IsItemHovered()) {
            ImGuiMCP::SetTooltip("%s", "Pushing the pestle into the rim of the mortar counts as a hit and costs quality.");
        }
        if (cfg.mortarRimHazard) {
            MarkIfChanged(SliderI("Rim hits before the mortar cracks##mrimlimit", &cfg.mortarRimHitLimit, 1, 20, "%d",
                                  "Reaching this many rim hits cracks the mortar and ruins the brew."));
            MarkIfChanged(Slider("Quality lost per rim hit##mrimpen", &cfg.mortarRimPenalty, 0.f, 0.2f, "%.2f",
                                 "Share of the ground mixture lost for every rim hit."));
        }

        MarkIfChanged(ImGuiMCP::Checkbox("Pressure (hold left mouse button)##mpress", &cfg.mortarPressure));
        if (ImGuiMCP::IsItemHovered()) {
            ImGuiMCP::SetTooltip("%s", "Pressing grinds faster but heats the mixture. Overheating locks pressing for a while.");
        }
        if (cfg.mortarPressure) {
            MarkIfChanged(Slider("Pressure grinding bonus##mpressmult", &cfg.mortarPressureMult, 1.f, 4.f, "x%.1f",
                                 "Grinding speed while pressing."));
            MarkIfChanged(Slider("Heat gained while pressing##mheatup", &cfg.mortarHeatPerSecond, 0.05f, 1.5f,
                                 "%.2f /s", "The heat bar fills from 0 to 1."));
            MarkIfChanged(Slider("Cooling while not pressing##mheatdown", &cfg.mortarCoolPerSecond, 0.05f, 1.5f,
                                 "%.2f /s", nullptr));
            MarkIfChanged(Slider("Lockout after overheating##mlock", &cfg.mortarLockoutSeconds, 0.f, 8.f, "%.1f s",
                                 "How long pressing is disabled after the mixture overheats."));
        }
    }

    void RenderRhythm(Settings::Values& cfg) {
        ImGuiMCP::SeparatorText("Stirring rhythm");
        MarkIfChanged(Slider("Brew duration##rdur", &cfg.rhythmDurationSeconds, 6.f, 40.f, "%.0f s",
                             "Length of the note chart."));
        MarkIfChanged(Slider("Tempo##rbpm", &cfg.rhythmBpm, 60.f, 200.f, "%.0f bpm", nullptr));
        MarkIfChanged(Slider("Extra tempo per additional effect##rbpmfx", &cfg.rhythmBpmPerExtraEffect, 0.f, 40.f,
                             "%.0f bpm", "Potions with more effects are stirred faster."));
        MarkIfChanged(Slider("Note density##rdens", &cfg.rhythmDensity, 0.1f, 1.f, "%.2f",
                             "Chance of a note on every half-beat."));
        MarkIfChanged(Slider("Extra density per additional effect##rdensfx", &cfg.rhythmDensityPerExtraEffect, 0.f,
                             0.2f, "%.2f", nullptr));
        MarkIfChanged(Slider("Note fall time##rtravel", &cfg.rhythmTravelSeconds, 0.6f, 3.f, "%.1f s",
                             "How long a note takes to reach the line. Lower is harder."));
        MarkIfChanged(Slider("Perfect window at Alchemy 0##rp0", &cfg.rhythmPerfectMsAtSkill0, 15.f, 150.f,
                             "%.0f ms", "Timing error still counted as Perfect (plus or minus)."));
        MarkIfChanged(Slider("Perfect window at Alchemy 100##rp100", &cfg.rhythmPerfectMsAtSkill100, 15.f, 150.f,
                             "%.0f ms", "The window grows linearly with Alchemy skill up to this."));
        MarkIfChanged(Slider("Good window multiplier##rgood", &cfg.rhythmGoodMultiplier, 1.2f, 4.f, "x%.1f",
                             "A Good hit is allowed this many times the Perfect window. Good counts half."));
        MarkIfChanged(Slider("Stray press penalty##rstray", &cfg.rhythmStrayPenalty, 0.f, 2.f, "%.1f",
                             "Notes worth of quality lost for pressing a key when no note is there."));
        MarkIfChanged(SliderI("Spill limit##rspill", &cfg.rhythmMissLimit, 0, 40, "%d",
                              "Missed notes plus stray presses before the brew spills and is ruined. 0 disables spilling."));
    }

    void RenderDifficulty(Settings::Values& cfg) {
        ImGuiMCP::SeparatorText("Difficulty");
        MarkIfChanged(Slider("Sweet spot size at Alchemy 0##zone0", &cfg.zoneWidthAtSkill0, 0.05f, 0.6f, "%.2f",
                             "Size of the green zone as a share of the heat gauge."));
        MarkIfChanged(Slider("Sweet spot size at Alchemy 100##zone100", &cfg.zoneWidthAtSkill100, 0.05f, 0.6f,
                             "%.2f", "The zone grows linearly with your Alchemy skill up to this size."));
        MarkIfChanged(Slider("Sweet spot speed##drift", &cfg.baseDrift, 0.3f, 3.f, "%.2f",
                             "How fast the green zone wanders up and down."));
        MarkIfChanged(Slider("Extra speed per additional effect##driftfx", &cfg.driftPerExtraEffect, 0.f, 1.f,
                             "%.2f", "Potions with more effects are harder to brew."));
        MarkIfChanged(Slider("Zone shrink per additional effect##shrink", &cfg.zoneShrinkPerExtraEffect, 0.f, 0.25f,
                             "%.2f", "Share of the zone lost for every effect beyond the first."));
        MarkIfChanged(Slider("Heat gusts##gust", &cfg.gustStrength, 0.f, 2.f, "%.2f",
                             "Random kicks to the heat while brewing. 0 turns them off."));
    }

    void RenderOverheating(Settings::Values& cfg) {
        ImGuiMCP::SeparatorText("Overheating");
        MarkIfChanged(Slider("Overheat level##hot", &cfg.overheatLevel, 0.5f, 0.98f, "%.2f",
                             "Heat above this line is too hot. The green zone never reaches it."));
        MarkIfChanged(Slider("Overheat penalty##hotpen", &cfg.overheatPenalty, 0.f, 5.f, "%.1f",
                             "Seconds of good brewing lost for every second spent too hot."));
        MarkIfChanged(Slider("Boil-over time##boil", &cfg.boilOverSeconds, 0.f, 15.f, "%.1f s",
                             "Total seconds too hot before the brew boils over and is ruined. 0 disables boil-over."));
    }

    void RenderRewards(Settings::Values& cfg) {
        ImGuiMCP::SeparatorText("Results");
        ImGuiMCP::TextWrapped(
            "Share of the brew spent in the green zone (minus overheating) decides the result. "
            "The first tier is the failure and cannot be edited here.");

        auto& tiers = cfg.tiers;
        for (std::size_t i = 1; i < tiers.size(); ++i) {
            auto& tier = tiers[i];
            ImGuiMCP::Text("%s", tier.name.c_str());
            const auto minLabel = std::format("Needs at least##min{}", i);
            const auto multLabel = std::format("Potency multiplier##mult{}", i);
            MarkIfChanged(Slider(minLabel.c_str(), &tier.minScore, 0.05f, 1.f, "%.2f", nullptr));
            MarkIfChanged(Slider(multLabel.c_str(), &tier.multiplier, 0.5f, 3.f, "x%.2f", nullptr));
            tier.minScore = std::clamp(tier.minScore, tiers[i - 1].minScore + 0.01f, 1.f);
        }
    }

    void __stdcall RenderPage() {
        auto& cfg = Settings::cfg;
        RenderGeneral(cfg);
        if (cfg.minigame == 2) {
            RenderMortar(cfg);
        } else if (cfg.minigame == 1) {
            RenderRhythm(cfg);
        } else {
            RenderHeatGeneral(cfg);
            RenderDifficulty(cfg);
            RenderOverheating(cfg);
        }
        RenderRewards(cfg);

        ImGuiMCP::Spacing();
        if (ImGuiMCP::Button("Save")) {
            Settings::Save();
            g_dirty = false;
        }
        ImGuiMCP::SameLine();
        if (ImGuiMCP::Button("Reset to defaults")) {
            Settings::ResetToDefaults();
            g_dirty = true;
        }
        ImGuiMCP::SameLine();
        ImGuiMCP::TextDisabled(g_dirty ? "Unsaved changes (saved when the menu closes)" : "Saved");
    }
}

void MCP::Register() {
    if (!SKSEMenuFramework::IsInstalled()) {
        logger::info("SKSE Menu Framework not found, settings page skipped (edit BrewMinigame.json instead)");
        return;
    }
    SKSEMenuFramework::SetSection("Brew Minigame");
    SKSEMenuFramework::AddSectionItem("Settings", RenderPage);
    g_menuEvents = SKSEMenuFramework::AddEvent(OnMenuEvent, 0.f);
    logger::info("Menu Framework page registered");
}
