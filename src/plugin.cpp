/*
 * Necromancy Aim Fix (Corpse Aim) - Copyright (C) 2026 BiyasForge
 *
 * This program is free software: you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free Software
 * Foundation, either version 3 of the License, or (at your option) any later
 * version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT ANY
 * WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
 * PARTICULAR PURPOSE. See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program (LICENSE.txt). If not, see <https://www.gnu.org/licenses/>.
 */

#include "Compat.h"
#include "Config.h"
#include "Preview.h"
#include "Redirect.h"
#include "Spells.h"

namespace {
    void InitLogger() {
        auto path = SKSE::log::log_directory();
        if (!path) return;
        *path /= "CorpseAim.log";
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
        auto log = std::make_shared<spdlog::logger>("CorpseAim", std::move(sink));
        log->set_level(spdlog::level::info);
        log->flush_on(spdlog::level::debug);
        spdlog::set_default_logger(std::move(log));
    }

    void OnDataLoaded() {
        Config::Load();
        Compat::LogLoadOrder();
        Spells::Init();
        Redirect::Install();
        Preview::Install();
        logger::info("Necromancy Aim Fix ready");
    }

    void MessageHandler(SKSE::MessagingInterface::Message* a_msg) {
        if (a_msg->type == SKSE::MessagingInterface::kDataLoaded) OnDataLoaded();
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse) {
    InitLogger();
    SKSE::Init(a_skse);
    const auto ver = a_skse->RuntimeVersion();
    logger::info("Necromancy Aim Fix (CorpseAim) loaded on Skyrim {}.{}.{}{}", ver.major(), ver.minor(), ver.patch(), REL::Module::IsVR() ? " VR" : "");
    SKSE::GetMessagingInterface()->RegisterListener(MessageHandler);
    return true;
}
