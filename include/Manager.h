#pragma once

namespace Manager {
    // Call on kDataLoaded. Connects to Magelight UI and creates the (hidden) minigame views.
    bool Init();

    // Called for every ingredient the craft consumes (used to show the real ingredients in the mortar minigame).
    void NoteIngredientUsed(const RE::IngredientItem* ingredient);

    // Forgets the ingredients noted so far (called whenever the crafting menu opens or closes).
    void ClearUsedIngredients();

    // Called when the player has just crafted `count` of a custom potion.
    void OnPotionCrafted(RE::AlchemyItem* potion, std::int32_t count);
}
