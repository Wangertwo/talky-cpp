#include "asr_client.hpp"
#include "asr_protocol.hpp"
#include <chrono>
#include <condition_variable>
#include <iomanip>
#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXWebSocket.h>
#include <ixwebsocket/IXWebSocketHttpHeaders.h>
#include <ixwebsocket/IXWebSocketMessage.h>
#include <ixwebsocket/IXWebSocketMessageType.h>
#include <mutex>
#include <ostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <thread>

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

        std::string ExtractText(nlohmann::json const& body)
        {
            if (!body.contains("result"))
            {
                return {};
            }
            auto const& result = body.at("result");
            if (result.is_object())
            {
                return result.value("text", "");
            }
            if (result.is_array() && !result.empty() && result.front().is_object())
            {
                return result.front().value("text", "");
            }
            return {};
        }
    } // namespace

    std::string RunAsr(AsrCredentials const& credentials, std::vector<std::string> const& chunks,
                       std::ostream& progress)
    {
        ix::initNetSystem();
        ix::WebSocket ws;
        ws.setUrl(credentials.endpoint_);
        ix::WebSocketHttpHeaders headers;
        headers["X-Api-App-Key"] = credentials.appid_;
        headers["X-Api-Access-Key"] = credentials.token_;
        headers["X-Api-Resource-Id"] = credentials.resource_;
        headers["X-Api-Request-Id"] = RandomId();
        headers["X-Api-Connect-Id"] = RandomId();
        ws.setExtraHeaders(headers);

        std::mutex mutex;
        std::condition_variable cv;
        bool open = false;
        bool done = false;
        std::string error;
        std::string last_text;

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
                        auto const parsed = ParseAsrFrame(msg->str);
                        if (parsed.error_)
                        {
                            std::lock_guard lock(mutex);
                            error = "server error " + std::to_string(parsed.error_code_) + ": " +
                                    parsed.error_message_;
                            done = true;
                            cv.notify_all();
                            return;
                        }
                        auto const text = ExtractText(parsed.body_);
                        if (!text.empty())
                        {
                            {
                                std::lock_guard lock(mutex);
                                last_text = text;
                            }
                            progress << "\r\033[K" << text << std::flush;
                        }
                        if ((parsed.has_sequence_ && parsed.sequence_ < 0) ||
                            ((parsed.flags_ & 0b0010) != 0))
                        {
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

        ws.sendBinary(BuildAsrConfigFrame());
        for (size_t i = 0; i < chunks.size(); ++i)
        {
            ws.sendBinary(BuildAsrAudioFrame(chunks[i], i + 1 == chunks.size()));
            std::this_thread::sleep_for(std::chrono::milliseconds(kChunkMs));
        }
        if (chunks.empty())
        {
            ws.sendBinary(BuildAsrAudioFrame(std::string("\0\0", 2), true));
        }

        {
            std::unique_lock lock(mutex);
            cv.wait_for(lock, std::chrono::seconds(20), [&] { return done; });
            if (!error.empty())
            {
                ws.stop();
                throw std::runtime_error(error);
            }
        }
        ws.stop();
        progress << '\n' << std::flush;
        return last_text;
    }
} // namespace talky
