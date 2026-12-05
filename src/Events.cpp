#include "Events.h"

#include "Manager.h"
#include "Potion.h"

namespace {
    constexpr RE::FormID kPlayerRefID = 0x14;
    constexpr RE::FormID kDynamicFormMin = 0xFF000000;

    class CraftSink final : public RE::BSTEventSink<RE::TESContainerChangedEvent> {
    public:
        static CraftSink* GetSingleton() {
            static CraftSink instance;
            return &instance;
        }

        RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* event,
                                              RE::BSTEventSource<RE::TESContainerChangedEvent>*) override {
            using Control = RE::BSEventNotifyControl;
            if (!event) return Control::kContinue;

            auto* ui = RE::UI::GetSingleton();
            if (!ui || !ui->IsMenuOpen(RE::CraftingMenu::MENU_NAME)) return Control::kContinue;

            // ingredients leaving the player's inventory for good are the ones the craft consumed
            if (event->oldContainer == kPlayerRefID && event->newContainer == 0) {
                if (const auto* ingredient = RE::TESForm::LookupByID<RE::IngredientItem>(event->baseObj)) {
                    Manager::NoteIngredientUsed(ingredient);
                }
                return Control::kContinue;
            }

            if (event->newContainer != kPlayerRefID || event->oldContainer != 0) return Control::kContinue;

            auto* potion = RE::TESForm::LookupByID<RE::AlchemyItem>(event->baseObj);
            if (!potion || potion->GetFormID() < kDynamicFormMin || Potion::IsBoosted(potion->GetFormID())) {
                return Control::kContinue;
            }

            Manager::OnPotionCrafted(potion, event->itemCount);
            return Control::kContinue;
        }
    };

    // Starts every crafting session with a clean list of used ingredients.
    class MenuSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent> {
    public:
        static MenuSink* GetSingleton() {
            static MenuSink instance;
            return &instance;
        }

        RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* event,
                                              RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override {
            if (event && event->menuName == RE::CraftingMenu::MENU_NAME) Manager::ClearUsedIngredients();
            return RE::BSEventNotifyControl::kContinue;
        }
    };
}

void Events::Register() {
    if (auto* ui = RE::UI::GetSingleton()) ui->AddEventSink<RE::MenuOpenCloseEvent>(MenuSink::GetSingleton());
    if (auto* holder = RE::ScriptEventSourceHolder::GetSingleton()) {
        holder->AddEventSink<RE::TESContainerChangedEvent>(CraftSink::GetSingleton());
        logger::info("Craft listener registered");
    }
}
