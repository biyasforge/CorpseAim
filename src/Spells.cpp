#include "Spells.h"
#include "Config.h"

namespace Spells {
    namespace {
        std::unordered_set<RE::FormID> g_raise;

        bool HasReanimate(const RE::MagicItem* a_item) {
            for (auto* e : a_item->effects)
                if (e && e->baseEffect && e->baseEffect->GetArchetype() == RE::EffectArchetypes::ArchetypeID::kReanimate)
                    return true;
            return false;
        }

        const char* FileOf(const RE::TESForm* a_form) {
            auto* f = a_form ? a_form->GetFile(0) : nullptr;
            return f ? f->GetFilename().data() : "?";
        }

        RE::MagicItem* Resolve(const std::string& a_spec) {
            auto spec = ca::ParseFormSpec(a_spec);
            auto* dh = RE::TESDataHandler::GetSingleton();
            if (!spec || !dh) return nullptr;
            auto* form = dh->LookupForm(spec->localId, spec->plugin);
            return form ? form->As<RE::MagicItem>() : nullptr;
        }

        template <class T>
        void Collect(RE::TESDataHandler* a_dh, const char* a_kind, int& a_count) {
            for (auto* item : a_dh->GetFormArray<T>()) {
                if (!item || !HasReanimate(item)) continue;
                g_raise.insert(item->GetFormID());
                ++a_count;
                auto* eff = ReanimateEffect(item);
                auto* proj = eff && eff->baseEffect ? eff->baseEffect->data.projectileBase : nullptr;
                logger::info("  {} {:08X} \"{}\" from {} | level up to {:.0f} | delivery {} | projectile {}",
                    a_kind, item->GetFormID(), item->GetName(), FileOf(item), eff ? eff->GetMagnitude() : 0.0f,
                    static_cast<int>(item->GetDelivery()), proj ? (proj->IsMissile() ? "missile" : "NOT missile (not redirected yet)") : "none");
            }
        }
    }

    void Init() {
        g_raise.clear();
        auto* dh = RE::TESDataHandler::GetSingleton();
        if (!dh) return;
        const auto& s = Config::Get();
        int spells = 0, scrolls = 0, staves = 0;
        logger::info("Raise-dead spells found in the load order:");
        Collect<RE::SpellItem>(dh, "spell", spells);
        if (s.includeScrolls) Collect<RE::ScrollItem>(dh, "scroll", scrolls);
        if (s.includeStaves) Collect<RE::EnchantmentItem>(dh, "staff/enchantment", staves);
        for (const auto& spec : s.extraSpells) {
            if (auto* item = Resolve(spec)) {
                g_raise.insert(item->GetFormID());
                logger::info("  extra {:08X} \"{}\" (from sExtraSpells)", item->GetFormID(), item->GetName());
            } else {
                logger::warn("  sExtraSpells: {} not found (plugin missing or wrong id)", spec);
            }
        }
        for (const auto& spec : s.ignoredSpells)
            if (auto* item = Resolve(spec); item && g_raise.erase(item->GetFormID()))
                logger::info("  ignored {:08X} \"{}\" (sIgnoredSpells)", item->GetFormID(), item->GetName());
        logger::info("{} raise-dead items in total ({} spells, {} scrolls, {} staves/enchantments)", g_raise.size(), spells,
            scrolls, staves);
    }

    bool IsRaiseSpell(const RE::MagicItem* a_item) { return a_item && g_raise.contains(a_item->GetFormID()); }

    RE::Effect* ReanimateEffect(RE::MagicItem* a_item) {
        if (!a_item) return nullptr;
        for (auto* e : a_item->effects)
            if (e && e->baseEffect && e->baseEffect->GetArchetype() == RE::EffectArchetypes::ArchetypeID::kReanimate)
                return e;
        return nullptr;
    }

    int LevelLimit(RE::MagicItem* a_item) {
        auto* eff = ReanimateEffect(a_item);
        if (!eff) return 0;
        const int base = static_cast<int>(std::lround(eff->GetMagnitude()));
        if (base <= 0) return 0;
        return std::max(1, base + Config::Get().levelBonus);
    }

    int LevelLimitFor(RE::MagicItem* a_item, RE::Actor* a_caster, RE::Actor* a_body) {
        auto* eff = ReanimateEffect(a_item);
        if (!eff) return 0;
        float magnitude = eff->GetMagnitude();
        if (magnitude <= 0.0f) return 0;
        if (a_caster)
            RE::BGSEntryPoint::HandleEntryPoint(RE::BGSEntryPoint::ENTRY_POINT::kModSpellMagnitude, a_caster, a_item, a_body,
                                                &magnitude);
        return std::max(1, static_cast<int>(std::lround(magnitude)) + Config::Get().levelBonus);
    }
}
