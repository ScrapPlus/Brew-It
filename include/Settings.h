#pragma once

namespace Settings {
    struct Tier {
        std::string name;
        float minScore{0.f};    // 0..1, share of the brew that counts as good heat control
        float multiplier{1.f};  // potency multiplier; <= 0 means the brew failed
    };

    inline std::vector<Tier> DefaultTiers() {
        return {
            {"Failed", 0.00f, 0.00f},   {"Success", 0.35f, 1.00f}, {"Great", 0.55f, 1.25f},
            {"Excellent", 0.75f, 1.50f}, {"Perfect", 0.90f, 1.75f},
        };
    }

    struct Values {
        bool enabled = true;
        int minigame = 0;  // 0 = heat control, 1 = stirring rhythm, 2 = mortar grinding

        // random minigame: each brew picks one of the ticked minigames (never the same twice in a row when it can)
        bool randomMinigame = true;
        bool randomHeat = true;
        bool randomRhythm = true;
        bool randomMortar = true;

        // batch brewing: after a craft, choose how many of the same potion to brew from the ingredients you have.
        // One minigame decides the quality of the whole batch.
        bool batchEnabled = true;
        int batchMax = 25;            // most potions in one batch (1 = off), up to 100
        float batchExperienceMult = 1.f;  // Alchemy experience for each extra potion, x the experience of one crafted potion (0 = none)

        // heat control
        float durationSeconds = 14.f;

        // difficulty
        float zoneWidthAtSkill0 = 0.12f;    // sweet-spot size (fraction of the gauge) at Alchemy 0
        float zoneWidthAtSkill100 = 0.30f;  // sweet-spot size at Alchemy 100
        float baseDrift = 1.15f;            // how fast the sweet spot wanders
        float driftPerExtraEffect = 0.20f;  // extra drift speed for every effect beyond the first
        float zoneShrinkPerExtraEffect = 0.08f;
        float gustStrength = 0.5f;          // random heat kicks, 0 = none

        // overheating
        float overheatLevel = 0.85f;        // heat above this is "too hot"
        float overheatPenalty = 1.0f;       // seconds of progress lost per second spent too hot
        float boilOverSeconds = 3.0f;       // total seconds too hot before the brew boils over, 0 = never

        // stirring rhythm
        float rhythmDurationSeconds = 16.f;
        float rhythmBpm = 96.f;
        float rhythmBpmPerExtraEffect = 10.f;
        float rhythmDensity = 0.55f;                 // chance of a note on each half-beat
        float rhythmDensityPerExtraEffect = 0.04f;
        float rhythmTravelSeconds = 1.5f;            // how long a note takes to fall; lower is harder
        float rhythmPerfectMsAtSkill0 = 55.f;        // "Perfect" timing window (+/- ms) at Alchemy 0
        float rhythmPerfectMsAtSkill100 = 85.f;
        float rhythmGoodMultiplier = 2.8f;           // "Good" window = Perfect window x this
        float rhythmStrayPenalty = 0.35f;            // notes worth of quality lost per stray key press
        int rhythmMissLimit = 18;                    // missed notes + stray presses before the brew spills, 0 = never

        // mortar grinding
        float mortarDurationSeconds = 14.f;
        float mortarLumpsBase = 12.f;
        float mortarLumpsPerExtraEffect = 4.f;
        float mortarMaxPasses = 4.f;                 // toughest lump needs about this many passes
        float mortarPassesPerExtraEffect = 0.75f;
        float mortarPestleRadiusAtSkill0 = 18.f;     // pestle size in pixels, bigger covers more lumps at once
        float mortarPestleRadiusAtSkill100 = 28.f;
        float mortarPassPxAtSkill0 = 230.f;          // pixels of circling over a lump that count as one pass
        float mortarPassPxAtSkill100 = 170.f;
        float mortarCircleBias = 0.9f;               // 0 = any movement grinds, 1 = only circling grinds
        float mortarSpeedCap = 750.f;                // pixels per second beyond which extra speed adds nothing

        // mortar add-ons (both on by default)
        bool mortarRimHazard = true;                 // pushing the pestle into the rim counts as a hit
        int mortarRimHitLimit = 6;                   // rim hits before the mortar cracks and the brew is lost
        float mortarRimPenalty = 0.04f;              // share of the mixture lost per rim hit
        bool mortarPressure = true;                  // hold the left mouse button to grind harder
        float mortarPressureMult = 2.f;              // grinding speed while pressing
        float mortarHeatPerSecond = 0.35f;           // heat gained per second of pressing
        float mortarCoolPerSecond = 0.25f;           // heat lost per second of not pressing
        float mortarLockoutSeconds = 2.5f;           // pressing is disabled this long after overheating

        std::vector<Tier> tiers = DefaultTiers();  // sorted by minScore, first entry is the failure tier
    };

    inline Values cfg;

    void Load();
    void Save();
    void ResetToDefaults();
    const Tier& TierForScore(float score);
}
