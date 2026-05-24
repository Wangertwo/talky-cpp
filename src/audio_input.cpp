#include "audio_input.hpp"
#include "asr_protocol.hpp"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <portaudio.h>
#include <stdexcept>

namespace talky
{
    namespace
    {
        struct AudioQueue
        {
            std::mutex mutex_;
            std::condition_variable cv_;
            std::deque<std::string> chunks_;
        };

        void CheckPa(PaError error, char const* action)
        {
            if (error != paNoError)
            {
                throw std::runtime_error(std::string(action) + ": " + Pa_GetErrorText(error));
            }
        }

        class PortAudioSystem
        {
        public:
            PortAudioSystem()
            {
                CheckPa(Pa_Initialize(), "PortAudio init failed");
            }

            ~PortAudioSystem()
            {
                Pa_Terminate();
            }

            PortAudioSystem(PortAudioSystem const&) = delete;
            PortAudioSystem& operator=(PortAudioSystem const&) = delete;
        };

        class InputStream
        {
        public:
            explicit InputStream(AudioQueue& queue)
            {
                CheckPa(Pa_OpenDefaultStream(&stream_, 1, 0, paInt16, kSampleRate, kChunkSamples,
                                             Callback, &queue),
                        "PortAudio open failed");
                CheckPa(Pa_StartStream(stream_), "PortAudio start failed");
            }

            ~InputStream()
            {
                if (stream_ != nullptr)
                {
                    Pa_StopStream(stream_);
                    Pa_CloseStream(stream_);
                }
            }

            InputStream(InputStream const&) = delete;
            InputStream& operator=(InputStream const&) = delete;

        private:
            static int Callback(void const* input, void*, unsigned long frame_count,
                                PaStreamCallbackTimeInfo const*, PaStreamCallbackFlags, void* user)
            {
                auto* queue = static_cast<AudioQueue*>(user);
                if (input != nullptr && frame_count > 0)
                {
                    std::string chunk(reinterpret_cast<char const*>(input),
                                      static_cast<size_t>(frame_count) * sizeof(int16_t));
                    {
                        std::lock_guard lock(queue->mutex_);
                        queue->chunks_.push_back(std::move(chunk));
                    }
                    queue->cv_.notify_one();
                }
                return paContinue;
            }

            PaStream* stream_ = nullptr;
        };
    } // namespace

    std::vector<std::string> RecordMicChunks(std::optional<std::chrono::milliseconds> duration,
                                             std::atomic_bool* stop)
    {
        PortAudioSystem port_audio;
        AudioQueue queue;
        InputStream stream(queue);

        std::vector<std::string> out;
        auto const start = std::chrono::steady_clock::now();
        while (true)
        {
            if (stop != nullptr && stop->load())
            {
                break;
            }
            if (duration && std::chrono::steady_clock::now() - start >= *duration)
            {
                break;
            }

            std::unique_lock lock(queue.mutex_);
            queue.cv_.wait_for(lock, std::chrono::milliseconds(100),
                               [&] { return !queue.chunks_.empty(); });
            while (!queue.chunks_.empty())
            {
                out.push_back(std::move(queue.chunks_.front()));
                queue.chunks_.pop_front();
            }
        }

        return out;
    }
} // namespace talky
