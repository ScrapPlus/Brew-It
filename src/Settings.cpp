#include "Settings.h"

#include <fstream>
#include <nlohmann/json.hpp>

namespace {
    constexpr auto kConfigPath = "Data/SKSE/Plugins/BrewMinigame.json";
}

void Settings::ResetToDefaults() { cfg = Values{}; }

void Settings::Load() {
    ResetToDefaults();

    std::ifstream file(kConfigPath);
    if (!file) {
        logger::info("No config found at {}, using defaults", kConfigPath);
        return;
    }

    const auto json = nlohmann::json::parse(file, nullptr, false);
    if (json.is_discarded() || !json.is_object()) {
        logger::error("Could not parse {}, using defaults", kConfigPath);
        return;
    }

    cfg.enabled = json.value("enabled", cfg.enabled);
    {
        const auto mode = json.value("minigame", std::string{"heat"});
        cfg.minigame = mode == "rhythm" ? 1 : mode == "mortar" ? 2 : 0;
    }
    cfg.randomMinigame = json.value("randomMinigame", cfg.randomMinigame);
    cfg.randomHeat = json.value("randomHeat", cfg.randomHeat);
    cfg.randomRhythm = json.value("randomRhythm", cfg.randomRhythm);
    cfg.randomMortar = json.value("randomMortar", cfg.randomMortar);
    cfg.batchEnabled = json.value("batchEnabled", cfg.batchEnabled);
    cfg.batchMax = std::clamp(json.value("batchMax", cfg.batchMax), 1, 100);
    if (json.contains("batchExperienceMult")) {
        cfg.batchExperienceMult = std::clamp(json.value("batchExperienceMult", cfg.batchExperienceMult), 0.f, 5.f);
    } else if (json.contains("batchExperience")) {  // 1.2.0 on/off switch
        cfg.batchExperienceMult = json.value("batchExperience", true) ? 1.f : 0.f;
    }
    cfg.durationSeconds = std::clamp(json.value("durationSeconds", cfg.durationSeconds), 5.f, 40.f);
    cfg.zoneWidthAtSkill0 = std::clamp(json.value("zoneWidthAtSkill0", cfg.zoneWidthAtSkill0), 0.05f, 0.9f);
    cfg.zoneWidthAtSkill100 = std::clamp(json.value("zoneWidthAtSkill100", cfg.zoneWidthAtSkill100), 0.05f, 0.9f);
    cfg.baseDrift = std::clamp(json.value("baseDrift", cfg.baseDrift), 0.3f, 4.f);
    cfg.driftPerExtraEffect = std::clamp(json.value("driftPerExtraEffect", cfg.driftPerExtraEffect), 0.f, 2.f);
    cfg.zoneShrinkPerExtraEffect =
        std::clamp(json.value("zoneShrinkPerExtraEffect", cfg.zoneShrinkPerExtraEffect), 0.f, 0.3f);
    cfg.gustStrength = std::clamp(json.value("gustStrength", cfg.gustStrength), 0.f, 2.f);
    cfg.overheatLevel = std::clamp(json.value("overheatLevel", cfg.overheatLevel), 0.5f, 0.98f);
    cfg.overheatPenalty = std::clamp(json.value("overheatPenalty", cfg.overheatPenalty), 0.f, 5.f);
    cfg.boilOverSeconds = std::clamp(json.value("boilOverSeconds", cfg.boilOverSeconds), 0.f, 30.f);

    cfg.rhythmDurationSeconds = std::clamp(json.value("rhythmDurationSeconds", cfg.rhythmDurationSeconds), 6.f, 60.f);
    cfg.rhythmBpm = std::clamp(json.value("rhythmBpm", cfg.rhythmBpm), 60.f, 220.f);
    cfg.rhythmBpmPerExtraEffect = std::clamp(json.value("rhythmBpmPerExtraEffect", cfg.rhythmBpmPerExtraEffect), 0.f, 60.f);
    cfg.rhythmDensity = std::clamp(json.value("rhythmDensity", cfg.rhythmDensity), 0.1f, 1.f);
    cfg.rhythmDensityPerExtraEffect =
        std::clamp(json.value("rhythmDensityPerExtraEffect", cfg.rhythmDensityPerExtraEffect), 0.f, 0.3f);
    cfg.rhythmTravelSeconds = std::clamp(json.value("rhythmTravelSeconds", cfg.rhythmTravelSeconds), 0.6f, 3.f);
    cfg.rhythmPerfectMsAtSkill0 = std::clamp(json.value("rhythmPerfectMsAtSkill0", cfg.rhythmPerfectMsAtSkill0), 15.f, 200.f);
    cfg.rhythmPerfectMsAtSkill100 =
        std::clamp(json.value("rhythmPerfectMsAtSkill100", cfg.rhythmPerfectMsAtSkill100), 15.f, 200.f);
    cfg.rhythmGoodMultiplier = std::clamp(json.value("rhythmGoodMultiplier", cfg.rhythmGoodMultiplier), 1.2f, 5.f);
    cfg.rhythmStrayPenalty = std::clamp(json.value("rhythmStrayPenalty", cfg.rhythmStrayPenalty), 0.f, 3.f);
    cfg.rhythmMissLimit = std::clamp(json.value("rhythmMissLimit", cfg.rhythmMissLimit), 0, 100);

    cfg.mortarDurationSeconds = std::clamp(json.value("mortarDurationSeconds", cfg.mortarDurationSeconds), 6.f, 60.f);
    cfg.mortarLumpsBase = std::clamp(json.value("mortarLumpsBase", cfg.mortarLumpsBase), 3.f, 24.f);
    cfg.mortarLumpsPerExtraEffect = std::clamp(json.value("mortarLumpsPerExtraEffect", cfg.mortarLumpsPerExtraEffect), 0.f, 8.f);
    cfg.mortarMaxPasses = std::clamp(json.value("mortarMaxPasses", cfg.mortarMaxPasses), 1.f, 8.f);
    cfg.mortarPassesPerExtraEffect =
        std::clamp(json.value("mortarPassesPerExtraEffect", cfg.mortarPassesPerExtraEffect), 0.f, 3.f);
    cfg.mortarPestleRadiusAtSkill0 =
        std::clamp(json.value("mortarPestleRadiusAtSkill0", cfg.mortarPestleRadiusAtSkill0), 10.f, 70.f);
    cfg.mortarPestleRadiusAtSkill100 =
        std::clamp(json.value("mortarPestleRadiusAtSkill100", cfg.mortarPestleRadiusAtSkill100), 10.f, 70.f);
    cfg.mortarPassPxAtSkill0 = std::clamp(json.value("mortarPassPxAtSkill0", cfg.mortarPassPxAtSkill0), 30.f, 600.f);
    cfg.mortarPassPxAtSkill100 = std::clamp(json.value("mortarPassPxAtSkill100", cfg.mortarPassPxAtSkill100), 30.f, 600.f);
    cfg.mortarCircleBias = std::clamp(json.value("mortarCircleBias", cfg.mortarCircleBias), 0.f, 1.f);
    cfg.mortarSpeedCap = std::clamp(json.value("mortarSpeedCap", cfg.mortarSpeedCap), 200.f, 3000.f);
    cfg.mortarRimHazard = json.value("mortarRimHazard", cfg.mortarRimHazard);
    cfg.mortarRimHitLimit = std::clamp(json.value("mortarRimHitLimit", cfg.mortarRimHitLimit), 1, 30);
    cfg.mortarRimPenalty = std::clamp(json.value("mortarRimPenalty", cfg.mortarRimPenalty), 0.f, 0.3f);
    cfg.mortarPressure = json.value("mortarPressure", cfg.mortarPressure);
    cfg.mortarPressureMult = std::clamp(json.value("mortarPressureMult", cfg.mortarPressureMult), 1.f, 4.f);
    cfg.mortarHeatPerSecond = std::clamp(json.value("mortarHeatPerSecond", cfg.mortarHeatPerSecond), 0.05f, 2.f);
    cfg.mortarCoolPerSecond = std::clamp(json.value("mortarCoolPerSecond", cfg.mortarCoolPerSecond), 0.05f, 2.f);
    cfg.mortarLockoutSeconds = std::clamp(json.value("mortarLockoutSeconds", cfg.mortarLockoutSeconds), 0.f, 10.f);

    if (json.contains("tiers") && json["tiers"].is_array()) {
        std::vector<Tier> loaded;
        for (const auto& entry : json["tiers"]) {
            loaded.push_back({entry.value("name", std::string{"Success"}), entry.value("minScore", 0.f),
                              entry.value("multiplier", 1.f)});
        }
        if (loaded.empty()) {
            logger::warn("'tiers' in {} is empty, keeping defaults", kConfigPath);
        } else {
            std::ranges::sort(loaded, {}, &Tier::minScore);
            cfg.tiers = std::move(loaded);
        }
    }
    logger::info("Config loaded: {} tiers, duration {}s", cfg.tiers.size(), cfg.durationSeconds);
}

void Settings::Save() {
    nlohmann::json tiers = nlohmann::json::array();
    for (const auto& tier : cfg.tiers) {
        tiers.push_back({{"name", tier.name}, {"minScore", tier.minScore}, {"multiplier", tier.multiplier}});
    }

    const nlohmann::json json = {{"enabled", cfg.enabled},
                                 {"minigame", cfg.minigame == 1 ? "rhythm" : cfg.minigame == 2 ? "mortar" : "heat"},
                                 {"randomMinigame", cfg.randomMinigame},
                                 {"randomHeat", cfg.randomHeat},
                                 {"randomRhythm", cfg.randomRhythm},
                                 {"randomMortar", cfg.randomMortar},
                                 {"batchEnabled", cfg.batchEnabled},
                                 {"batchMax", cfg.batchMax},
                                 {"batchExperienceMult", cfg.batchExperienceMult},
                                 {"durationSeconds", cfg.durationSeconds},
                                 {"zoneWidthAtSkill0", cfg.zoneWidthAtSkill0},
                                 {"zoneWidthAtSkill100", cfg.zoneWidthAtSkill100},
                                 {"baseDrift", cfg.baseDrift},
                                 {"driftPerExtraEffect", cfg.driftPerExtraEffect},
                                 {"zoneShrinkPerExtraEffect", cfg.zoneShrinkPerExtraEffect},
                                 {"gustStrength", cfg.gustStrength},
                                 {"overheatLevel", cfg.overheatLevel},
                                 {"overheatPenalty", cfg.overheatPenalty},
                                 {"boilOverSeconds", cfg.boilOverSeconds},
                                 {"rhythmDurationSeconds", cfg.rhythmDurationSeconds},
                                 {"rhythmBpm", cfg.rhythmBpm},
                                 {"rhythmBpmPerExtraEffect", cfg.rhythmBpmPerExtraEffect},
                                 {"rhythmDensity", cfg.rhythmDensity},
                                 {"rhythmDensityPerExtraEffect", cfg.rhythmDensityPerExtraEffect},
                                 {"rhythmTravelSeconds", cfg.rhythmTravelSeconds},
                                 {"rhythmPerfectMsAtSkill0", cfg.rhythmPerfectMsAtSkill0},
                                 {"rhythmPerfectMsAtSkill100", cfg.rhythmPerfectMsAtSkill100},
                                 {"rhythmGoodMultiplier", cfg.rhythmGoodMultiplier},
                                 {"rhythmStrayPenalty", cfg.rhythmStrayPenalty},
                                 {"rhythmMissLimit", cfg.rhythmMissLimit},
                                 {"mortarDurationSeconds", cfg.mortarDurationSeconds},
                                 {"mortarLumpsBase", cfg.mortarLumpsBase},
                                 {"mortarLumpsPerExtraEffect", cfg.mortarLumpsPerExtraEffect},
                                 {"mortarMaxPasses", cfg.mortarMaxPasses},
                                 {"mortarPassesPerExtraEffect", cfg.mortarPassesPerExtraEffect},
                                 {"mortarPestleRadiusAtSkill0", cfg.mortarPestleRadiusAtSkill0},
                                 {"mortarPestleRadiusAtSkill100", cfg.mortarPestleRadiusAtSkill100},
                                 {"mortarPassPxAtSkill0", cfg.mortarPassPxAtSkill0},
                                 {"mortarPassPxAtSkill100", cfg.mortarPassPxAtSkill100},
                                 {"mortarCircleBias", cfg.mortarCircleBias},
                                 {"mortarSpeedCap", cfg.mortarSpeedCap},
                                 {"mortarRimHazard", cfg.mortarRimHazard},
                                 {"mortarRimHitLimit", cfg.mortarRimHitLimit},
                                 {"mortarRimPenalty", cfg.mortarRimPenalty},
                                 {"mortarPressure", cfg.mortarPressure},
                                 {"mortarPressureMult", cfg.mortarPressureMult},
                                 {"mortarHeatPerSecond", cfg.mortarHeatPerSecond},
                                 {"mortarCoolPerSecond", cfg.mortarCoolPerSecond},
                                 {"mortarLockoutSeconds", cfg.mortarLockoutSeconds},
                                 {"tiers", tiers}};

    std::ofstream file(kConfigPath);
    if (!file) {
        logger::error("Could not write {}", kConfigPath);
        return;
    }
    file << json.dump(2);
    logger::info("Config saved to {}", kConfigPath);
}

const Settings::Tier& Settings::TierForScore(float score) {
    const Tier* best = &cfg.tiers.front();
    for (const auto& tier : cfg.tiers) {
        if (score >= tier.minScore) best = &tier;
    }
    return *best;
}
