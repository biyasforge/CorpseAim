#pragma once
// Corpse choice for reanimation spells. No game types here, so it builds and is unit-tested anywhere.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ca {
    struct Vec3 {
        float x = 0.0f, y = 0.0f, z = 0.0f;
    };
    Vec3 Sub(const Vec3& a, const Vec3& b);
    float Length(const Vec3& a);
    Vec3 Normalized(const Vec3& a);   // zero vector stays zero
    float Dot(const Vec3& a, const Vec3& b);

    // How a corpse is chosen.
    //  Crosshair: the corpse closest to where you look (inside the cone), a little in favour of nearer ones.
    //  Nearest:   the closest corpse.
    //  Strongest: the highest-level corpse the spell can still raise, then bigger bodies, then nearer.
    enum class Mode { Crosshair, Nearest, Strongest };
    // What Crosshair mode does when no corpse is inside the cone.
    enum class Fallback { None, Nearest, Strongest };

    std::optional<Mode> ParseMode(const std::string& a_text);         // case-insensitive name
    std::optional<Fallback> ParseFallback(const std::string& a_text);
    const char* ToString(Mode a_mode);
    const char* ToString(Fallback a_fallback);

    // One dead body near the player, as the game glue measured it.
    struct Candidate {
        Vec3 center;                  // middle of the body (world bound centre), what the spell is aimed at
        float distance = 0.0f;        // from the caster, game units
        int level = 1;
        int sizeClass = 0;            // 0 small, 1 medium, 2 humanoid, 3 large
        float resistance = 1.0f;      // 1 = full effect, 0 = immune
        bool lineOfSight = true;
        bool conditionsOk = true;     // the spell's and effect's own conditions pass on this body
        bool alreadyRaised = false;   // a thrall or zombie right now
        bool excluded = false;        // matched a user exclusion (keyword, race, plugin)
        int levelLimit = 0;           // this body's cap with your perks applied; 0 = use Rules::levelLimit
    };

    struct Rules {
        Mode mode = Mode::Crosshair;
        Fallback fallback = Fallback::Nearest;
        float maxRange = 2048.0f;
        float coneDegrees = 180.0f;    // half-angle around the crosshair; 180 = every direction (closest to it wins)
        int levelLimit = 0;            // highest level the spell raises; 0 or less = no limit
        bool requireLineOfSight = true;
        float distanceWeight = 0.0f;   // Crosshair mode: 0 = angle only, 1 = distance counts as much as angle
        // The level cap is only an estimate (buffs, potions, dual casting and other mods' perks can raise the real one),
        // so it is a preference: bodies under it are chosen first, and when none is, the best body over it is still
        // chosen and the game decides. true makes the cap a hard limit.
        bool strictLevel = false;
        bool ignoreLevel = false;      // internal: the second, level-blind pass
    };

    // Where the player looks from and towards (forward does not need to be normalized).
    struct Aim {
        Vec3 eye;
        Vec3 forward;
    };

    float AngleDegrees(const Aim& a_aim, const Vec3& a_point);

    // Why a body cannot be raised (first failing rule), or None when it can.
    enum class Reject { None, Excluded, AlreadyRaised, Conditions, Immune, TooFar, LevelTooHigh, NoLineOfSight, Count };
    Reject WhyIneligible(const Candidate& a_c, const Rules& a_r);
    const char* ToString(Reject a_reason);
    bool IsEligible(const Candidate& a_c, const Rules& a_r);
    // Index of the corpse to raise, or nothing when no corpse qualifies.
    std::optional<std::size_t> Pick(const std::vector<Candidate>& a_cands, const Aim& a_aim, const Rules& a_r);

    // Points the projectile at the target: returns a velocity with the same speed as a_velocity, along
    // origin -> target. With a_blend below 1 it turns only part of the way (gentle steering per frame).
    Vec3 AimVelocity(const Vec3& a_velocity, const Vec3& a_origin, const Vec3& a_target, float a_blend = 1.0f);
}
