#include "Redirect.h"
#include "Compat.h"
#include "Config.h"
#include "Spells.h"

namespace Redirect {
    namespace {
        using Clock = std::chrono::steady_clock;
        constexpr auto kChoiceFresh = std::chrono::milliseconds(600);   // a charged choice is used this long after

        struct Flight {
            RE::MagicItem* spell = nullptr;
            RE::ActorHandle target;      // empty: no body, or your own aim was kept
            bool decided = false;        // false: waiting for the main thread
            bool snap = false;           // turn fully toward the target on the next update
            float lastLivingTime = 0.0f; // a smaller value later means the game reused this projectile's memory
            float age = 0.0f;
        };

        struct Remembered {
            RE::MagicItem* item = nullptr;
            RE::ActorHandle target;
            bool manual = false;
            std::string report;
            std::string notice;   // corner message when no body qualifies
            Clock::time_point at{};
        };

        std::mutex g_lock;   // everything below: projectiles update on several threads at once
        std::unordered_map<RE::Projectile*, Flight> g_flights;
        Remembered g_remembered;
        std::atomic<bool> g_waiting{ false };
        std::string g_noticeToShow;   // shown on the main thread
        std::atomic<std::thread::id> g_mainThread{};

        void FaceAlong(RE::Projectile* a_proj, const ca::Vec3& a_dir) {
            const auto d = ca::Normalized(a_dir);
            if (ca::Length(d) == 0.0f) return;
            a_proj->data.angle.z = std::atan2(d.x, d.y);   // yaw, 0 = north (+Y)
            a_proj->data.angle.x = -std::asin(std::clamp(d.z, -1.0f, 1.0f));   // pitch, positive looks down
        }

        void Steer(RE::Projectile* a_proj, RE::Actor* a_body, float a_blend) {
            auto& rt = a_proj->GetProjectileRuntimeData();
            const auto v = ca::AimVelocity(World::ToVec(rt.linearVelocity), World::ToVec(a_proj->GetPosition()),
                                           World::AimPointOf(a_body), a_blend);
            rt.linearVelocity = World::ToNi(v);
            FaceAlong(a_proj, v);
        }

        void Prune() {
            if (g_flights.size() < 64) return;
            std::erase_if(g_flights, [](const auto& kv) { return kv.second.age > 30.0f; });
        }

        void Apply(Flight& a_f, const RE::ActorHandle& a_target, bool a_manual) {
            a_f.decided = true;
            if (a_manual || !a_target) return;
            a_f.target = a_target;
            a_f.snap = true;
        }

        void OnUpdate(RE::Projectile* a_proj, float a_delta) {
            auto& rt = a_proj->GetProjectileRuntimeData();
            std::lock_guard l(g_lock);
            auto it = g_flights.find(a_proj);
            if (it != g_flights.end() && rt.livingTime < it->second.lastLivingTime) {
                g_flights.erase(it);   // same address, new projectile
                it = g_flights.end();
            }
            if (it == g_flights.end()) {
                auto* player = RE::PlayerCharacter::GetSingleton();
                if (!player || rt.shooter.get().get() != player || !Spells::IsRaiseSpell(rt.spell)) return;
                Prune();
                Flight f;
                f.spell = rt.spell;
                const bool charged = g_remembered.item == rt.spell && Clock::now() - g_remembered.at < kChoiceFresh;
                if (charged) {
                    Apply(f, g_remembered.target, g_remembered.manual);
                    logger::info("Cast \"{}\" (game cast power {:.2f}): {}", rt.spell->GetName(), rt.power, g_remembered.report);
                    if (!g_remembered.notice.empty()) {
                        g_noticeToShow = g_remembered.notice;
                        g_waiting = true;   // wakes the main thread to show it
                    }
                } else {
                    g_waiting = true;   // instant cast (hotkey, auto-cast): decided on the next main-thread frame
                }
                it = g_flights.emplace(a_proj, f).first;
            }
            auto& f = it->second;
            f.age += a_delta;
            f.lastLivingTime = rt.livingTime;
            if (!f.target) return;
            const auto& s = Config::Get();
            auto body = f.target.get();
            if (!body || !body->IsDead()) return;
            if (f.snap) {
                f.snap = false;
                rt.desiredTarget = body->GetHandle();
                Steer(a_proj, body.get(), 1.0f);
            } else if (s.steer && f.age <= s.steerSeconds) {
                Steer(a_proj, body.get(), s.steerStrength);
            }
        }

        struct MissileUpdate {
            static void Thunk(RE::Projectile* a_this, float a_delta) {
                OnUpdate(a_this, a_delta);
                _original(a_this, a_delta);
            }
            static inline REL::Relocation<decltype(Thunk)> _original;
        };
    }

    void Install() {
        const std::size_t slot = REL::Module::IsVR() ? 0xAC : 0xAB;   // Projectile::UpdateImpl
        REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_MissileProjectile[0] };
        const auto before = vtbl.address() + slot * sizeof(void*);
        Compat::LogHookTarget("MissileProjectile::UpdateImpl", *reinterpret_cast<std::uintptr_t*>(before));
        MissileUpdate::_original = vtbl.write_vfunc(slot, MissileUpdate::Thunk);
        logger::info("Hooked MissileProjectile::UpdateImpl (vtable slot {:#x})", slot);
    }

    void OnMainThreadFrame(RE::PlayerCharacter* a_player) {
        g_mainThread = std::this_thread::get_id();
        if (!g_waiting.exchange(false) || !a_player) return;
        std::string notice;
        {
            std::lock_guard l(g_lock);
            notice.swap(g_noticeToShow);
        }
        if (!notice.empty() && Config::Get().notifyNoBody) RE::SendHUDMessage::ShowHUDMessage(notice.c_str());
        // Take the waiting projectiles' spells out, choose without holding the lock (it walks the world), put back.
        std::vector<std::pair<RE::Projectile*, RE::MagicItem*>> waiting;
        {
            std::lock_guard l(g_lock);
            for (auto& [proj, f] : g_flights)
                if (!f.decided) waiting.emplace_back(proj, f.spell);
        }
        for (auto& [proj, spell] : waiting) {
            std::string report, instantNotice;
            const auto choice = World::ChooseCorpse(a_player, spell, &report, &instantNotice);
            logger::info("Cast \"{}\" (instant): {}", spell->GetName(), report.empty() ? "mod off" : report);
            if (!instantNotice.empty() && Config::Get().notifyNoBody) RE::SendHUDMessage::ShowHUDMessage(instantNotice.c_str());
            std::lock_guard l(g_lock);
            if (auto it = g_flights.find(proj); it != g_flights.end() && !it->second.decided)
                Apply(it->second, choice ? choice->target : RE::ActorHandle{}, choice && choice->manual);
        }
    }

    void RememberChoice(RE::MagicItem* a_item, const std::optional<World::Choice>& a_choice, std::string a_report,
                        std::string a_notice) {
        std::lock_guard l(g_lock);
        g_remembered.item = a_item;
        g_remembered.target = a_choice ? a_choice->target : RE::ActorHandle{};
        g_remembered.manual = a_choice && a_choice->manual;
        g_remembered.report = a_report.empty() ? "mod off" : std::move(a_report);
        g_remembered.notice = std::move(a_notice);
        g_remembered.at = Clock::now();
    }
}
