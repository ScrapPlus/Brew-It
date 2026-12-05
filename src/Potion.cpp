#include "Potion.h"

#include <cmath>
#include <map>
#include <unordered_set>

namespace {
    using Key = std::pair<RE::FormID, std::string>;
    std::map<Key, RE::AlchemyItem*> g_cache;
    std::unordered_set<RE::FormID> g_boostedIDs;

    // Deep-copies the effects from `src` into `dst` (which must be empty). Effects are allocated with the game's heap
    // (RE::Effect overloads operator new), so the game can free them when the form is destroyed.
    void CloneEffects(const RE::AlchemyItem* src, RE::AlchemyItem* dst) {
        dst->effects.clear();
        for (const auto* effect : src->effects) {
            if (!effect || !effect->baseEffect) continue;
            auto* copy = new RE::Effect();
            copy->effectItem = effect->effectItem;
            copy->baseEffect = effect->baseEffect;
            copy->cost = effect->cost;
            dst->effects.push_back(copy);
        }
    }

    // The game prices an effect roughly as (magnitude x duration)^1.1, so a stronger potion is worth multiplier^1.1 times more.
    float ValueFactor(float multiplier) { return std::pow(multiplier, 1.1f); }

    void ScaleEffects(RE::AlchemyItem* potion, float multiplier) {
        using Flag = RE::EffectSetting::EffectSettingData::Flag;
        for (auto* effect : potion->effects) {
            if (!effect || !effect->baseEffect) continue;
            const auto flags = effect->baseEffect->data.flags;
            if (!flags.any(Flag::kNoMagnitude)) {
                effect->effectItem.magnitude *= multiplier;
                effect->cost *= ValueFactor(multiplier);
            } else if (!flags.any(Flag::kNoDuration)) {
                // effects such as Invisibility have no magnitude, so a stronger brew lasts longer instead
                effect->effectItem.duration =
                    static_cast<std::uint32_t>(std::lround(effect->effectItem.duration * multiplier));
                effect->cost *= ValueFactor(multiplier);
            }
        }
    }
}

bool Potion::IsBoosted(RE::FormID id) { return g_boostedIDs.contains(id); }

void Potion::ClearCache() {
    g_cache.clear();
    g_boostedIDs.clear();
}

RE::AlchemyItem* Potion::GetBoosted(RE::AlchemyItem* original, const Settings::Tier& tier) {
    if (!original) return nullptr;

    const Key key{original->GetFormID(), tier.name};
    if (const auto it = g_cache.find(key); it != g_cache.end()) return it->second;

    auto* factory = RE::IFormFactory::GetConcreteFormFactoryByType<RE::AlchemyItem>();
    auto* boosted = factory ? factory->Create() : nullptr;
    if (!boosted) {
        logger::error("Could not create a potion form for {:08X}", original->GetFormID());
        return nullptr;
    }

    // CopyMagicItemData only copies the ENIT chunk (AlchemyItem::data); it does NOT copy the effect list. Without this
    // the new potion has zero effects, and anything that reads effects[0] (TrueHUD recent loot picking an icon, item
    // cards, ...) dereferences a null array and crashes the game.
    boosted->CopyMagicItemData(original);
    CloneEffects(original, boosted);
    if (boosted->effects.empty()) {
        logger::error("Potion {:08X} has no usable effects, keeping the plain potion", original->GetFormID());
        return nullptr;
    }

    // The game fills these in when it crafts a potion, and UI mods read them. A freshly created form has them empty.
    boosted->hostileCount = original->hostileCount;
    boosted->avEffectSetting = original->avEffectSetting;
    boosted->data = original->data;
    boosted->weight = original->weight;
    boosted->fullName = std::format("{} ({})", original->GetName(), tier.name);
    boosted->pickupSound = original->pickupSound;
    boosted->putdownSound = original->putdownSound;
    if (const auto* model = original->GetModel()) boosted->SetModel(model);
    original->ForEachKeyword([&](RE::BGSKeyword* keyword) {
        if (keyword) boosted->AddKeyword(keyword);
        return RE::BSContainer::ForEachResult::kContinue;
    });

    ScaleEffects(boosted, tier.multiplier);

    // Sell value: the vanilla price is worked out from the effect list, but crafted potions can carry a fixed value, so set
    // one explicitly. It starts from what the plain potion is worth and grows with the boost.
    const auto baseValue = std::max(1, original->GetGoldValue());
    boosted->data.costOverride = std::max(1, static_cast<std::int32_t>(std::lround(baseValue * ValueFactor(tier.multiplier))));
    boosted->data.flags.set(RE::AlchemyItem::AlchemyFlag::kCostOverride);

    if (!boosted->avEffectSetting) {
        for (auto* effect : boosted->effects) {
            if (effect && effect->baseEffect) {
                boosted->avEffectSetting = effect->baseEffect;
                break;
            }
        }
    }

    g_cache.emplace(key, boosted);
    g_boostedIDs.insert(boosted->GetFormID());
    return boosted;
}
