#include "asr_protocol.hpp"
#include <cstring>
#include <stdexcept>
#include <zlib.h>

namespace talky
{
    namespace
    {
        constexpr unsigned char kHdrFullClient[] = {0x11, 0x10, 0x11, 0x00};
        constexpr unsigned char kHdrAudio[] = {0x11, 0x20, 0x01, 0x00};
        constexpr unsigned char kHdrAudioLast[] = {0x11, 0x22, 0x01, 0x00};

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

        int32_t ReadI32(std::string const& data, size_t& offset)
        {
            return static_cast<int32_t>(ReadU32(data, offset));
        }

        std::string GzipCompress(std::string const& input)
        {
            z_stream stream{};
            if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 + 16, 8,
                             Z_DEFAULT_STRATEGY) != Z_OK)
            {
                throw std::runtime_error("gzip init failed");
            }

            std::string output;
            output.resize(compressBound(input.size()));
            stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(input.data()));
            stream.avail_in = static_cast<uInt>(input.size());

            int result = Z_OK;
            while (true)
            {
                auto const old_size = output.size();
                stream.next_out = reinterpret_cast<Bytef*>(output.data() + stream.total_out);
                stream.avail_out = static_cast<uInt>(output.size() - stream.total_out);
                result = deflate(&stream, Z_FINISH);
                if (result != Z_OK)
                {
                    break;
                }
                if (stream.avail_out == 0)
                {
                    output.resize(old_size * 2);
                }
            }

            if (result != Z_STREAM_END)
            {
                deflateEnd(&stream);
                throw std::runtime_error("gzip compress failed");
            }
            output.resize(stream.total_out);
            deflateEnd(&stream);
            return output;
        }

        std::string GzipDecompress(std::string const& input)
        {
            z_stream stream{};
            if (inflateInit2(&stream, 15 + 16) != Z_OK)
            {
                throw std::runtime_error("gzip init failed");
            }

            std::string output(4096, '\0');
            stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(input.data()));
            stream.avail_in = static_cast<uInt>(input.size());

            int result = Z_OK;
            while (result == Z_OK)
            {
                stream.next_out = reinterpret_cast<Bytef*>(output.data() + stream.total_out);
                stream.avail_out = static_cast<uInt>(output.size() - stream.total_out);
                result = inflate(&stream, Z_NO_FLUSH);
                if (result == Z_OK && stream.avail_out == 0)
                {
                    output.resize(output.size() * 2);
                }
            }

            if (result != Z_STREAM_END)
            {
                inflateEnd(&stream);
                throw std::runtime_error("gzip decompress failed");
            }
            output.resize(stream.total_out);
            inflateEnd(&stream);
            return output;
        }

        std::string BuildFrame(unsigned char const header[4], std::string const& payload)
        {
            auto const compressed = GzipCompress(payload);
            std::string frame(reinterpret_cast<char const*>(header), 4);
            AppendU32(frame, static_cast<uint32_t>(compressed.size()));
            frame += compressed;
            return frame;
        }
    } // namespace

    std::string BuildAsrConfigFrame()
    {
        nlohmann::json payload = {
            {"user", {{"uid", "talky-linux"}, {"platform", "Linux"}}},
            {"audio",
             {{"format", "pcm"},
              {"codec", "raw"},
              {"rate", kSampleRate},
              {"bits", 16},
              {"channel", 1}}},
            {"request",
             {{"model_name", "bigmodel"},
              {"enable_itn", true},
              {"enable_punc", true},
              {"enable_ddc", false},
              {"show_utterances", true},
              {"result_type", "single"}}},
        };
        return BuildFrame(kHdrFullClient, payload.dump());
    }

    std::string BuildAsrAudioFrame(std::string const& pcm, bool last)
    {
        return BuildFrame(last ? kHdrAudioLast : kHdrAudio, pcm);
    }

    AsrResponse ParseAsrFrame(std::string const& data)
    {
        if (data.size() < 8)
        {
            throw std::runtime_error("short websocket frame");
        }

        AsrResponse response;
        auto const message_type = static_cast<uint8_t>(data[1]) >> 4;
        response.flags_ = static_cast<uint8_t>(data[1]) & 0x0F;
        auto const compressed = (static_cast<uint8_t>(data[2]) & 0x0F) == 0x01;
        size_t offset = 4;

        if (message_type == 0x0F)
        {
            response.error_ = true;
            response.error_code_ = ReadU32(data, offset);
            auto const size = ReadU32(data, offset);
            if (offset + size > data.size())
            {
                throw std::runtime_error("short error payload");
            }
            auto body = data.substr(offset, size);
            if (compressed || (body.size() >= 2 && static_cast<unsigned char>(body[0]) == 0x1F &&
                               static_cast<unsigned char>(body[1]) == 0x8B))
            {
                body = GzipDecompress(body);
            }
            response.error_message_ = body;
            return response;
        }

        if ((response.flags_ & 0x01) != 0)
        {
            response.sequence_ = ReadI32(data, offset);
            response.has_sequence_ = true;
        }
        auto const size = ReadU32(data, offset);
        if (offset + size > data.size())
        {
            throw std::runtime_error("short response payload");
        }
        auto body = data.substr(offset, size);
        if (compressed)
        {
            body = GzipDecompress(body);
        }
        if (!body.empty())
        {
            response.body_ = nlohmann::json::parse(body);
        }
        return response;
    }
} // namespace talky
