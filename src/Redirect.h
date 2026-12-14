#pragma once
#include "World.h"

namespace Redirect {
    // Hooks MissileProjectile's per-frame update (a vtable slot, so it chains with any other mod that hooks the same
    // slot, before or after us). A raise-dead spell fired by the player is turned toward the chosen body on its first
    // frame and optionally steered for fSteerSeconds.
    //
    // The game updates projectiles on worker threads, where walking the world is not safe. So the body is always
    // chosen on the main thread: from the choice made while you charged the spell, or, for instant casts, on the next
    // main-thread frame (then the projectile is turned one frame later).
    void Install();

    // Main thread, every frame (player update hook): records the main thread and decides any projectile waiting.
    void OnMainThreadFrame(RE::PlayerCharacter* a_player);
    // Main thread, while a raise spell is charged: the body it would go to right now (or none, with the reason).
    void RememberChoice(RE::MagicItem* a_item, const std::optional<World::Choice>& a_choice, std::string a_report,
                        std::string a_notice);
}
