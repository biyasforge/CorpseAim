#include "Preview.h"
#include "Compat.h"
#include "Config.h"
#include "Redirect.h"
#include "Spells.h"
#include "World.h"

namespace Preview {
    namespace {
        RE::TESEffectShader* g_shader = nullptr;
        float g_sinceCheck = 0.0f;
        // Bodies glowing now, by handle, with when their glow was last renewed (renewed before it fades: no stacking).
        std::unordered_map<std::uint32_t, std::chrono::steady_clock::time_point> g_glowing;

        bool Charging(RE::MagicCaster* a_caster) {
            using S = RE::MagicCaster::State;
            const auto st = a_caster->state.get();
            return st == S::kUnk02 || st == S::kCharging || st == S::kReady;
        }

        RE::MagicItem* ChargedRaiseSpell(RE::PlayerCharacter* a_player) {
            for (auto src : { RE::MagicSystem::CastingSource::kRightHand, RE::MagicSystem::CastingSource::kLeftHand }) {
                auto* caster = a_player->GetMagicCaster(src);
                if (caster && caster->currentSpell && Charging(caster) && Spells::IsRaiseSpell(caster->currentSpell))
                    return caster->currentSpell;
            }
            return nullptr;
        }

        void Tick(RE::PlayerCharacter* a_player, float a_delta) {
            const auto& s = Config::Get();
            g_sinceCheck += a_delta;
            if (g_sinceCheck < s.previewInterval) return;
            g_sinceCheck = 0.0f;
            auto* item = ChargedRaiseSpell(a_player);
            if (!item) {
                g_glowing.clear();   // glows fade out on their own
                return;
            }
            // The choice is made here, on the main thread, and handed to the projectile when you release.
            std::string report, notice;
            std::vector<RE::ActorHandle> raisable;
            auto choice = World::ChooseCorpse(a_player, item, &report, &notice, &raisable);
            Redirect::RememberChoice(item, choice, std::move(report), std::move(notice));
            if (!s.preview || !g_shader) return;
            // Every body the spell can raise glows, renewed before the glow fades.
            const float glow = std::max(0.4f, s.previewInterval * 3.0f);
            const auto now = std::chrono::steady_clock::now();
            const auto renewAfter = std::chrono::duration<float>(glow * 0.75f);
            std::unordered_map<std::uint32_t, std::chrono::steady_clock::time_point> next;
            for (const auto& h : raisable) {
                auto body = h.get();
                if (!body) continue;
                const auto key = h.native_handle();
                auto it = g_glowing.find(key);
                if (it != g_glowing.end() && now - it->second < renewAfter) {
                    next.emplace(key, it->second);
                    continue;
                }
                body->ApplyEffectShader(g_shader, glow);
                next.emplace(key, now);
            }
            g_glowing = std::move(next);
        }

        struct PlayerUpdate {
            static void Thunk(RE::PlayerCharacter* a_this, float a_delta) {
                _original(a_this, a_delta);
                Redirect::OnMainThreadFrame(a_this);
                Tick(a_this, a_delta);
            }
            static inline REL::Relocation<decltype(Thunk)> _original;
        };
    }

    void Install() {
        const auto& s = Config::Get();
        if (auto spec = ca::ParseFormSpec(s.previewShader)) {
            if (auto* dh = RE::TESDataHandler::GetSingleton())
                g_shader = dh->LookupForm<RE::TESEffectShader>(spec->localId, spec->plugin);
        }
        if (!g_shader) logger::warn("Preview shader {} not found: no glow (aiming still works)", s.previewShader);
        if (REL::Module::IsVR()) {
            logger::warn("VR: player update slot not verified for VR, so nothing can be aimed there yet");
            return;
        }
        REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_PlayerCharacter[0] };
        Compat::LogHookTarget("PlayerCharacter::Update", *reinterpret_cast<std::uintptr_t*>(vtbl.address() + 0xAD * sizeof(void*)));
        PlayerUpdate::_original = vtbl.write_vfunc(0xAD, PlayerUpdate::Thunk);
        logger::info("Hooked PlayerCharacter::Update for the preview glow");
    }
}
