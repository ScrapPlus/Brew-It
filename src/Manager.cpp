#include "Manager.h"

#include <chrono>
#include <nlohmann/json.hpp>

#include "Potion.h"
#include "PrismaUI_API.h"
#include "Settings.h"

namespace {
    enum Game : int { kHeat = 0, kRhythm = 1, kMortar = 2 };
    constexpr std::array<const char*, 3> kViewPaths{"BrewMinigame/index.html", "BrewRhythm/index.html",
                                                    "BrewMortar/index.html"};

    enum class Ruin { None, BoiledOver, Spilled, Cracked };

    struct PendingBrew {
        RE::FormID potionID{0};
        std::int32_t count{0};
    };

    PRISMA_UI_API::IVPrismaUI1* g_prisma = nullptr;
    std::array<PrismaView, 3> g_views{};
    std::array<bool, 3> g_ready{};
    int g_active = kHeat;                  // the view used for the brew that is currently running
    std::optional<PendingBrew> g_pending;  // only touched on the game's main thread

    struct UsedIngredient {
        RE::FormID id{0};
        std::string name;
        std::chrono::steady_clock::time_point when;
    };
    std::vector<UsedIngredient> g_usedIngredients;  // ingredients consumed by the craft in progress

    // An ingredient only counts as part of the brew if one of its effects ended up in the potion. Ingredients that were
    // in the cauldron but contributed nothing (or stale entries from an earlier craft) are not shown in the minigame.
    bool ContributesTo(const RE::IngredientItem* ingredient, const RE::AlchemyItem* potion) {
        for (const auto* ingredientEffect : ingredient->effects) {
            if (!ingredientEffect || !ingredientEffect->baseEffect) continue;
            for (const auto* potionEffect : potion->effects) {
                if (potionEffect && potionEffect->baseEffect == ingredientEffect->baseEffect) return true;
            }
        }
        return false;
    }

    // Names of the ingredients consumed in the last few seconds that actually shaped `potion` (at most 4), then forgets all.
    std::vector<std::string> TakeUsedIngredientNames(const RE::AlchemyItem* potion) {
        const auto now = std::chrono::steady_clock::now();
        std::vector<std::string> names;
        std::vector<RE::FormID> seen;
        for (const auto& used : g_usedIngredients) {
            if (now - used.when > std::chrono::seconds(3)) continue;
            if (std::ranges::find(seen, used.id) != seen.end()) continue;
            seen.push_back(used.id);
            const auto* ingredient = RE::TESForm::LookupByID<RE::IngredientItem>(used.id);
            if (!ingredient || !potion || !ContributesTo(ingredient, potion)) continue;
            names.push_back(used.name);
            if (names.size() >= 4) break;
        }
        g_usedIngredients.clear();
        return names;
    }

    // Shows a message in the top-left corner by calling Papyrus Debug.Notification (works on every CommonLibSSE-NG version).
    void Notify(const std::string& text) {
        logger::info("{}", text);
        auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        if (!vm) return;
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
        vm->DispatchStaticCall("Debug", "Notification", RE::MakeFunctionArguments(std::string(text)), callback);
    }

    int SelectedGame() { return std::clamp(Settings::cfg.minigame, 0, 2); }

    nlohmann::json TiersJson() {
        nlohmann::json tiers = nlohmann::json::array();
        for (const auto& tier : Settings::cfg.tiers) {
            tiers.push_back({{"name", tier.name}, {"minScore", tier.minScore}, {"multiplier", tier.multiplier}});
        }
        return tiers;
    }

    float AlchemySkill01() {
        auto* player = RE::PlayerCharacter::GetSingleton();
        const float skill = player->AsActorValueOwner()->GetActorValue(RE::ActorValue::kAlchemy);
        return std::clamp(skill / 100.f, 0.f, 1.f);
    }

    nlohmann::json BuildHeatParams(const RE::AlchemyItem* potion) {
        const auto& cfg = Settings::cfg;
        const auto extraEffects = static_cast<float>(std::max(0, static_cast<int>(potion->effects.size()) - 1));

        // Higher Alchemy = wider sweet spot; more effects = a narrower sweet spot that wanders faster.
        const float baseWidth = std::lerp(cfg.zoneWidthAtSkill0, cfg.zoneWidthAtSkill100, AlchemySkill01());
        const float zoneWidth = std::max(0.07f, baseWidth * (1.f - cfg.zoneShrinkPerExtraEffect * extraEffects));
        const float driftSpeed = cfg.baseDrift + cfg.driftPerExtraEffect * extraEffects;

        return {{"potionName", potion->GetName()},
                {"zoneWidth", zoneWidth},
                {"driftSpeed", driftSpeed},
                {"duration", cfg.durationSeconds},
                {"gust", cfg.gustStrength},
                {"overheatLevel", cfg.overheatLevel},
                {"overheatPenalty", cfg.overheatPenalty},
                {"boilOver", cfg.boilOverSeconds},
                {"tiers", TiersJson()}};
    }

    nlohmann::json BuildRhythmParams(const RE::AlchemyItem* potion) {
        const auto& cfg = Settings::cfg;
        const auto extraEffects = static_cast<float>(std::max(0, static_cast<int>(potion->effects.size()) - 1));

        // Higher Alchemy = more forgiving timing; more effects = faster tempo and more notes.
        const float perfectMs = std::lerp(cfg.rhythmPerfectMsAtSkill0, cfg.rhythmPerfectMsAtSkill100, AlchemySkill01());
        const float bpm = cfg.rhythmBpm + cfg.rhythmBpmPerExtraEffect * extraEffects;
        const float density = std::clamp(cfg.rhythmDensity + cfg.rhythmDensityPerExtraEffect * extraEffects, 0.1f, 0.95f);

        return {{"potionName", potion->GetName()},
                {"bpm", bpm},
                {"density", density},
                {"travel", cfg.rhythmTravelSeconds},
                {"duration", cfg.rhythmDurationSeconds},
                {"perfectMs", perfectMs},
                {"goodMs", perfectMs * cfg.rhythmGoodMultiplier},
                {"strayPenalty", cfg.rhythmStrayPenalty},
                {"missLimit", cfg.rhythmMissLimit},
                {"tiers", TiersJson()}};
    }

    nlohmann::json BuildMortarParams(const RE::AlchemyItem* potion, const std::vector<std::string>& ingredientNames) {
        const auto& cfg = Settings::cfg;
        const int effects = static_cast<int>(potion->effects.size());
        const auto extraEffects = static_cast<float>(std::max(0, effects - 1));
        const float skillT = AlchemySkill01();

        // Higher Alchemy = bigger pestle and fewer passes per lump; more effects = more and tougher lumps.
        const float lumps = std::clamp(cfg.mortarLumpsBase + cfg.mortarLumpsPerExtraEffect * extraEffects, 3.f, 24.f);
        const float maxPasses = cfg.mortarMaxPasses + cfg.mortarPassesPerExtraEffect * extraEffects;

        return {{"potionName", potion->GetName()},
                {"duration", cfg.mortarDurationSeconds},
                {"lumps", lumps},
                {"maxPasses", maxPasses},
                {"ingredients", std::clamp(effects, 1, 4)},
                {"ingredientNames", ingredientNames},
                {"pestleR", std::lerp(cfg.mortarPestleRadiusAtSkill0, cfg.mortarPestleRadiusAtSkill100, skillT)},
                {"passPx", std::lerp(cfg.mortarPassPxAtSkill0, cfg.mortarPassPxAtSkill100, skillT)},
                {"circleBias", cfg.mortarCircleBias},
                {"speedCap", cfg.mortarSpeedCap},
                {"rimHazard", cfg.mortarRimHazard},
                {"rimLimit", cfg.mortarRimHitLimit},
                {"rimPenalty", cfg.mortarRimPenalty},
                {"pressure", cfg.mortarPressure},
                {"pressureMult", cfg.mortarPressureMult},
                {"heatUp", cfg.mortarHeatPerSecond},
                {"heatDown", cfg.mortarCoolPerSecond},
                {"lockout", cfg.mortarLockoutSeconds},
                {"tiers", TiersJson()}};
    }

    void StartMinigame() {
        if (!g_pending) return;
        const auto* potion = RE::TESForm::LookupByID<RE::AlchemyItem>(g_pending->potionID);
        if (!potion) {
            g_pending.reset();
            return;
        }

        g_active = SelectedGame();
        const auto ingredientNames = TakeUsedIngredientNames(potion);
        const auto params = g_active == kRhythm   ? BuildRhythmParams(potion)
                            : g_active == kMortar ? BuildMortarParams(potion, ingredientNames)
                                                  : BuildHeatParams(potion);
        const std::string script = "startBrew(" + params.dump() + ")";
        g_prisma->Show(g_views[g_active]);
        g_prisma->Focus(g_views[g_active]);
        g_prisma->Invoke(g_views[g_active], script.c_str());
    }

    void ApplyResult(float score, Ruin ruin) {
        if (!g_pending) return;
        const PendingBrew pending = *g_pending;
        g_pending.reset();

        g_prisma->Unfocus(g_views[g_active]);
        g_prisma->Hide(g_views[g_active]);

        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* potion = RE::TESForm::LookupByID<RE::AlchemyItem>(pending.potionID);
        if (!player || !potion) return;

        const auto& tier = Settings::TierForScore(score);
        const std::string name = potion->GetName();
        logger::info("Brew of {} finished: score {:.2f}, tier {}", name, score, tier.name);

        if (ruin != Ruin::None || tier.multiplier <= 0.f) {
            player->RemoveItem(potion, pending.count, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
            const char* why = ruin == Ruin::BoiledOver ? "The brew boiled over"
                              : ruin == Ruin::Spilled  ? "The brew was spilled"
                              : ruin == Ruin::Cracked  ? "The mortar cracked"
                                                       : "The brew failed";
            Notify(std::format("{}. The {} was ruined.", why, name).c_str());
            return;
        }

        if (std::abs(tier.multiplier - 1.f) < 0.001f) {
            // 1.0x is the normal potion: nothing to replace
            Notify(std::format("{} brew! {}", tier.name, name).c_str());
            return;
        }

        auto* boosted = Potion::GetBoosted(potion, tier);
        if (!boosted) return;  // keep the plain potion if the upgraded form could not be created

        player->RemoveItem(potion, pending.count, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        player->AddObjectToContainer(boosted, nullptr, pending.count, nullptr);
        Notify(std::format("{} brew! {} x{:.2f} potency", tier.name, name, tier.multiplier).c_str());
    }

    // Runs when a web view reports the finished brew: {"score": 0.0 - 1.0, "boiledOver"?: bool, "spilled"?: bool}
    void OnBrewFinished(const char* data) {
        float score = 0.f;
        Ruin ruin = Ruin::None;
        const auto json = nlohmann::json::parse(data ? data : "", nullptr, false);
        if (json.is_object()) {
            score = std::clamp(json.value("score", 0.f), 0.f, 1.f);
            if (json.value("boiledOver", false)) ruin = Ruin::BoiledOver;
            else if (json.value("spilled", false)) ruin = Ruin::Spilled;
            else if (json.value("cracked", false)) ruin = Ruin::Cracked;
        } else {
            logger::warn("brewFinished sent unreadable data, treating the brew as failed");
        }

        SKSE::GetTaskInterface()->AddTask([score, ruin] { ApplyResult(score, ruin); });
    }

    void OnDomReady(PrismaView view) {
        g_prisma->Hide(view);
        for (std::size_t i = 0; i < g_views.size(); ++i) {
            if (g_views[i] == view) {
                g_ready[i] = true;
                logger::info("View {} ready", kViewPaths[i]);
            }
        }
    }
}

bool Manager::Init() {
    g_prisma = static_cast<PRISMA_UI_API::IVPrismaUI1*>(
        PRISMA_UI_API::RequestPluginAPI(PRISMA_UI_API::InterfaceVersion::V1));
    if (!g_prisma) {
        logger::error("Prisma UI is not installed or its API could not be initialised");
        return false;
    }

    // Both minigames are loaded hidden so the mode can be switched from the settings page at any time.
    for (std::size_t i = 0; i < g_views.size(); ++i) {
        g_views[i] = g_prisma->CreateView(kViewPaths[i], OnDomReady);
        g_prisma->RegisterJSListener(g_views[i], "brewFinished", OnBrewFinished);
    }
    return true;
}

void Manager::NoteIngredientUsed(const RE::IngredientItem* ingredient) {
    if (!ingredient) return;
    const auto now = std::chrono::steady_clock::now();
    std::erase_if(g_usedIngredients, [&](const UsedIngredient& used) { return now - used.when > std::chrono::seconds(3); });
    g_usedIngredients.push_back({ingredient->GetFormID(), ingredient->GetName(), now});
}

void Manager::ClearUsedIngredients() { g_usedIngredients.clear(); }

void Manager::OnPotionCrafted(RE::AlchemyItem* potion, std::int32_t count) {
    if (!Settings::cfg.enabled || !g_ready[SelectedGame()] || g_pending || !potion) return;

    g_pending = PendingBrew{potion->GetFormID(), count};
    SKSE::GetTaskInterface()->AddTask([] { StartMinigame(); });
}
