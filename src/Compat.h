#pragma once

namespace Compat {
    // Logs which related mods are loaded (DLLs and plugins) and what that means for Corpse Aim.
    void LogLoadOrder();
    // Logs which module currently owns a function we are about to hook: another mod's DLL there means we chain
    // through its hook instead of replacing it.
    void LogHookTarget(std::string_view a_what, std::uintptr_t a_address);
    bool IsLoaded(const wchar_t* a_dll);
}
