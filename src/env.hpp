#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace talky
{
    void LoadDotEnv(std::filesystem::path const& path);
    std::optional<std::string> GetEnv(std::string const& key);
    std::string RequireEnv(std::string const& key);
    std::string GetEnvOr(std::string const& key, std::string fallback);
} // namespace talky
