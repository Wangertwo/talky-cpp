#include "env.hpp"
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <string>

namespace talky
{
    namespace
    {
        std::string Trim(std::string value)
        {
            auto const first = value.find_first_not_of(" \t\r\n");
            if (first == std::string::npos)
            {
                return {};
            }
            auto const last = value.find_last_not_of(" \t\r\n");
            value = value.substr(first, last - first + 1);
            if (value.size() >= 2 && ((value.front() == '"' && value.back() == '"') ||
                                      (value.front() == '\'' && value.back() == '\'')))
            {
                value = value.substr(1, value.size() - 2);
            }
            return value;
        }
    } // namespace

    void LoadDotEnv(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        if (!in)
        {
            return;
        }

        std::string line;
        while (std::getline(in, line))
        {
            line = Trim(line);
            if (line.empty() || line.front() == '#')
            {
                continue;
            }
            auto const eq = line.find('=');
            if (eq == std::string::npos)
            {
                continue;
            }
            auto const key = Trim(line.substr(0, eq));
            auto const value = Trim(line.substr(eq + 1));
            if (!key.empty() && std::getenv(key.c_str()) == nullptr)
            {
                setenv(key.c_str(), value.c_str(), 0);
            }
        }
    }

    std::optional<std::string> GetEnv(std::string const& key)
    {
        if (char const* value = std::getenv(key.c_str()))
        {
            return std::string(value);
        }
        return std::nullopt;
    }

    std::string RequireEnv(std::string const& key)
    {
        if (auto value = GetEnv(key))
        {
            return *value;
        }
        throw std::runtime_error("missing env: " + key);
    }

    std::string GetEnvOr(std::string const& key, std::string fallback)
    {
        if (auto value = GetEnv(key))
        {
            return *value;
        }
        return fallback;
    }
} // namespace talky
