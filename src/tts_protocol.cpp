#include "tts_protocol.hpp"
#include <stdexcept>

namespace talky
{
    namespace
    {
        constexpr unsigned char kHdrSendText[] = {0x11, 0x10, 0x10, 0x00};

        void AppendU32(std::string& out, uint32_t value)
        {
            out.push_back(static_cast<char>((value >> 24) & 0xFF));
            out.push_back(static_cast<char>((value >> 16) & 0xFF));
            out.push_back(static_cast<char>((value >> 8) & 0xFF));
            out.push_back(static_cast<char>(value & 0xFF));
        }

        uint32_t ReadU32(std::string const& data, size_t& offset)
        {
            if (offset + 4 > data.size())
            {
                throw std::runtime_error("short websocket frame");
            }
            auto const value =
                (static_cast<uint32_t>(static_cast<unsigned char>(data[offset])) << 24) |
                (static_cast<uint32_t>(static_cast<unsigned char>(data[offset + 1])) << 16) |
                (static_cast<uint32_t>(static_cast<unsigned char>(data[offset + 2])) << 8) |
                static_cast<uint32_t>(static_cast<unsigned char>(data[offset + 3]));
            offset += 4;
            return value;
        }
    } // namespace

    std::string BuildTtsSendTextFrame(std::string const& speaker, std::string const& text,
                                      std::string const& format, int rate)
    {
        nlohmann::json payload = {
            {"user", {{"uid", "talky-tts"}}},
            {"req_params",
             {{"text", text},
              {"speaker", speaker},
              {"audio_params", {{"format", format}, {"sample_rate", rate}}}}},
        };
        auto const body = payload.dump();
        std::string frame(reinterpret_cast<char const*>(kHdrSendText), 4);
        AppendU32(frame, static_cast<uint32_t>(body.size()));
        frame += body;
        return frame;
    }

    TtsFrame ParseTtsFrame(std::string const& data)
    {
        if (data.size() < 8)
        {
            throw std::runtime_error("short websocket frame");
        }

        TtsFrame frame;
        frame.message_type_ = static_cast<uint8_t>(data[1]) >> 4;
        size_t offset = 4;
        if (frame.message_type_ == 0b1111)
        {
            frame.error_ = true;
            frame.error_code_ = ReadU32(data, offset);
            auto const size = ReadU32(data, offset);
            if (offset + size > data.size())
            {
                throw std::runtime_error("short error payload");
            }
            frame.error_message_ = data.substr(offset, size);
            return frame;
        }

        frame.event_ = ReadU32(data, offset);
        auto const sid_len = ReadU32(data, offset);
        if (offset + sid_len > data.size())
        {
            throw std::runtime_error("short session id");
        }
        frame.session_ = data.substr(offset, sid_len);
        offset += sid_len;
        auto const payload_len = ReadU32(data, offset);
        if (offset + payload_len > data.size())
        {
            throw std::runtime_error("short payload");
        }
        auto const payload = data.substr(offset, payload_len);
        if (frame.message_type_ == 0b1011)
        {
            frame.audio_ = payload;
        }
        else if (!payload.empty())
        {
            try
            {
                frame.body_ = nlohmann::json::parse(payload);
            }
            catch (nlohmann::json::parse_error const&)
            {
                frame.raw_ = payload;
            }
        }
        return frame;
    }
} // namespace talky
