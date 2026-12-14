#include "Targeting.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <numbers>

namespace ca {
    Vec3 Sub(const Vec3& a, const Vec3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    float Length(const Vec3& a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
    float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    Vec3 Normalized(const Vec3& a) {
        const float len = Length(a);
        if (len <= 1e-6f) return {};
        return { a.x / len, a.y / len, a.z / len };
    }

    namespace {
        std::string Lower(std::string s) {
            std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return s;
        }

        // Strongest: highest level within the limit, then size, then the spell's full effect, then nearer.
        bool StrongerThan(const Candidate& a, const Candidate& b) {
            if (a.level != b.level) return a.level > b.level;
            if (a.sizeClass != b.sizeClass) return a.sizeClass > b.sizeClass;
            if (a.resistance != b.resistance) return a.resistance > b.resistance;
            return a.distance < b.distance;
        }

        std::optional<std::size_t> Best(const std::vector<Candidate>& a_c, const Rules& a_r, Mode a_mode, const Aim& a_aim,
                                        bool a_coneOnly) {
            std::optional<std::size_t> best;
            float bestScore = 0.0f;
            for (std::size_t i = 0; i < a_c.size(); ++i) {
                const auto& c = a_c[i];
                if (!IsEligible(c, a_r)) continue;
                if (a_mode == Mode::Crosshair) {
                    const float angle = AngleDegrees(a_aim, c.center);
                    if (a_coneOnly && angle > a_r.coneDegrees) continue;
                    // Angle in cone units plus distance in range units: both 0..1 inside the limits.
                    const float cone = std::max(a_r.coneDegrees, 1.0f);
                    const float range = std::max(a_r.maxRange, 1.0f);
                    const float score = angle / cone + a_r.distanceWeight * (c.distance / range);
                    // Same score (same angle with no distance weight): the nearer body.
                    const bool tie = best && std::fabs(score - bestScore) < 1e-4f;
                    if (!best || (!tie && score < bestScore) || (tie && c.distance < a_c[*best].distance)) {
                        best = i;
                        bestScore = score;
                    }
                } else if (a_mode == Mode::Nearest) {
                    if (!best || c.distance < a_c[*best].distance) best = i;
                } else {
                    if (!best || StrongerThan(c, a_c[*best])) best = i;
                }
            }
            return best;
        }
    }

    std::optional<Mode> ParseMode(const std::string& a_text) {
        const auto t = Lower(a_text);
        if (t == "crosshair") return Mode::Crosshair;
        if (t == "nearest") return Mode::Nearest;
        if (t == "strongest") return Mode::Strongest;
        return std::nullopt;
    }
    std::optional<Fallback> ParseFallback(const std::string& a_text) {
        const auto t = Lower(a_text);
        if (t == "none") return Fallback::None;
        if (t == "nearest") return Fallback::Nearest;
        if (t == "strongest") return Fallback::Strongest;
        return std::nullopt;
    }
    const char* ToString(Mode a_mode) {
        switch (a_mode) {
        case Mode::Crosshair: return "Crosshair";
        case Mode::Nearest: return "Nearest";
        default: return "Strongest";
        }
    }
    const char* ToString(Fallback a_fallback) {
        switch (a_fallback) {
        case Fallback::None: return "None";
        case Fallback::Nearest: return "Nearest";
        default: return "Strongest";
        }
    }

    float AngleDegrees(const Aim& a_aim, const Vec3& a_point) {
        const Vec3 f = Normalized(a_aim.forward);
        const Vec3 d = Normalized(Sub(a_point, a_aim.eye));
        if (Length(f) == 0.0f || Length(d) == 0.0f) return 0.0f;
        const float c = std::clamp(Dot(f, d), -1.0f, 1.0f);
        return std::acos(c) * 180.0f / std::numbers::pi_v<float>;
    }

    Reject WhyIneligible(const Candidate& a_c, const Rules& a_r) {
        if (a_c.excluded) return Reject::Excluded;
        if (a_c.alreadyRaised) return Reject::AlreadyRaised;
        if (!a_c.conditionsOk) return Reject::Conditions;
        if (a_c.resistance <= 0.0f) return Reject::Immune;
        if (a_c.distance > a_r.maxRange) return Reject::TooFar;
        const int limit = a_c.levelLimit > 0 ? a_c.levelLimit : a_r.levelLimit;
        if (!a_r.ignoreLevel && limit > 0 && a_c.level > limit) return Reject::LevelTooHigh;
        if (a_r.requireLineOfSight && !a_c.lineOfSight) return Reject::NoLineOfSight;
        return Reject::None;
    }

    const char* ToString(Reject a_reason) {
        switch (a_reason) {
        case Reject::None: return "ok";
        case Reject::Excluded: return "excluded in the INI";
        case Reject::AlreadyRaised: return "already raised";
        case Reject::Conditions: return "spell conditions fail";
        case Reject::Immune: return "immune";
        case Reject::TooFar: return "too far";
        case Reject::LevelTooHigh: return "level too high";
        case Reject::NoLineOfSight: return "no line of sight";
        default: return "?";
        }
    }

    bool IsEligible(const Candidate& a_c, const Rules& a_r) { return WhyIneligible(a_c, a_r) == Reject::None; }

    std::optional<std::size_t> Pick(const std::vector<Candidate>& a_cands, const Aim& a_aim, const Rules& a_r) {
        Rules loose = a_r;
        loose.ignoreLevel = true;   // the cap is an estimate: over it, the game decides
        const bool tryLoose = !a_r.strictLevel;
        auto pass = [&](Mode a_mode, bool a_coneOnly) -> std::optional<std::size_t> {
            if (auto p = Best(a_cands, a_r, a_mode, a_aim, a_coneOnly)) return p;
            if (tryLoose) return Best(a_cands, loose, a_mode, a_aim, a_coneOnly);
            return std::nullopt;
        };
        if (a_r.mode != Mode::Crosshair) return pass(a_r.mode, false);
        // A body you look at beats one you do not, even when only the one you look at is over the estimated cap.
        if (auto hit = pass(Mode::Crosshair, true)) return hit;
        switch (a_r.fallback) {
        case Fallback::Nearest: return pass(Mode::Nearest, false);
        case Fallback::Strongest: return pass(Mode::Strongest, false);
        default: return std::nullopt;
        }
    }

    Vec3 AimVelocity(const Vec3& a_velocity, const Vec3& a_origin, const Vec3& a_target, float a_blend) {
        const float speed = Length(a_velocity);
        const Vec3 want = Normalized(Sub(a_target, a_origin));
        if (speed <= 0.0f || Length(want) == 0.0f) return a_velocity;
        const float t = std::clamp(a_blend, 0.0f, 1.0f);
        const Vec3 cur = Normalized(a_velocity);
        Vec3 dir = Normalized({ cur.x + (want.x - cur.x) * t, cur.y + (want.y - cur.y) * t, cur.z + (want.z - cur.z) * t });
        if (Length(dir) == 0.0f) dir = want;   // exactly opposite: snap
        return { dir.x * speed, dir.y * speed, dir.z * speed };
    }
}
