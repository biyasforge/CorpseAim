#pragma once

namespace Config {
    // Reads Data\SKSE\Plugins\CorpseAim.ini (writes it with defaults when missing) and logs any warnings.
    void Load();
    const ca::Settings& Get();
    // Debug logging is on (iLogLevel = 2).
    bool Verbose();
}
