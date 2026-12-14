#pragma once

namespace World {
    struct Choice {
        RE::ActorHandle target;
        ca::Vec3 aimPoint;
        bool manual = false;   // the crosshair was already on a valid body
    };

    ca::Vec3 ToVec(const RE::NiPoint3& a_p);
    RE::NiPoint3 ToNi(const ca::Vec3& a_v);

    // Camera position and look direction (falls back to the player's eyes).
    ca::Aim PlayerAim(RE::PlayerCharacter* a_player);

    // Picks the body the item should raise, following CorpseAim.ini. Nothing when no body qualifies, when the mod is
    // off, or when combat-only is set and the player is not fighting.
    // Main thread only (it walks the loaded references). a_report, when given, gets one line saying how many bodies were
    // looked at, why each was left out, and which one was picked.
    // a_notice, when given and no body qualifies, gets a short sentence for the corner message.
    // a_raisable, when given, gets every body the spell can raise by our estimate (plus the chosen one): what glows.
    std::optional<Choice> ChooseCorpse(RE::PlayerCharacter* a_player, RE::MagicItem* a_item, std::string* a_report = nullptr,
                                       std::string* a_notice = nullptr, std::vector<RE::ActorHandle>* a_raisable = nullptr);

    // Middle of the body: where the spell is aimed.
    ca::Vec3 AimPointOf(RE::Actor* a_actor);
}
