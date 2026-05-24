#define DR_WAV_IMPLEMENTATION
#include "wav_reader.hpp"
#include "asr_protocol.hpp"
#include <dr_wav.h>
#include <stdexcept>

namespace talky
{
    std::vector<std::string> ReadWavChunks(std::filesystem::path const& path, size_t chunk_samples)
    {
        drwav wav;
        if (!drwav_init_file(&wav, path.c_str(), nullptr))
        {
            throw std::runtime_error("failed to open wav: " + path.string());
        }

        if (wav.sampleRate != kSampleRate || wav.channels != 1 || wav.bitsPerSample != 16)
        {
            drwav_uninit(&wav);
            throw std::runtime_error("need 16kHz/mono/16bit WAV");
        }

        std::vector<std::string> chunks;
        std::vector<int16_t> buffer(chunk_samples);
        while (true)
        {
            auto const read = drwav_read_pcm_frames_s16(&wav, chunk_samples, buffer.data());
            if (read == 0)
            {
                break;
            }
            chunks.emplace_back(reinterpret_cast<char const*>(buffer.data()),
                                static_cast<size_t>(read) * sizeof(int16_t));
        }
        drwav_uninit(&wav);
        return chunks;
    }
} // namespace talky
