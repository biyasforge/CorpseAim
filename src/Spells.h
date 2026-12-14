#pragma once

namespace Spells {
    // Finds every raise-dead spell, scroll and staff enchantment in the load order (any effect with the Reanimate
    // archetype), adds sExtraSpells, drops sIgnoredSpells, and logs the list with the plugin each came from.
    void Init();

    bool IsRaiseSpell(const RE::MagicItem* a_item);
    // The Reanimate effect of the item, or null for a scripted raise spell added through sExtraSpells.
    RE::Effect* ReanimateEffect(RE::MagicItem* a_item);
    // Highest level the item raises (magnitude + iLevelBonus); 0 = no limit known.
    int LevelLimit(RE::MagicItem* a_item);   // base magnitude + iLevelBonus (no perks)
    // The real cap for this caster and body: the magnitude after the caster's perks (Mod Spell Magnitude entry
    // point, the same one that changes the number in the spell's description), plus iLevelBonus. Main thread.
    int LevelLimitFor(RE::MagicItem* a_item, RE::Actor* a_caster, RE::Actor* a_body);
}
