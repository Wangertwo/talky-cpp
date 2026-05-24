#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace talky
{
    struct TtsOptions
    {
        std::string appid_;
        std::string token_;
        std::string resource_;
        std::string endpoint_;
        std::string speaker_;
        std::string format_;
        int rate_ = 24000;
        std::optional<std::filesystem::path> output_;
        bool play_ = false;
    };

    void RunTts(std::string const& text, TtsOptions const& options);
} // namespace talky
