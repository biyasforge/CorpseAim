#pragma once
// CorpseAim.ini: read and written without game types, so it is unit-tested anywhere.
#include "Targeting.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ca {
    // A form named as "Plugin.esp|0x123456" (the id without the load-order byte, as in xEdit or the CK).
    struct FormSpec {
        std::string plugin;
        std::uint32_t localId = 0;
    };
    std::optional<FormSpec> ParseFormSpec(const std::string& a_text);
    std::vector<std::string> SplitList(const std::string& a_text);   // comma-separated, trimmed, empties dropped

    struct Settings {
        // [General]
        bool enabled = true;
        bool onlyInCombat = false;        // false: help in and out of combat
        bool respectManualAim = true;     // crosshair already on a valid corpse: leave the spell alone
        bool notifyNoBody = true;         // corner message when you cast and no body nearby can be raised, with why
        int logLevel = 1;                 // 0 errors, 1 info, 2 every decision

        // [Targeting]
        Rules rules;                      // mode, fallback, range, cone, line of sight, distance weight
        int levelBonus = 0;               // added to every spell's level limit (perks that raise it)

        // [Projectile]
        bool steer = true;                // keep nudging the spell toward the body while it flies
        float steerSeconds = 1.5f;
        float steerStrength = 0.35f;      // 0..1 of the remaining turn per frame

        // [Preview]
        bool preview = true;              // glow on the body that would be raised while you hold the spell
        std::string previewShader = "Skyrim.esm|0x0AAEB3";   // LifeDetectedUndead (vanilla Detect Dead look)
        float previewInterval = 0.15f;

        // [Spells]
        bool includeStaves = true;
        bool includeScrolls = true;
        std::vector<std::string> extraSpells;     // FormSpecs of spells to treat as raise-dead spells
        std::vector<std::string> ignoredSpells;   // FormSpecs never touched

        // [Exclusions]
        std::vector<std::string> excludedKeywords;   // editor IDs; corpses with any of these are skipped
        std::vector<std::string> excludedPlugins;    // corpses whose base actor comes from these plugins
    };

    struct ParseResult {
        Settings settings;
        std::vector<std::string> warnings;   // unknown keys, bad values (logged, never fatal)
    };
    ParseResult ParseIni(const std::string& a_text, const Settings& a_defaults = {});
    std::string WriteIni(const Settings& a_s);   // full file with comments, defaults filled in
}
