#pragma once

#include <filesystem>

namespace talky
{
    void StartImeDaemon(std::filesystem::path const& executable);
    void StopImeDaemon();
    void RunImeDaemon();
    void RunSignalDaemon();
} // namespace talky
