#include "tts_client.hpp"
#include "scoped_resource.hpp"
#include "tts_protocol.hpp"
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXWebSocket.h>
#include <ixwebsocket/IXWebSocketHttpHeaders.h>
#include <ixwebsocket/IXWebSocketMessage.h>
#include <ixwebsocket/IXWebSocketMessageType.h>
#include <mutex>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>

namespace talky
{
    namespace
    {
        std::string RandomId()
        {
            static thread_local std::mt19937_64 rng(std::random_device{}());
            std::ostringstream out;
            out << std::hex << std::setfill('0');
            for (int i = 0; i < 4; ++i)
            {
                out << std::setw(16) << rng();
            }
            return out.str();
        }
    } // namespace

    void RunTts(std::string const& text, TtsOptions const& options)
    {
        ix::initNetSystem();
        ix::WebSocket ws;
        ws.setUrl(options.endpoint_);
        ix::WebSocketHttpHeaders headers;
        headers["X-Api-App-Id"] = options.appid_;
        headers["X-Api-Access-Key"] = options.token_;
        headers["X-Api-Resource-Id"] = options.resource_;
        headers["X-Api-Request-Id"] = RandomId();
        ws.setExtraHeaders(headers);

        std::optional<ScopedPipe> player;
        if (options.play_)
        {
            std::string command = "ffplay -nodisp -autoexit -loglevel quiet";
            if (options.format_ == "pcm")
            {
                command += " -f s16le -ar " + std::to_string(options.rate_) + " -ac 1";
            }
            command += " -i -";
            player.emplace(command, "w");
        }

        std::mutex mutex;
        std::condition_variable cv;
        bool open = false;
        bool done = false;
        std::string error;
        std::string audio;
        int sentences = 0;

        ws.setOnMessageCallback(
            [&](ix::WebSocketMessagePtr const& msg)
            {
                try
                {
                    if (msg->type == ix::WebSocketMessageType::Open)
                    {
                        {
                            std::lock_guard lock(mutex);
                            open = true;
                        }
                        cv.notify_all();
                    }
                    else if (msg->type == ix::WebSocketMessageType::Error)
                    {
                        {
                            std::lock_guard lock(mutex);
                            error = msg->errorInfo.reason;
                            done = true;
                        }
                        cv.notify_all();
                    }
                    else if (msg->type == ix::WebSocketMessageType::Message)
                    {
                        auto const frame = ParseTtsFrame(msg->str);
                        if (frame.error_)
                        {
                            std::lock_guard lock(mutex);
                            error = "server error " + std::to_string(frame.error_code_) + ": " +
                                    frame.error_message_;
                            done = true;
                            cv.notify_all();
                            return;
                        }
                        if (frame.event_ == kEventTtsResponse)
                        {
                            if (!frame.audio_.empty())
                            {
                                {
                                    std::lock_guard lock(mutex);
                                    audio += frame.audio_;
                                }
                                if (player)
                                {
                                    if (fwrite(frame.audio_.data(), 1, frame.audio_.size(),
                                               player->Get()) != frame.audio_.size())
                                    {
                                        throw std::runtime_error("failed to write ffplay input");
                                    }
                                    fflush(player->Get());
                                }
                            }
                            std::cerr << "\rrecv " << audio.size() << " bytes" << std::flush;
                        }
                        else if (frame.event_ == kEventTtsSentenceStart)
                        {
                            if (frame.body_.contains("res_params") &&
                                frame.body_["res_params"].contains("text"))
                            {
                                ++sentences;
                            }
                        }
                        else if (frame.event_ == kEventSessionFinished)
                        {
                            if (frame.body_.contains("status_code") &&
                                frame.body_["status_code"] != 20'000'000)
                            {
                                std::lock_guard lock(mutex);
                                error = "session error: " + frame.body_.dump();
                            }
                            std::lock_guard lock(mutex);
                            done = true;
                            cv.notify_all();
                        }
                    }
                }
                catch (std::exception const& e)
                {
                    std::lock_guard lock(mutex);
                    error = e.what();
                    done = true;
                    cv.notify_all();
                }
            });

        ws.start();
        {
            std::unique_lock lock(mutex);
            if (!cv.wait_for(lock, std::chrono::seconds(10), [&] { return open || done; }))
            {
                ws.stop();
                throw std::runtime_error("websocket open timeout");
            }
            if (!error.empty())
            {
                ws.stop();
                throw std::runtime_error(error);
            }
        }
        ws.sendBinary(
            BuildTtsSendTextFrame(options.speaker_, text, options.format_, options.rate_));
        {
            std::unique_lock lock(mutex);
            cv.wait_for(lock, std::chrono::seconds(60), [&] { return done; });
            if (!error.empty())
            {
                ws.stop();
                throw std::runtime_error(error);
            }
        }
        ws.stop();

        if (player)
        {
            player->Close();
        }

        if (options.output_)
        {
            std::ofstream out(*options.output_, std::ios::binary);
            out.write(audio.data(), static_cast<std::streamsize>(audio.size()));
        }
        std::cerr << "\nrecv " << audio.size() << " bytes";
        if (options.output_)
        {
            std::cerr << " -> " << options.output_->string();
        }
        if (sentences > 0)
        {
            std::cerr << "  (" << sentences << " sentences)";
        }
        std::cerr << '\n';
    }
} // namespace talky
