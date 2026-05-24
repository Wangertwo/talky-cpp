#pragma once

#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>

namespace talky
{
    constexpr uint32_t kEventTtsSentenceStart = 350;
    constexpr uint32_t kEventTtsSentenceEnd = 351;
    constexpr uint32_t kEventTtsResponse = 352;
    constexpr uint32_t kEventSessionFinished = 152;
    constexpr uint32_t kEventConnectionFinished = 52;

    struct TtsFrame
    {
        bool error_ = false;
        uint32_t error_code_ = 0;
        std::string error_message_;
        uint32_t event_ = 0;
        uint8_t message_type_ = 0;
        std::string session_;
        std::string audio_;
        nlohmann::json body_ = nlohmann::json::object();
        std::string raw_;
    };

    std::string BuildTtsSendTextFrame(std::string const& speaker, std::string const& text,
                                      std::string const& format, int rate);
    TtsFrame ParseTtsFrame(std::string const& data);
} // namespace talky
