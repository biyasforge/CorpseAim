#include "World.h"
#include "Config.h"
#include "Spells.h"

namespace World {
    ca::Vec3 ToVec(const RE::NiPoint3& a_p) { return { a_p.x, a_p.y, a_p.z }; }
    RE::NiPoint3 ToNi(const ca::Vec3& a_v) { return { a_v.x, a_v.y, a_v.z }; }

    ca::Aim PlayerAim(RE::PlayerCharacter* a_player) {
        if (auto* cam = RE::PlayerCamera::GetSingleton(); cam && cam->cameraRoot) {
            const auto& w = cam->cameraRoot->world;
            // Column 1 of the camera's world rotation is where it looks.
            return { ToVec(w.translate), { w.rotate.entry[0][1], w.rotate.entry[1][1], w.rotate.entry[2][1] } };
        }
        const auto pos = a_player->GetPosition();
        const float yaw = a_player->GetAngleZ(), pitch = a_player->GetAngleX();
        return { { pos.x, pos.y, pos.z + 120.0f },
                 { std::sin(yaw) * std::cos(pitch), std::cos(yaw) * std::cos(pitch), -std::sin(pitch) } };
    }

    ca::Vec3 AimPointOf(RE::Actor* a_actor) {
        if (auto* root = a_actor->Get3D(); root && root->worldBound.radius > 0.0f) return ToVec(root->worldBound.center);
        auto p = a_actor->GetPosition();
        return { p.x, p.y, p.z + 40.0f };
    }

    namespace {
        int SizeClass(RE::Actor* a_actor) {
            if (a_actor->HasKeywordString("ActorTypeNPC")) return 2;
            auto* race = a_actor->GetRace();
            if (!race) return 0;
            const auto size = race->data.raceSize.get();
            if (size == RE::RACE_SIZE::kLarge || size == RE::RACE_SIZE::kExtraLarge) return 3;
            if (size == RE::RACE_SIZE::kMedium) return 1;
            return 0;
        }

        bool Excluded(RE::Actor* a_actor, const ca::Settings& a_s) {
            for (const auto& kw : a_s.excludedKeywords)
                if (a_actor->HasKeywordString(kw)) return true;
            if (!a_s.excludedPlugins.empty()) {
                auto* base = a_actor->GetActorBase();
                auto* file = base ? base->GetFile(0) : nullptr;
                if (file) {
                    const std::string_view name = file->GetFilename();
                    for (const auto& p : a_s.excludedPlugins)
                        if (_stricmp(std::string(name).c_str(), p.c_str()) == 0) return true;
                }
            }
            return false;
        }

        // Clear view from the player's eyes to the body: a ray on the line-of-sight layer (walls, terrain, statics).
        // The game's own HasLineOfSight is built for detecting living actors and is not reliable on corpses. A hit in
        // the last 15% of the way counts as clear: that is the body itself, its armour or the floor it lies on.
        bool ClearView(RE::PlayerCharacter* a_player, const ca::Vec3& a_to) {
            auto* cell = a_player->GetParentCell();
            auto* world = cell ? cell->GetbhkWorld() : nullptr;
            if (!world) return true;   // no physics world to ask: do not block the spell over it
            const auto p = a_player->GetPosition();
            const float eyeZ = p.z + std::max(a_player->GetHeight(), 60.0f) * 0.9f;
            const float scale = RE::bhkWorld::GetWorldScale();
            RE::bhkPickData pick{};
            pick.rayInput.from = RE::hkVector4(p.x * scale, p.y * scale, eyeZ * scale, 0.0f);
            pick.rayInput.to = RE::hkVector4(a_to.x * scale, a_to.y * scale, a_to.z * scale, 0.0f);
            pick.rayInput.filterInfo.SetCollisionLayer(RE::COL_LAYER::kLOS);
            {
                RE::BSReadLockGuard guard(world->worldLock);
                world->PickObject(pick);
            }
            return !pick.rayOutput.HasHit() || pick.rayOutput.hitFraction > 0.85f;
        }

        // Fills in everything the core needs to judge one body. Line of sight is a ray cast, so it is only done when
        // the rules ask for it.
        ca::Candidate Measure(RE::PlayerCharacter* a_player, RE::Actor* a_body, RE::MagicItem* a_item, RE::Effect* a_effect,
                              const ca::Settings& a_s) {
            ca::Candidate c;
            c.center = AimPointOf(a_body);
            c.distance = a_player->GetPosition().GetDistance(a_body->GetPosition());
            c.level = a_body->GetLevel();
            c.sizeClass = SizeClass(a_body);
            c.alreadyRaised = a_body->IsCommandedActor();
            c.excluded = Excluded(a_body, a_s);
            c.levelLimit = Spells::LevelLimitFor(a_item, a_player, a_body);
            if (a_effect) {
                // The game judges the effect's conditions with the body as subject and the caster as target.
                c.conditionsOk = a_effect->conditions.IsTrue(a_body, a_player) &&
                                 (!a_effect->baseEffect || a_effect->baseEffect->conditions.IsTrue(a_body, a_player));
                if (auto* mt = a_body->AsMagicTarget()) c.resistance = mt->CheckResistance(a_item, a_effect, a_item);
            }
            if (a_s.rules.requireLineOfSight && !c.excluded && !c.alreadyRaised && c.conditionsOk) {
                c.lineOfSight = ClearView(a_player, c.center);
            }
            return c;
        }
    }

    std::optional<Choice> ChooseCorpse(RE::PlayerCharacter* a_player, RE::MagicItem* a_item, std::string* a_report,
                                       std::string* a_notice, std::vector<RE::ActorHandle>* a_raisable) {
        const auto& s = Config::Get();
        if (!s.enabled || !a_player || !a_item) return std::nullopt;
        if (s.onlyInCombat && !a_player->IsInCombat()) {
            if (a_report) *a_report = "not in combat (bOnlyInCombat is on): left alone";
            return std::nullopt;
        }

        auto* effect = Spells::ReanimateEffect(a_item);
        ca::Rules rules = s.rules;
        rules.levelLimit = Spells::LevelLimit(a_item);
        const auto aim = PlayerAim(a_player);

        std::vector<ca::Candidate> cands;
        std::vector<RE::Actor*> bodies;
        if (auto* tes = RE::TES::GetSingleton()) {
            tes->ForEachReferenceInRange(a_player, rules.maxRange, [&](RE::TESObjectREFR* a_ref) {
                auto* body = a_ref ? a_ref->As<RE::Actor>() : nullptr;
                if (body && body != a_player && body->IsDead() && body->Is3DLoaded() && !body->IsDisabled()) {
                    cands.push_back(Measure(a_player, body, a_item, effect, s));
                    bodies.push_back(body);
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        if (a_raisable) {
            for (std::size_t i = 0; i < cands.size(); ++i)
                if (ca::IsEligible(cands[i], rules)) a_raisable->push_back(bodies[i]->GetHandle());
        }

        // Crosshair already on a dead body: you aimed, so the spell is not touched and the game decides, exactly as
        // without this mod. Our own checks are estimates and must never pull a spell away from a body you picked.
        if (s.respectManualAim) {
            if (auto ref = RE::CrosshairPickData::GetSingleton()->GetActiveTarget().get()) {
                if (auto* body = ref->As<RE::Actor>(); body && body != a_player && body->IsDead()) {
                    if (a_report)
                        *a_report = std::format("crosshair already on {} (level {}): not touched, the game decides",
                            body->GetDisplayFullName(), body->GetLevel());
                    return Choice{ body->GetHandle(), AimPointOf(body), true };
                }
            }
        }

        const auto pick = ca::Pick(cands, aim, rules);
        if (a_raisable && pick && !ca::IsEligible(cands[*pick], rules)) a_raisable->push_back(bodies[*pick]->GetHandle());
        if (a_report) {
            std::array<int, static_cast<std::size_t>(ca::Reject::Count)> why{};
            for (const auto& c : cands) ++why[static_cast<std::size_t>(ca::WhyIneligible(c, rules))];
            int withPerks = rules.levelLimit;
            for (const auto& c : cands) withPerks = std::max(withPerks, c.levelLimit);
            std::string out = std::format("{} dead bodies within {:.0f} units (spell raises up to level {}, {} with your perks)",
                cands.size(), rules.maxRange, rules.levelLimit, withPerks);
            for (std::size_t i = 1; i < why.size(); ++i)
                if (why[i]) out += std::format(", {} {}", why[i], ca::ToString(static_cast<ca::Reject>(i)));
            if (pick) {
                auto* b = bodies[*pick];
                out += std::format(" -> aiming at {} (level {}, {:.0f} units away){}", b->GetDisplayFullName(), b->GetLevel(),
                    cands[*pick].distance,
                    ca::WhyIneligible(cands[*pick], rules) == ca::Reject::LevelTooHigh ?
                        ", over the estimated cap: the game decides" : "");
            } else {
                out += " -> no body qualifies, the spell flies where you aimed it";
            }
            // Each body, nearest first (at most 10): name, level and the rule it failed.
            std::vector<std::size_t> order(cands.size());
            for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
            std::sort(order.begin(), order.end(), [&](auto x, auto y) { return cands[x].distance < cands[y].distance; });
            if (order.size() > 10) order.resize(10);
            for (auto i : order)
                out += std::format("\n      {} (level {}, {:.0f} units): {}", bodies[i]->GetDisplayFullName(), bodies[i]->GetLevel(),
                    cands[i].distance, ca::ToString(ca::WhyIneligible(cands[i], rules)));
            *a_report = std::move(out);
        }
        if (a_notice && !pick) {
            int tooStrong = 0, cannot = 0, unseen = 0;
            for (const auto& c : cands) {
                const auto w = ca::WhyIneligible(c, rules);
                if (w == ca::Reject::LevelTooHigh) ++tooStrong;
                else if (w == ca::Reject::Conditions || w == ca::Reject::Immune) ++cannot;
                else if (w == ca::Reject::NoLineOfSight) ++unseen;
            }
            std::string n = std::format("{}: no body here it can raise", a_item->GetName());
            std::vector<std::string> parts;
            int cap = rules.levelLimit;
            for (const auto& c : cands) cap = std::max(cap, c.levelLimit);
            if (tooStrong) parts.push_back(std::format("{} too strong (max level {})", tooStrong, cap));
            if (cannot) parts.push_back(std::format("{} can't be reanimated", cannot));
            if (unseen) parts.push_back(std::format("{} out of sight", unseen));
            for (std::size_t i = 0; i < parts.size(); ++i) n += (i ? ", " : " (") + parts[i];
            if (!parts.empty()) n += ")";
            *a_notice = std::move(n);
        }
        if (!pick) return std::nullopt;
        return Choice{ bodies[*pick]->GetHandle(), cands[*pick].center, false };
    }
}
