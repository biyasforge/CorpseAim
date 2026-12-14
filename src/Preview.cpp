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
        float g_sinceGlow = 0.0f;
        RE::ActorHandle g_lastTarget;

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
            g_sinceGlow += a_delta;
            if (g_sinceCheck < s.previewInterval) return;
            g_sinceCheck = 0.0f;
            auto* item = ChargedRaiseSpell(a_player);
            if (!item) {
                g_lastTarget = {};
                return;
            }
            // The choice is made here, on the main thread, and handed to the projectile when you release.
            std::string report, notice;
            auto choice = World::ChooseCorpse(a_player, item, &report, &notice);
            Redirect::RememberChoice(item, choice, std::move(report), std::move(notice));
            if (!s.preview || !g_shader || !choice) return;
            auto body = choice->target.get();
            if (!body) return;
            // One glow per body, renewed before it fades: no stacking.
            const float glow = std::max(0.4f, s.previewInterval * 3.0f);
            if (choice->target != g_lastTarget || g_sinceGlow > glow * 0.75f) {
                body->ApplyEffectShader(g_shader, glow);
                g_lastTarget = choice->target;
                g_sinceGlow = 0.0f;
            }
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
