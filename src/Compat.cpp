#include "Compat.h"

#include <Windows.h>

namespace Compat {
    namespace {
        struct Known {
            const wchar_t* dll;
            const char* name;
            const char* note;
        };
        // Mods that touch casting, aiming, projectiles or reanimation. None is required; each line says how we coexist.
        constexpr Known kDlls[] = {
            { L"SmartReanimate.dll", "Smart Reanimation SKSE", "it turns raise spells into self-cast in combat, so there is no projectile for us there; Corpse Aim still handles out-of-combat casts" },
            { L"po3_EnhancedReanimation.dll", "Enhanced Reanimation", "works on the raised body after the hit; we only aim, so both apply" },
            { L"TrueDirectionalMovement.dll", "True Directional Movement", "target lock moves the camera; the crosshair cone follows the camera" },
            { L"SmoothCam.dll", "SmoothCam", "camera offsets are read from the live camera" },
            { L"Precision.dll", "Precision", "melee collision only" },
            { L"AccurateProjectileCollision.dll", "Accurate Projectile Collision", "changes projectile collision; we change direction only" },
            { L"SpellHotbarNG.dll", "Spell Hotbar NG", "casts through the normal caster: its projectiles are redirected too" },
            { L"TactiCast.dll", "TactiCast", "auto-casts are player casts: they are redirected too" },
            { L"PayloadInterpreter.dll", "Payload Interpreter", "animation-driven casts still fire a projectile we see" },
            { L"loki_DynamicAnimationCasting.dll", "Dynamic Animation Casting", "same as Payload Interpreter" },
            { L"DynamicMagicModificationFramework.dll", "DMMF", "may change spells at runtime; raise spells are judged per cast" },
            { L"SummonActorLimitOverhaul.dll", "Summon Actor Limit Overhaul", "decides how many thralls stay; untouched" },
            { L"TrueHUD.dll", "TrueHUD", "no interaction" },
        };
        constexpr const char* kPlugins[] = {
            "MysticismMagic.esp", "Undeath.esp", "Necrom.esp", "Necrotic.esp", "ccvsvsse003-necroarts.esl",
            "NecromancersMagic.esl", "Bonecaller - Skeleton Army (madgbi edition).esp", "LostGrimoire.esp",
        };

        std::string ModuleName(HMODULE a_mod) {
            wchar_t buf[MAX_PATH]{};
            if (!GetModuleFileNameW(a_mod, buf, MAX_PATH)) return "?";
            return std::filesystem::path(buf).filename().string();
        }
    }

    bool IsLoaded(const wchar_t* a_dll) { return GetModuleHandleW(a_dll) != nullptr; }

    void LogLoadOrder() {
        logger::info("Related mods:");
        int seen = 0;
        for (const auto& k : kDlls)
            if (IsLoaded(k.dll)) {
                logger::info("  {} loaded: {}", k.name, k.note);
                ++seen;
            }
        if (auto* dh = RE::TESDataHandler::GetSingleton())
            for (const auto* p : kPlugins)
                if (dh->LookupModByName(p)) {
                    logger::info("  {} active (its raise spells are picked up by effect type)", p);
                    ++seen;
                }
        if (!seen) logger::info("  none of the known ones");
    }

    void LogHookTarget(std::string_view a_what, std::uintptr_t a_address) {
        HMODULE mod = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(a_address), &mod)) {
            logger::info("{} currently points to {:#x} (no module: a trampoline from another mod); we chain through it",
                a_what, a_address);
            return;
        }
        const auto name = ModuleName(mod);
        if (_stricmp(name.c_str(), "SkyrimSE.exe") == 0 || _stricmp(name.c_str(), "SkyrimVR.exe") == 0)
            logger::info("{} is the game's own function", a_what);
        else
            logger::info("{} is already hooked by {}: we call through it, nothing of theirs is replaced", a_what, name);
    }
}
