#pragma once

namespace Redirect {
    // Hooks MissileProjectile's per-frame update (a vtable slot, so it chains with any other mod that hooks the same
    // slot, before or after us). The first frame of a raise-dead spell fired by the player turns it toward the chosen
    // body; later frames optionally keep steering for fSteerSeconds.
    void Install();
    // Main-thread id, recorded by the player update hook, so a projectile update on another thread can be caught.
    void SetMainThread(std::thread::id a_id);
}
