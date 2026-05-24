#pragma once

#include <filesystem>

namespace talky
{
    struct RuntimePaths
    {
        std::filesystem::path socket_;
        std::filesystem::path pid_;
        std::filesystem::path log_;
    };

    RuntimePaths GetRuntimePaths();
} // namespace talky
