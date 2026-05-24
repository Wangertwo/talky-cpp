#pragma once

#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

namespace talky
{
    constexpr int kSampleRate = 16000;
    constexpr int kChunkMs = 100;
    constexpr int kChunkSamples = kSampleRate * kChunkMs / 1000;

    struct AsrResponse
    {
        bool error_ = false;
        uint32_t error_code_ = 0;
        std::string error_message_;
        int32_t sequence_ = 0;
        bool has_sequence_ = false;
        uint8_t flags_ = 0;
        nlohmann::json body_ = nlohmann::json::object();
    };

    std::string BuildAsrConfigFrame();
    std::string BuildAsrAudioFrame(std::string const& pcm, bool last);
    AsrResponse ParseAsrFrame(std::string const& data);
} // namespace talky
