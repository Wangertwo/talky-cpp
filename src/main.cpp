#include "asr_client.hpp"
#include "asr_protocol.hpp"
#include "audio_input.hpp"
#include "env.hpp"
#include "ime_daemon.hpp"
#include "tts_client.hpp"
#include "wav_reader.hpp"
#include <CLI/CLI.hpp>
#include <chrono>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>

namespace
{
    talky::AsrCredentials ReadAsrCredentials()
    {
        return {
            talky::RequireEnv("VOLC_APPID"),
            talky::RequireEnv("VOLC_TOKEN"),
            talky::RequireEnv("VOLC_RESOURCE"),
            talky::GetEnvOr("VOLC_ENDPOINT",
                            "wss://openspeech.bytedance.com/api/v3/sauc/bigmodel_async"),
        };
    }

    std::string ReadAllStdin()
    {
        return {std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>()};
    }

    std::filesystem::path DefaultTtsOutput(std::string const& format)
    {
        static std::map<std::string, std::string> const exts = {
            {"mp3", ".mp3"},
            {"wav", ".wav"},
            {"pcm", ".pcm"},
            {"ogg_opus", ".ogg"},
        };
        return "out" + exts.at(format);
    }
} // namespace

int main(int argc, char** argv)
{
    try
    {
        auto const exe = std::filesystem::absolute(argv[0]);
        talky::LoadDotEnv(std::filesystem::current_path() / ".env");
        talky::LoadDotEnv(exe.parent_path() / ".env");

        CLI::App app{"Talky C++"};
        app.require_subcommand(1);

        std::string file_path;
        auto* file = app.add_subcommand("file", "transcribe 16kHz mono 16-bit WAV");
        file->add_option("wav", file_path)->required();
        file->callback(
            [&]
            {
                talky::RunAsr(ReadAsrCredentials(),
                              talky::ReadWavChunks(file_path, talky::kChunkSamples), std::cout);
            });

        double mic_seconds = 0;
        auto* mic = app.add_subcommand("mic", "record microphone for N seconds");
        mic->add_option("seconds", mic_seconds)->required();
        mic->callback(
            [&]
            {
                auto const duration =
                    std::chrono::milliseconds(static_cast<int>(mic_seconds * 1000));
                talky::RunAsr(ReadAsrCredentials(), talky::RecordMicChunks(duration, nullptr),
                              std::cout);
            });

        app.add_subcommand("daemon", "record until signal")
            ->callback([] { talky::RunSignalDaemon(); });
        app.add_subcommand("start", "start hold-to-talk daemon")
            ->callback([&] { talky::StartImeDaemon(exe); });
        app.add_subcommand("stop", "stop hold-to-talk daemon and inject text")
            ->callback([] { talky::StopImeDaemon(); });
        app.add_subcommand("_ime-daemon", "internal daemon")
            ->callback([] { talky::RunImeDaemon(); });

        std::string tts_text;
        std::optional<std::string> tts_output_arg;
        bool tts_play = false;
        std::string tts_speaker =
            talky::GetEnvOr("VOLC_TTS_SPEAKER", "zh_female_shuangkuaisisi_uranus_bigtts");
        std::string tts_format = "mp3";
        int tts_rate = 24000;
        auto* tts = app.add_subcommand("tts", "synthesize text");
        tts->add_option("text", tts_text, "text to speak, or '-' for stdin")->required();
        tts->add_option("-o,--output", tts_output_arg);
        tts->add_flag("--play", tts_play);
        tts->add_option("--speaker", tts_speaker);
        tts->add_option("--format", tts_format)
            ->check(CLI::IsMember({"mp3", "wav", "pcm", "ogg_opus"}));
        tts->add_option("--rate", tts_rate);
        tts->callback(
            [&]
            {
                auto text = tts_text == "-" ? ReadAllStdin() : tts_text;
                while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
                {
                    text.pop_back();
                }
                if (text.empty())
                {
                    throw std::runtime_error("empty text");
                }
                talky::TtsOptions options;
                options.appid_ = talky::RequireEnv("VOLC_APPID");
                options.token_ = talky::RequireEnv("VOLC_TOKEN");
                options.resource_ = talky::GetEnvOr("VOLC_TTS_RESOURCE", "seed-tts-2.0");
                options.endpoint_ =
                    talky::GetEnvOr("VOLC_TTS_ENDPOINT", "wss://openspeech.bytedance.com/api/v3/"
                                                         "tts/unidirectional/stream");
                options.speaker_ = tts_speaker;
                options.format_ = tts_format;
                options.rate_ = tts_rate;
                options.play_ = tts_play;
                if (tts_output_arg)
                {
                    options.output_ = *tts_output_arg;
                }
                else if (!tts_play)
                {
                    options.output_ = DefaultTtsOutput(tts_format);
                }
                talky::RunTts(text, options);
            });

        CLI11_PARSE(app, argc, argv);
        return 0;
    }
    catch (std::exception const& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
