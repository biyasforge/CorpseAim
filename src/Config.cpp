#include "Config.h"

namespace Config {
    namespace {
        ca::Settings g_settings;
        const std::filesystem::path kPath = "Data/SKSE/Plugins/CorpseAim.ini";
    }

    void Load() {
        std::error_code ec;
        if (!std::filesystem::exists(kPath, ec)) {
            std::ofstream out(kPath, std::ios::binary);
            out << ca::WriteIni(g_settings);
            logger::info("CorpseAim.ini was missing: wrote one with the defaults");
            return;
        }
        std::ifstream in(kPath, std::ios::binary);
        std::stringstream buf;
        buf << in.rdbuf();
        auto result = ca::ParseIni(buf.str());
        g_settings = std::move(result.settings);
        for (const auto& w : result.warnings) logger::warn("CorpseAim.ini: {}", w);
        const auto& r = g_settings.rules;
        logger::info("Settings: {} | mode {} (fallback {}) | range {:.0f} | cone {:.0f} deg | line of sight {} | combat only {} | steer {} | preview {}",
            g_settings.enabled ? "on" : "OFF", ca::ToString(r.mode), ca::ToString(r.fallback), r.maxRange, r.coneDegrees,
            r.requireLineOfSight, g_settings.onlyInCombat, g_settings.steer, g_settings.preview);
        spdlog::set_level(g_settings.logLevel >= 2 ? spdlog::level::debug :
                          g_settings.logLevel == 0 ? spdlog::level::err : spdlog::level::info);
    }

    const ca::Settings& Get() { return g_settings; }
    bool Verbose() { return g_settings.logLevel >= 2; }
}
