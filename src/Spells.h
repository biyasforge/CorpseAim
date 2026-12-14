#pragma once

namespace Spells {
    // Finds every raise-dead spell, scroll and staff enchantment in the load order (any effect with the Reanimate
    // archetype), adds sExtraSpells, drops sIgnoredSpells, and logs the list with the plugin each came from.
    void Init();

    bool IsRaiseSpell(const RE::MagicItem* a_item);
    // The Reanimate effect of the item, or null for a scripted raise spell added through sExtraSpells.
    RE::Effect* ReanimateEffect(RE::MagicItem* a_item);
    // Highest level the item raises (magnitude + iLevelBonus); 0 = no limit known.
    int LevelLimit(RE::MagicItem* a_item);
}
