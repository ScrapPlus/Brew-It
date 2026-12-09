#include "Manager.h"

#include <atomic>
#include <chrono>
#include <climits>
#include <cmath>
#include <filesystem>
#include <memory>
#include <random>
#include <thread>
#include <nlohmann/json.hpp>

#include "Potion.h"
#include "MagelightUI_API.h"
#include "Settings.h"

namespace {
    enum Game : int { kHeat = 0, kRhythm = 1, kMortar = 2 };
    // Data/Magelight/BrewMinigame/views/<name>/index.html, one view per minigame
    constexpr std::array<const char*, 3> kViewNames{"BrewMinigame", "BrewRhythm", "BrewMortar"};

    enum class Ruin { None, BoiledOver, Spilled, Cracked };

    struct PendingBrew {
        RE::FormID potionID{0};
        std::int32_t count{0};
        std::vector<RE::FormID> ingredients;       // every ingredient the craft consumed (one of each per potion)
        std::vector<std::string> ingredientNames;  // the ones that shaped the potion, for the mortar
    };

    namespace ML = MAGELIGHT_API;
    const std::uint32_t kMinHost = ML::PackVersion(1, 5, 0);

    const ML::MagelightApi4* g_ml = nullptr;
    ML::ModId g_mod = 0;
    std::array<ML::ViewId, 3> g_views{};
    std::array<std::atomic<bool>, 3> g_failed{};  // the page failed to load
    std::atomic<bool> g_dead{false};              // the overlay disabled itself
    int g_active = kHeat;                  // the view used for the brew that is currently running
    std::optional<PendingBrew> g_pending;  // only touched on the game's main thread
    bool g_running = false;                // a minigame view is up for g_pending
    bool g_entered = false;                // UIModeEntered seen for this run

    // Batch brewing: a small page that asks how many potions to brew before the minigame starts.
    constexpr const char* kBatchViewName = "BrewBatch";
    ML::ViewId g_batchView = 0;
    std::atomic<bool> g_batchFailed{false};
    bool g_picking = false;  // the batch page holds the screen for g_pending

    int g_lastGame = -1;  // the last minigame played, so the random pick avoids repeats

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

    std::vector<RE::FormID> RecentIngredientIDs() {
        const auto now = std::chrono::steady_clock::now();
        std::vector<RE::FormID> ids;
        for (const auto& used : g_usedIngredients) {
            if (now - used.when > std::chrono::seconds(3)) continue;
            if (std::ranges::find(ids, used.id) == ids.end()) ids.push_back(used.id);
        }
        return ids;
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

    bool ViewUsable(int i);

    bool InRandomPool(int game) {
        const auto& cfg = Settings::cfg;
        return game == kHeat ? cfg.randomHeat : game == kRhythm ? cfg.randomRhythm : cfg.randomMortar;
    }

    // The minigame for the next brew: the chosen one, or (random mode) one of the enabled ones, avoiding
    // the last one played when there is a choice. -1 = none can run.
    int PickGame() {
        if (!Settings::cfg.randomMinigame) return ViewUsable(SelectedGame()) ? SelectedGame() : -1;
        std::vector<int> pool;
        for (int g = 0; g < 3; ++g) {
            if (InRandomPool(g) && ViewUsable(g)) pool.push_back(g);
        }
        if (pool.empty()) return ViewUsable(SelectedGame()) ? SelectedGame() : -1;  // nothing ticked: the chosen one
        if (pool.size() > 1) std::erase(pool, g_lastGame);
        static std::mt19937 rng{std::random_device{}()};
        return pool[std::uniform_int_distribution<std::size_t>(0, pool.size() - 1)(rng)];
    }

    bool AnyGameUsable() {
        for (int g = 0; g < 3; ++g) {
            if (ViewUsable(g)) return true;
        }
        return false;
    }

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

    bool ViewUsable(int i) {
        return g_ml && g_views[i] && !g_dead && !g_failed[i] && g_ml->IsViewValid(g_views[i]);
    }

    bool HasUiModeCancel() { return g_ml && g_ml->QueryCapability("uiModeCancel") == 1; }

    void HideActive() {
        if (!g_ml || !g_running) return;
        g_running = false;
        g_entered = false;
        if (HasUiModeCancel()) g_ml->CancelUIModeRequest(g_mod);
        g_ml->ReleaseUIMode(g_mod);
        g_ml->ShowView(g_views[g_active], false);
    }

    void StartMinigame() {
        if (!g_pending) return;
        const auto* potion = RE::TESForm::LookupByID<RE::AlchemyItem>(g_pending->potionID);
        const int game = PickGame();
        if (!potion || game < 0) {
            g_pending.reset();
            return;
        }

        g_active = game;
        g_lastGame = game;
        const auto& ingredientNames = g_pending->ingredientNames;
        const auto params = g_active == kRhythm   ? BuildRhythmParams(potion)
                            : g_active == kMortar ? BuildMortarParams(potion, ingredientNames)
                                                  : BuildHeatParams(potion);
        const auto view = g_views[g_active];

        std::uint32_t flags = ML::kUIModeFlagNoTextEntry;
        if (HasUiModeCancel()) flags |= ML::kUIModeFlagReclaim;  // a brew right after the last one keeps the mode
        g_ml->ShowView(view, true);
        if (g_ml->RequestUIMode(view, flags) != ML::Result::Ok) {
            // another mod's page holds the screen: the plain potion stays as crafted
            logger::warn("Could not start the brew minigame: UI mode is held by another view");
            g_ml->ShowView(view, false);
            g_pending.reset();
            return;
        }
        if (g_picking) {
            g_picking = false;
            g_ml->ShowView(g_batchView, false);  // UI mode switched in place from the batch page
        }
        g_running = true;
        g_entered = false;
        g_ml->RaiseView(view);
        const std::string script =
            "startBrew(" + params.dump(-1, ' ', true, nlohmann::json::error_handler_t::replace) + ")";
        g_ml->InvokeJS(view, script.c_str());
    }

    // ---- batch brewing

    // How many more potions the player can brew with the same ingredients (one of each per potion).
    int ExtraSetsAvailable(const PendingBrew& brew) {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || brew.ingredients.empty()) return 0;
        const auto counts = player->GetInventoryCounts([&](RE::TESBoundObject& obj) {
            return std::ranges::find(brew.ingredients, obj.GetFormID()) != brew.ingredients.end();
        });
        int sets = INT_MAX;
        for (const auto id : brew.ingredients) {
            int have = 0;
            for (const auto& [obj, n] : counts) {
                if (obj && obj->GetFormID() == id) have = n;
            }
            sets = std::min(sets, have);
        }
        return sets == INT_MAX ? 0 : std::max(0, sets);
    }

    // Largest batch (potions in total, the one already crafted included) the player can brew now.
    int BatchLimit(const PendingBrew& brew) {
        const int cap = std::clamp(Settings::cfg.batchMax, 1, 100);
        return std::clamp(1 + ExtraSetsAvailable(brew), 1, cap);
    }

    // Brews `extra` more of the pending potion: takes one of each ingredient per potion and adds the plain
    // potions. The minigame then decides the quality of the whole batch.
    void BrewExtra(int extra) {
        if (!g_pending || extra <= 0) return;
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* potion = RE::TESForm::LookupByID<RE::AlchemyItem>(g_pending->potionID);
        if (!player || !potion) return;
        extra = std::min(extra, ExtraSetsAvailable(*g_pending));
        if (extra <= 0) return;
        for (const auto id : g_pending->ingredients) {
            if (auto* ingredient = RE::TESForm::LookupByID<RE::IngredientItem>(id)) {
                player->RemoveItem(ingredient, extra, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
            }
        }
        player->AddObjectToContainer(potion, nullptr, extra, nullptr);
        g_pending->count += extra;
        if (const float mult = Settings::cfg.batchExperienceMult; mult > 0.f) {
            // vanilla grants Alchemy experience per crafted potion, scaled by its value; each extra potion
            // gives that experience times the multiplier
            const float perPotion = static_cast<float>(potion->GetGoldValue());
            player->AddSkillExperience(RE::ActorValue::kAlchemy, perPotion * mult * static_cast<float>(extra));
        }
        g_usedIngredients.clear();  // our own removals are not a new craft
        logger::info("Batch: brewed {} more {} ({} in total)", extra, potion->GetName(), g_pending->count);
    }

    // The batch page answered (or was left): brew the extras, then play the minigame for the whole batch.
    void OnBatchChosen(int total) {
        if (!g_picking || !g_pending) return;
        BrewExtra(std::clamp(total, 1, BatchLimit(*g_pending)) - 1);
        StartMinigame();  // switches UI mode in place from the batch page
        if (g_picking) {   // the minigame could not start: let go of the batch page too
            g_picking = false;
            if (HasUiModeCancel()) g_ml->CancelUIModeRequest(g_mod);
            g_ml->ReleaseUIMode(g_mod);
            g_ml->ShowView(g_batchView, false);
        }
    }

    void OnBatchChosenGameThread(void* user) {
        const auto total = static_cast<int>(reinterpret_cast<std::intptr_t>(user));
        OnBatchChosen(total);
    }

    // Batch page -> C++ (render/page thread): "<count>"
    void OnBatchJs(ML::ViewId, const char* data, void*) {
        int total = 1;
        try {
            total = std::stoi(data ? data : "1");
        } catch (...) {
        }
        total = std::clamp(total, 1, 100);
        if (g_ml) g_ml->PostGameTask(&OnBatchChosenGameThread, reinterpret_cast<void*>(static_cast<std::intptr_t>(total)));
    }

    bool BatchUsable() { return g_ml && g_batchView && !g_dead && !g_batchFailed && g_ml->IsViewValid(g_batchView); }

    // First step of a brew: ask for the batch size when more potions can be made, else go straight to the minigame.
    void BeginBrew() {
        if (!g_pending) return;
        const auto* potion = RE::TESForm::LookupByID<RE::AlchemyItem>(g_pending->potionID);
        const int limit = potion && Settings::cfg.batchEnabled && BatchUsable() ? BatchLimit(*g_pending) : 1;
        if (limit <= 1) {
            StartMinigame();
            return;
        }
        nlohmann::json names = nlohmann::json::array();
        for (const auto id : g_pending->ingredients) {
            if (const auto* ingredient = RE::TESForm::LookupByID<RE::IngredientItem>(id)) names.push_back(ingredient->GetName());
        }
        const nlohmann::json info{{"potionName", potion->GetName()}, {"ingredients", names}, {"max", limit},
                                  {"crafted", g_pending->count}};
        g_ml->ShowView(g_batchView, true);
        if (g_ml->RequestUIMode(g_batchView, ML::kUIModeFlagNoTextEntry) != ML::Result::Ok) {
            g_ml->ShowView(g_batchView, false);
            StartMinigame();  // will report the busy screen and keep the plain potion
            return;
        }
        g_picking = true;
        g_ml->RaiseView(g_batchView);
        const std::string script =
            "brewBatchOpen(" + info.dump(-1, ' ', true, nlohmann::json::error_handler_t::replace) + ")";
        g_ml->InvokeJS(g_batchView, script.c_str());
    }

    // The player left the minigame without finishing it (Esc, the host's toggle key, a load).
    // Nothing is lost: the plain potion they crafted stays.
    void CancelBrew() {
        if (!g_pending) return;
        g_pending.reset();
        if (g_picking) {
            g_picking = false;
            g_ml->ShowView(g_batchView, false);
        }
        HideActive();
        Notify("Brewing cancelled.");
    }

    void ApplyResult(float score, Ruin ruin) {
        if (!g_pending) return;
        const PendingBrew pending = *g_pending;
        g_pending.reset();
        HideActive();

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
            Notify(std::format("{}. The {} was ruined.", why, name));
            return;
        }

        if (std::abs(tier.multiplier - 1.f) < 0.001f) {
            // 1.0x is the normal potion: nothing to replace
            Notify(std::format("{} brew! {}", tier.name, name));
            return;
        }

        auto* boosted = Potion::GetBoosted(potion, tier);
        if (!boosted) return;  // keep the plain potion if the upgraded form could not be created

        player->RemoveItem(potion, pending.count, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        player->AddObjectToContainer(boosted, nullptr, pending.count, nullptr);
        Notify(std::format("{} brew! {} x{:.2f} potency", tier.name, name, tier.multiplier));
    }

    struct BrewResult {
        ML::ViewId view;
        float score;
        Ruin ruin;
    };

    void OnBrewFinishedGameThread(void* user) {
        std::unique_ptr<BrewResult> r(static_cast<BrewResult*>(user));
        if (!g_running || !g_pending || r->view != g_views[g_active]) return;  // late or stray message
        ApplyResult(r->score, r->ruin);
    }

    // Magelight's render/page thread: parse a copy, then hand it to the game thread.
    // {"score": 0.0 - 1.0, "boiledOver"?: bool, "spilled"?: bool, "cracked"?: bool}
    void OnBrewFinished(ML::ViewId view, const char* data, void*) {
        auto r = std::make_unique<BrewResult>(BrewResult{view, 0.f, Ruin::None});
        const auto json = nlohmann::json::parse(data ? data : "", nullptr, false);
        if (json.is_object()) {
            const auto s = json.value("score", 0.0);
            r->score = std::isfinite(s) ? std::clamp(static_cast<float>(s), 0.f, 1.f) : 0.f;
            if (json.value("boiledOver", false)) r->ruin = Ruin::BoiledOver;
            else if (json.value("spilled", false)) r->ruin = Ruin::Spilled;
            else if (json.value("cracked", false)) r->ruin = Ruin::Cracked;
        } else {
            logger::warn("brewFinished sent unreadable data, treating the brew as failed");
        }
        if (g_ml && g_ml->PostGameTask(&OnBrewFinishedGameThread, r.get()) == ML::Result::Ok) r.release();
    }

    // Magelight events, on the game thread
    void OnEvent(const ML::EventData* ev, void*) {
        if (!ev) return;
        if (ev->type == ML::Event::RenderDead) {
            g_dead = true;
            logger::error("Magelight disabled its overlay: the brewing minigame is off for this session");
            CancelBrew();
            return;
        }
        if (g_batchView && ev->view == g_batchView) {
            switch (ev->type) {
                case ML::Event::ViewLoadFailed:
                    g_batchFailed = true;
                    logger::error("The batch page failed to load: {}", ev->detail ? ev->detail : "");
                    if (g_picking) {
                        g_picking = false;
                        g_ml->ShowView(g_batchView, false);
                        StartMinigame();
                    }
                    break;
                case ML::Event::UIModeExited:
                case ML::Event::UIModeRefused:
                    // Esc on the batch page: brew just the one potion already made
                    if (g_picking && g_pending) {
                        g_picking = false;
                        g_ml->ShowView(g_batchView, false);
                        StartMinigame();
                    }
                    break;
                default:
                    break;
            }
            return;
        }
        int index = -1;
        for (int i = 0; i < 3; ++i) {
            if (g_views[i] && ev->view == g_views[i]) index = i;
        }
        if (index < 0) return;
        switch (ev->type) {
            case ML::Event::ViewDomReady:
                logger::info("View {} ready", kViewNames[index]);
                break;
            case ML::Event::ViewLoadFailed:
                g_failed[index] = true;
                logger::error("A minigame page failed to load: {}", ev->detail ? ev->detail : "");
                if (g_running && index == g_active) CancelBrew();
                break;
            case ML::Event::UIModeEntered:
                if (g_running && index == g_active) g_entered = true;
                break;
            case ML::Event::UIModeExited:
                if (g_running && g_entered && index == g_active) CancelBrew();
                g_entered = false;
                break;
            case ML::Event::UIModeRefused:
                if (g_running && index == g_active) {
                    logger::warn("Could not start the brew minigame: UI mode is held by another view");
                    g_running = false;
                    g_ml->ShowView(g_views[index], false);
                    g_pending.reset();
                }
                break;
            default:
                break;
        }
    }

    void OnLog(int level, const char* msg, void*) {
        if (!msg) return;
        if (level >= 2) logger::error("[Magelight] {}", msg);
        else if (level == 1) logger::warn("[Magelight] {}", msg);
        else logger::info("[Magelight] {}", msg);
    }

    std::string PagePath(const char* name) {
        wchar_t buf[MAX_PATH]{};
        GetModuleFileNameW(nullptr, buf, MAX_PATH);
        const auto p = std::filesystem::path(buf).parent_path() / L"Data" / L"Magelight" / L"BrewMinigame" / L"views" /
                       std::filesystem::path(name) / L"index.html";
        const auto u = p.u8string();
        return std::string(reinterpret_cast<const char*>(u.data()), u.size());
    }
}

bool Manager::Init() {
    const auto* api = ML::RequestApi4();
    if (!api || api->hostVersionNumber < kMinHost) {
        logger::error("Magelight UI 1.5.0 or newer is not installed or its API could not be initialised");
        return false;
    }
    ML::ModDesc md{};
    md.size = sizeof(md);
    md.modId = "BrewMinigame";
    md.displayName = "Brew It";
    md.modVersion = ML::PackVersion(1, 2, 0);
    md.minHostVersion = kMinHost;
    md.callbackThread = ML::CallbackThread::GameThread;
    md.onEvent = &OnEvent;
    md.onLog = &OnLog;
    if (api->RegisterMod(&md, &g_mod) != ML::Result::Ok) {
        logger::error("Magelight UI 1.5.0 or newer is not installed or its API could not be initialised");
        return false;
    }
    g_ml = api;

    // All three minigames are created hidden so the mode can be switched from the settings at any time.
    bool any = false;
    for (std::size_t i = 0; i < g_views.size(); ++i) {
        const auto page = PagePath(kViewNames[i]);
        ML::ViewDesc vd{};
        vd.size = sizeof(vd);
        vd.name = kViewNames[i];
        vd.htmlPath = page.c_str();
        vd.anchor = ML::Anchor::TopLeft;
        vd.fullscreen = true;
        vd.clickThrough = false;
        vd.startVisible = false;
        vd.layer = ML::Layer::System;
        ML::ViewId view = 0;
        if (g_ml->CreateViewEx(g_mod, &vd, &view) != ML::Result::Ok || !view) {
            logger::error("View {} refused: {}", kViewNames[i],
                          g_ml->GetLastErrorMessage ? g_ml->GetLastErrorMessage(g_mod) : "");
            continue;
        }
        g_views[i] = view;
        g_ml->RegisterJSListenerEx(view, "brewFinished", &OnBrewFinished, nullptr);
        logger::info("View {} created", kViewNames[i]);
        any = true;
    }

    {
        const auto page = PagePath(kBatchViewName);
        ML::ViewDesc vd{};
        vd.size = sizeof(vd);
        vd.name = kBatchViewName;
        vd.htmlPath = page.c_str();
        vd.anchor = ML::Anchor::TopLeft;
        vd.fullscreen = true;
        vd.clickThrough = false;
        vd.startVisible = false;
        vd.layer = ML::Layer::System;
        if (g_ml->CreateViewEx(g_mod, &vd, &g_batchView) != ML::Result::Ok || !g_batchView) {
            g_batchView = 0;
            logger::warn("Batch page refused: {} (batch brewing is off)", g_ml->GetLastErrorMessage ? g_ml->GetLastErrorMessage(g_mod) : "");
        } else {
            g_ml->RegisterJSListenerEx(g_batchView, "brewBatchChoose", &OnBatchJs, nullptr);
            logger::info("View {} created", kBatchViewName);
        }
    }
    return any;
}

void Manager::NoteIngredientUsed(const RE::IngredientItem* ingredient) {
    if (!ingredient) return;
    const auto now = std::chrono::steady_clock::now();
    std::erase_if(g_usedIngredients, [&](const UsedIngredient& used) { return now - used.when > std::chrono::seconds(3); });
    g_usedIngredients.push_back({ingredient->GetFormID(), ingredient->GetName(), now});
}

void Manager::ClearUsedIngredients() { g_usedIngredients.clear(); }

void Manager::OnPotionCrafted(RE::AlchemyItem* potion, std::int32_t count) {
    if (!Settings::cfg.enabled || !AnyGameUsable() || g_pending || !potion) return;

    g_pending = PendingBrew{potion->GetFormID(), count};
    // The game can add the potion before it removes the ingredients, so the used ingredients are read a
    // moment later (game thread), once their removal events have come in.
    std::thread([] {
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        SKSE::GetTaskInterface()->AddTask([] {
            if (!g_pending) return;
            const auto* crafted = RE::TESForm::LookupByID<RE::AlchemyItem>(g_pending->potionID);
            g_pending->ingredients = RecentIngredientIDs();
            g_pending->ingredientNames = TakeUsedIngredientNames(crafted);  // clears the list
            logger::info("Crafted {}: {} ingredient(s) seen, batch limit {}", crafted ? crafted->GetName() : "?",
                         g_pending->ingredients.size(), BatchLimit(*g_pending));
            BeginBrew();
        });
    }).detach();
}
