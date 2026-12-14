#include "doctest.h"
#include "Settings.h"

using namespace ca;

TEST_CASE("form specs") {
    auto a = ParseFormSpec("Undeath.esp|0x00ABCD");
    REQUIRE(a);
    CHECK(a->plugin == "Undeath.esp");
    CHECK(a->localId == 0xABCD);
    CHECK(ParseFormSpec("Skyrim.esm | 7E8E1")->localId == 0x7E8E1);
    CHECK(ParseFormSpec("Mod.esp|0x1F012345")->localId == 0x012345);   // load-order byte dropped
    CHECK_FALSE(ParseFormSpec("Undeath.esp"));
    CHECK_FALSE(ParseFormSpec("|0x12"));
    CHECK_FALSE(ParseFormSpec("Mod.esp|zz"));
}

TEST_CASE("ini values, sections and warnings") {
    const char* ini = R"(
; comment
[General]
bEnabled = false
bOnlyInCombat = yes
bNotifyNoBody = false
iLogLevel = 7
[Targeting]
sMode = Strongest
sFallback = none
fMaxRange = 50
fConeDegrees = 40 ; inline comment
bStrictLevel = true
[Preview]
bEnabled = 0
[Spells]
sExtraSpells = Undeath.esp|0x1234, Necrom.esp|0x0800 ,
sIgnoredSpells = broken
[Nope]
x = 1
)";
    auto r = ParseIni(ini);
    const auto& s = r.settings;
    CHECK_FALSE(s.enabled);
    CHECK_FALSE(s.notifyNoBody);
    CHECK(s.rules.strictLevel);
    CHECK(s.onlyInCombat);
    CHECK(s.logLevel == 2);                   // clamped
    CHECK(s.rules.mode == Mode::Strongest);
    CHECK(s.rules.fallback == Fallback::None);
    CHECK(s.rules.maxRange == doctest::Approx(100.0f));   // clamped
    CHECK(s.rules.coneDegrees == doctest::Approx(40.0f));
    CHECK_FALSE(s.preview);                    // [Preview] bEnabled is its own key
    CHECK(s.extraSpells.size() == 2);
    CHECK(r.warnings.size() == 2);             // unknown [Nope] x, "broken" spec
}

TEST_CASE("written ini reads back the same") {
    Settings s;
    s.rules.mode = Mode::Nearest;
    s.rules.coneDegrees = 12.5f;
    s.steer = false;
    s.levelBonus = 4;
    s.extraSpells = { "A.esp|0x10", "B.esl|0x801" };
    s.excludedKeywords = { "ActorTypeDwarven" };
    auto r = ParseIni(WriteIni(s));
    CHECK(r.warnings.empty());
    CHECK(r.settings.rules.mode == Mode::Nearest);
    CHECK(r.settings.rules.coneDegrees == doctest::Approx(12.5f));
    CHECK_FALSE(r.settings.steer);
    CHECK(r.settings.levelBonus == 4);
    CHECK(r.settings.extraSpells == s.extraSpells);
    CHECK(r.settings.excludedKeywords == s.excludedKeywords);
    CHECK(r.settings.previewShader == s.previewShader);
}
