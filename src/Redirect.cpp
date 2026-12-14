#include "Redirect.h"
#include "Compat.h"
#include "Config.h"
#include "Spells.h"
#include "World.h"

namespace Redirect {
    namespace {
        struct Flight {
            RE::ActorHandle target;      // empty: looked at, left alone
            float lastLivingTime = 0.0f; // a smaller value later means the game reused this projectile's memory
            float age = 0.0f;
        };
        std::unordered_map<RE::Projectile*, Flight> g_flights;
        std::atomic<std::thread::id> g_mainThread{};
        bool g_warnedThread = false;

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

        void OnUpdate(RE::Projectile* a_proj, float a_delta) {
            auto& rt = a_proj->GetProjectileRuntimeData();
            auto it = g_flights.find(a_proj);
            if (it != g_flights.end() && rt.livingTime < it->second.lastLivingTime) {
                g_flights.erase(it);   // same address, new projectile
                it = g_flights.end();
            }
            if (it == g_flights.end()) {
                auto* player = RE::PlayerCharacter::GetSingleton();
                if (!player || rt.shooter.get().get() != player || !Spells::IsRaiseSpell(rt.spell)) return;
                if (const auto main = g_mainThread.load(); main != std::thread::id{} && main != std::this_thread::get_id() &&
                                                           !g_warnedThread) {
                    g_warnedThread = true;
                    logger::warn("Projectile update ran off the main thread: world scan may be unsafe here (please report)");
                }
                Prune();
                Flight f;
                if (auto choice = World::ChooseCorpse(player, rt.spell); choice && !choice->manual) {
                    if (auto body = choice->target.get()) {
                        f.target = choice->target;
                        rt.desiredTarget = body->GetHandle();
                        Steer(a_proj, body.get(), 1.0f);
                        if (Config::Verbose())
                            logger::debug("\"{}\" -> {} (level {})", rt.spell->GetName(), body->GetDisplayFullName(),
                                body->GetLevel());
                    }
                }
                it = g_flights.emplace(a_proj, f).first;
            }
            auto& f = it->second;
            f.age += a_delta;
            f.lastLivingTime = rt.livingTime;
            const auto& s = Config::Get();
            if (!s.steer || f.age > s.steerSeconds || !f.target) return;
            auto body = f.target.get();
            if (!body || !body->IsDead()) return;
            Steer(a_proj, body.get(), s.steerStrength);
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

    void SetMainThread(std::thread::id a_id) { g_mainThread.store(a_id); }
}
