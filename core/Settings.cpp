#include "Settings.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdlib>
#include <format>
#include <sstream>

namespace ca {
    namespace {
        std::string Trim(const std::string& s) {
            auto b = s.find_first_not_of(" \t\r\n");
            if (b == std::string::npos) return {};
            auto e = s.find_last_not_of(" \t\r\n");
            return s.substr(b, e - b + 1);
        }
        std::string Lower(std::string s) {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s;
        }
        std::optional<bool> ToBool(const std::string& v) {
            const auto t = Lower(v);
            if (t == "1" || t == "true" || t == "yes" || t == "on") return true;
            if (t == "0" || t == "false" || t == "no" || t == "off") return false;
            return std::nullopt;
        }
        std::optional<float> ToFloat(const std::string& v) {
            char* end = nullptr;
            const float f = std::strtof(v.c_str(), &end);
            if (end == v.c_str() || *end != '\0') return std::nullopt;
            return f;
        }
        std::optional<int> ToInt(const std::string& v) {
            int i = 0;
            auto [p, ec] = std::from_chars(v.data(), v.data() + v.size(), i);
            if (ec != std::errc() || p != v.data() + v.size()) return std::nullopt;
            return i;
        }
        std::string Join(const std::vector<std::string>& v) {
            std::string out;
            for (const auto& s : v) out += (out.empty() ? "" : ", ") + s;
            return out;
        }
    }

    std::vector<std::string> SplitList(const std::string& a_text) {
        std::vector<std::string> out;
        std::stringstream ss(a_text);
        std::string item;
        while (std::getline(ss, item, ',')) {
            item = Trim(item);
            if (!item.empty()) out.push_back(item);
        }
        return out;
    }

    std::optional<FormSpec> ParseFormSpec(const std::string& a_text) {
        const auto bar = a_text.find('|');
        if (bar == std::string::npos) return std::nullopt;
        FormSpec spec{ Trim(a_text.substr(0, bar)), 0 };
        std::string id = Trim(a_text.substr(bar + 1));
        if (spec.plugin.empty() || id.empty()) return std::nullopt;
        if (id.size() > 2 && id[0] == '0' && (id[1] == 'x' || id[1] == 'X')) id = id.substr(2);
        std::uint32_t v = 0;
        auto [p, ec] = std::from_chars(id.data(), id.data() + id.size(), v, 16);
        if (ec != std::errc() || p != id.data() + id.size()) return std::nullopt;
        // Light plugins only use the low 12 bits; regular ones 24. The load-order byte is never part of it.
        spec.localId = v & 0x00FFFFFF;
        return spec;
    }

    ParseResult ParseIni(const std::string& a_text, const Settings& a_defaults) {
        ParseResult r{ a_defaults, {} };
        auto& s = r.settings;
        std::stringstream ss(a_text);
        std::string line, section;
        int lineNo = 0;
        while (std::getline(ss, line)) {
            ++lineNo;
            line = Trim(line);
            if (line.empty() || line[0] == ';' || line[0] == '#') continue;
            if (line.front() == '[' && line.back() == ']') {
                section = Lower(Trim(line.substr(1, line.size() - 2)));
                continue;
            }
            const auto eq = line.find('=');
            if (eq == std::string::npos) {
                r.warnings.push_back(std::format("line {}: no '=' in \"{}\"", lineNo, line));
                continue;
            }
            const std::string key = Lower(Trim(line.substr(0, eq)));
            std::string val = Trim(line.substr(eq + 1));
            if (auto sc = val.find(" ;"); sc != std::string::npos) val = Trim(val.substr(0, sc));
            bool ok = true;
            auto setB = [&](bool& dst) { if (auto v = ToBool(val)) dst = *v; else ok = false; };
            auto setF = [&](float& dst, float lo, float hi) {
                if (auto v = ToFloat(val)) dst = std::clamp(*v, lo, hi); else ok = false;
            };
            auto setI = [&](int& dst, int lo, int hi) {
                if (auto v = ToInt(val)) dst = std::clamp(*v, lo, hi); else ok = false;
            };
            const std::string k = section + "." + key;
            if (k == "general.benabled") setB(s.enabled);
            else if (k == "general.bonlyincombat") setB(s.onlyInCombat);
            else if (k == "general.brespectmanualaim") setB(s.respectManualAim);
            else if (k == "general.bnotifynobody") setB(s.notifyNoBody);
            else if (k == "general.iloglevel") setI(s.logLevel, 0, 2);
            else if (k == "targeting.smode") { if (auto m = ParseMode(val)) s.rules.mode = *m; else ok = false; }
            else if (k == "targeting.sfallback") { if (auto f = ParseFallback(val)) s.rules.fallback = *f; else ok = false; }
            else if (k == "targeting.fmaxrange") setF(s.rules.maxRange, 100.0f, 10000.0f);
            else if (k == "targeting.fconedegrees") setF(s.rules.coneDegrees, 1.0f, 180.0f);
            else if (k == "targeting.brequirelineofsight") setB(s.rules.requireLineOfSight);
            else if (k == "targeting.bstrictlevel") setB(s.rules.strictLevel);
            else if (k == "targeting.fdistanceweight") setF(s.rules.distanceWeight, 0.0f, 5.0f);
            else if (k == "targeting.ilevelbonus") setI(s.levelBonus, -100, 100);
            else if (k == "projectile.bsteer") setB(s.steer);
            else if (k == "projectile.fsteerseconds") setF(s.steerSeconds, 0.0f, 10.0f);
            else if (k == "projectile.fsteerstrength") setF(s.steerStrength, 0.01f, 1.0f);
            else if (k == "preview.benabled") setB(s.preview);
            else if (k == "preview.sshader") s.previewShader = val;
            else if (k == "preview.finterval") setF(s.previewInterval, 0.05f, 2.0f);
            else if (k == "spells.bincludestaves") setB(s.includeStaves);
            else if (k == "spells.bincludescrolls") setB(s.includeScrolls);
            else if (k == "spells.sextraspells") s.extraSpells = SplitList(val);
            else if (k == "spells.signoredspells") s.ignoredSpells = SplitList(val);
            else if (k == "exclusions.skeywords") s.excludedKeywords = SplitList(val);
            else if (k == "exclusions.splugins") s.excludedPlugins = SplitList(val);
            else {
                r.warnings.push_back(std::format("line {}: unknown setting [{}] {}", lineNo, section, key));
                continue;
            }
            if (!ok) r.warnings.push_back(std::format("line {}: bad value \"{}\" for {}, default kept", lineNo, val, key));
        }
        for (const auto* list : { &s.extraSpells, &s.ignoredSpells })
            for (const auto& spec : *list)
                if (!ParseFormSpec(spec)) r.warnings.push_back(std::format("\"{}\" is not Plugin.esp|0xID", spec));
        return r;
    }

    std::string WriteIni(const Settings& s) {
        auto b = [](bool v) { return v ? "true" : "false"; };
        std::string o;
        o += "; Corpse Aim - raise-dead spells aim themselves at a corpse.\n";
        o += "; Changes apply on the next game start (or from the in-game menu, when it lands).\n\n";
        o += "[General]\n";
        o += std::format("bEnabled = {}\n", b(s.enabled));
        o += "; true: only help while you are in combat (outside combat the spell is untouched)\n";
        o += std::format("bOnlyInCombat = {}\n", b(s.onlyInCombat));
        o += "; true: when your crosshair is already on a body the spell can raise, nothing is changed\n";
        o += std::format("bRespectManualAim = {}\n", b(s.respectManualAim));
        o += "; true: when you cast and no body nearby can be raised, a corner message says why (too strong, cannot be raised...)\n";
        o += std::format("bNotifyNoBody = {}\n", b(s.notifyNoBody));
        o += "; 0 errors only, 1 normal, 2 log every decision (Documents\\My Games\\...\\SKSE\\CorpseAim.log)\n";
        o += std::format("iLogLevel = {}\n\n", s.logLevel);
        o += "[Targeting]\n";
        o += "; Crosshair = the body nearest your crosshair inside the cone; Nearest; Strongest = highest level the spell can raise\n";
        o += std::format("sMode = {}\n", ToString(s.rules.mode));
        o += "; Crosshair mode with no body in the cone: None, Nearest or Strongest\n";
        o += std::format("sFallback = {}\n", ToString(s.rules.fallback));
        o += "; Search distance in game units (2048 is about 30 metres). The spell's own reach still applies.\n";
        o += std::format("fMaxRange = {:.1f}\n", s.rules.maxRange);
        o += "; Half-angle of the crosshair cone, in degrees. 180 = any direction: the body closest to your crosshair wins.\n";
        o += "; Lower it (e.g. 25) to only redirect toward bodies near where you look; outside it the fallback applies.\n";
        o += std::format("fConeDegrees = {:.1f}\n", s.rules.coneDegrees);
        o += std::format("bRequireLineOfSight = {}\n", b(s.rules.requireLineOfSight));
        o += "; The level a spell can raise is estimated from its strength and your perks, but buffs, potions, dual casting\n";
        o += "; and other mods can raise it further. false: bodies under the estimate go first, and when none is in reach\n";
        o += "; the best body is still aimed at and the game decides. true: never aim at a body over the estimate.\n";
        o += std::format("bStrictLevel = {}\n", b(s.rules.strictLevel));
        o += "; Crosshair mode: how much nearer bodies are preferred (0 = angle only)\n";
        o += std::format("fDistanceWeight = {:.2f}\n", s.rules.distanceWeight);
        o += "; Added to each spell's highest raisable level (for perks or mods that raise it). The game still decides.\n";
        o += std::format("iLevelBonus = {}\n\n", s.levelBonus);
        o += "[Projectile]\n";
        o += "; Keep turning the spell toward the chosen body while it flies (helps with moving ragdolls)\n";
        o += std::format("bSteer = {}\n", b(s.steer));
        o += std::format("fSteerSeconds = {:.2f}\n", s.steerSeconds);
        o += std::format("fSteerStrength = {:.2f}\n\n", s.steerStrength);
        o += "[Preview]\n";
        o += "; Glow on the body that will be raised while you hold a raise-dead spell\n";
        o += std::format("bEnabled = {}\n", b(s.preview));
        o += "; Effect shader as Plugin.esp|0xID (default: vanilla Detect Dead glow)\n";
        o += std::format("sShader = {}\n", s.previewShader);
        o += std::format("fInterval = {:.2f}\n\n", s.previewInterval);
        o += "[Spells]\n";
        o += "; Every spell with a Reanimate effect is found automatically (vanilla, Mysticism, Undeath, Necrom, ...).\n";
        o += "; Add scripted raise spells here, or turn some off, as Plugin.esp|0xID, comma-separated.\n";
        o += std::format("bIncludeStaves = {}\n", b(s.includeStaves));
        o += std::format("bIncludeScrolls = {}\n", b(s.includeScrolls));
        o += std::format("sExtraSpells = {}\n", Join(s.extraSpells));
        o += std::format("sIgnoredSpells = {}\n\n", Join(s.ignoredSpells));
        o += "[Exclusions]\n";
        o += "; Corpses with any of these keywords (editor IDs) are never picked\n";
        o += std::format("sKeywords = {}\n", Join(s.excludedKeywords));
        o += "; Corpses whose actor comes from these plugins are never picked\n";
        o += std::format("sPlugins = {}\n", Join(s.excludedPlugins));
        return o;
    }
}
