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
    // The cap for this caster and body right now, built from the game's live state, not the record:
    //  - power: when the effect is flagged "power affects magnitude" (Mysticism's raise spells are), every boost to the
    //    school's power counts: potions, enchanted gear, buff spells, any mod that raises e.g. ConjurationPowerModifier;
    //  - dual casting, when you are dual casting (also only for "power affects magnitude" effects);
    //  - perks, through the Mod Spell Magnitude entry point (the game evaluates each perk's own conditions);
    //  - plus iLevelBonus. Main thread. a_detail, when given, gets the breakdown for the log.
    int LevelLimitFor(RE::MagicItem* a_item, RE::Actor* a_caster, RE::Actor* a_body, std::string* a_detail = nullptr);
}
