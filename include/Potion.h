#pragma once
#include "Settings.h"

namespace Potion {
    // True for potion forms this plugin created, so the craft listener can ignore them.
    bool IsBoosted(RE::FormID id);

    // Returns a potion with the same effects as `original` but scaled by the tier's multiplier.
    // Variants are cached per (original, tier). Returns nullptr if the form could not be created.
    RE::AlchemyItem* GetBoosted(RE::AlchemyItem* original, const Settings::Tier& tier);

    void ClearCache();
}
