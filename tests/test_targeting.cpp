#include "doctest.h"
#include "Targeting.h"

using namespace ca;

namespace {
    // Player at the origin looking down +Y (Skyrim's "north").
    const Aim kAim{ { 0, 0, 0 }, { 0, 1, 0 } };

    Candidate Body(float x, float y, int level = 5, int size = 2) {
        Candidate c;
        c.center = { x, y, 0 };
        c.distance = Length(c.center);
        c.level = level;
        c.sizeClass = size;
        return c;
    }
}

TEST_CASE("angle to a point") {
    CHECK(AngleDegrees(kAim, { 0, 100, 0 }) == doctest::Approx(0.0f));
    CHECK(AngleDegrees(kAim, { 100, 100, 0 }) == doctest::Approx(45.0f));
    CHECK(AngleDegrees(kAim, { 0, -100, 0 }) == doctest::Approx(180.0f));
}

TEST_CASE("crosshair mode picks the body closest to the crosshair") {
    Rules r;
    std::vector<Candidate> c{ Body(300, 300), Body(20, 600), Body(-50, 200) };
    auto pick = Pick(c, kAim, r);
    REQUIRE(pick);
    CHECK(*pick == 1);   // ~2 degrees off, even though it is farther
}

TEST_CASE("crosshair mode prefers the nearer of two bodies at the same angle") {
    Rules r;
    std::vector<Candidate> c{ Body(0, 1500), Body(0, 300) };
    CHECK(*Pick(c, kAim, r) == 1);
}

TEST_CASE("nothing in the cone falls back") {
    Rules r;
    r.coneDegrees = 25.0f;
    std::vector<Candidate> c{ Body(500, 0, 3), Body(-200, -200, 9) };   // 90 and 135 degrees off
    r.fallback = Fallback::None;
    CHECK_FALSE(Pick(c, kAim, r));
    r.fallback = Fallback::Nearest;
    CHECK(*Pick(c, kAim, r) == 1);   // 283 units vs 500
    r.fallback = Fallback::Strongest;
    CHECK(*Pick(c, kAim, r) == 1);   // level 9
}

TEST_CASE("level limit, resistance, raised, conditions and line of sight rule bodies out") {
    Rules r;
    r.levelLimit = 6;
    auto strong = Body(0, 200, 7);
    auto immune = Body(0, 210);
    immune.resistance = 0.0f;
    auto raised = Body(0, 220);
    raised.alreadyRaised = true;
    auto blocked = Body(0, 230);
    blocked.lineOfSight = false;
    auto noCond = Body(0, 240);
    noCond.conditionsOk = false;
    auto ok = Body(0, 900);
    std::vector<Candidate> c{ strong, immune, raised, blocked, noCond, ok };
    CHECK(*Pick(c, kAim, r) == 5);
    r.requireLineOfSight = false;
    CHECK(*Pick(c, kAim, r) == 3);
}

TEST_CASE("bodies out of range are ignored") {
    Rules r;
    r.maxRange = 1000;
    std::vector<Candidate> c{ Body(0, 1200) };
    CHECK_FALSE(Pick(c, kAim, r));
}

TEST_CASE("strongest mode: level, then size, then distance") {
    Rules r;
    r.mode = Mode::Strongest;
    r.levelLimit = 20;
    std::vector<Candidate> c{ Body(0, 100, 10, 1), Body(0, 300, 10, 3), Body(0, 50, 25, 3), Body(0, 200, 10, 3) };
    CHECK(*Pick(c, kAim, r) == 3);   // level 25 is over the limit; size 3 ties broken by distance
}

TEST_CASE("nearest mode ignores the crosshair") {
    Rules r;
    r.mode = Mode::Nearest;
    std::vector<Candidate> c{ Body(0, 800), Body(-150, -10) };
    CHECK(*Pick(c, kAim, r) == 1);
}

TEST_CASE("aim velocity keeps speed and points at the target") {
    auto v = AimVelocity({ 0, 1000, 0 }, { 0, 0, 0 }, { 1000, 0, 0 });
    CHECK(Length(v) == doctest::Approx(1000.0f));
    CHECK(v.x == doctest::Approx(1000.0f));
    auto half = AimVelocity({ 0, 1000, 0 }, { 0, 0, 0 }, { 1000, 0, 0 }, 0.5f);
    CHECK(Length(half) == doctest::Approx(1000.0f));
    CHECK(half.x == doctest::Approx(half.y));
    auto still = AimVelocity({ 0, 0, 0 }, { 0, 0, 0 }, { 1, 0, 0 });
    CHECK(Length(still) == doctest::Approx(0.0f));
}

TEST_CASE("mode names") {
    CHECK(ParseMode("CROSSHAIR") == Mode::Crosshair);
    CHECK(ParseFallback("none") == Fallback::None);
    CHECK_FALSE(ParseMode("closest"));
}

TEST_CASE("the first failing rule is reported") {
    Rules r;
    r.levelLimit = 10;
    Candidate c = Body(0, 100, 20);
    CHECK(WhyIneligible(c, r) == Reject::LevelTooHigh);
    c.lineOfSight = false;
    CHECK(WhyIneligible(c, r) == Reject::LevelTooHigh);   // level is checked before sight
    c.level = 5;
    CHECK(WhyIneligible(c, r) == Reject::NoLineOfSight);
    c.alreadyRaised = true;
    CHECK(WhyIneligible(c, r) == Reject::AlreadyRaised);
    CHECK(std::string(ToString(Reject::TooFar)) == "too far");
    c = Body(0, 100, 5);
    CHECK(WhyIneligible(c, r) == Reject::None);
    CHECK(IsEligible(c, r));
}

TEST_CASE("a body's own perk-adjusted cap wins over the spell's base cap") {
    Rules r;
    r.levelLimit = 5;           // base magnitude
    Candidate c = Body(0, 100, 9);
    CHECK(WhyIneligible(c, r) == Reject::LevelTooHigh);
    c.levelLimit = 10;          // perks double it
    CHECK(IsEligible(c, r));
}

TEST_CASE("the level cap is a preference unless strict") {
    Rules r;
    r.levelLimit = 10;
    std::vector<Candidate> c{ Body(0, 300, 15), Body(0, 600, 8) };
    CHECK(*Pick(c, kAim, r) == 1);              // under the cap wins even though it is further
    std::vector<Candidate> over{ Body(0, 300, 15), Body(0, 600, 30) };
    CHECK(*Pick(over, kAim, r) == 0);           // none under the cap: the best one anyway, the game decides
    r.strictLevel = true;
    CHECK_FALSE(Pick(over, kAim, r));
    over[0].lineOfSight = false;
    over[1].lineOfSight = false;
    r.strictLevel = false;
    CHECK_FALSE(Pick(over, kAim, r));           // other rules stay hard
}

TEST_CASE("a body in the cone over the estimated cap beats one outside the cone under it") {
    Rules r;
    r.coneDegrees = 25.0f;
    r.levelLimit = 10;
    std::vector<Candidate> c{ Body(0, 500, 12), Body(-400, -50, 3) };   // ahead (level 12) and behind (level 3)
    CHECK(*Pick(c, kAim, r) == 0);
    r.strictLevel = true;
    CHECK(*Pick(c, kAim, r) == 1);
}

TEST_CASE("by default the body closest to the crosshair wins, whatever the distance or direction") {
    Rules r;   // defaults: cone 180, no distance weight
    std::vector<Candidate> c{ Body(400, 400), Body(30, 1800), Body(-300, -300) };   // 45 deg near, ~1 deg far, behind
    CHECK(*Pick(c, kAim, r) == 1);
    std::vector<Candidate> back{ Body(-300, -300), Body(300, -200) };   // 135 and 124 deg: the less-behind one
    CHECK(*Pick(back, kAim, r) == 1);
}
