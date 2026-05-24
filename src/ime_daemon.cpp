#include "ime_daemon.hpp"
#include "asr_client.hpp"
#include "audio_input.hpp"
#include "env.hpp"
#include "paths.hpp"
#include "scoped_resource.hpp"
#include "text_injector.hpp"
#include <atomic>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <thread>
#include <unistd.h>

namespace talky
{
    namespace
    {
        std::atomic_bool g_stop = false;

        void SignalStop(int)
        {
            g_stop.store(true);
        }

        bool DaemonAlive(std::filesystem::path const& pid_path)
        {
            std::ifstream in(pid_path);
            pid_t pid = 0;
            in >> pid;
            return pid > 0 && kill(pid, 0) == 0;
        }

        AsrCredentials ReadAsrCredentials()
        {
            return {
                RequireEnv("VOLC_APPID"),
                RequireEnv("VOLC_TOKEN"),
                RequireEnv("VOLC_RESOURCE"),
                GetEnvOr("VOLC_ENDPOINT",
                         "wss://openspeech.bytedance.com/api/v3/sauc/bigmodel_async"),
            };
        }

        sockaddr_un MakeSocketAddress(std::filesystem::path const& socket_path)
        {
            sockaddr_un addr{};
            addr.sun_family = AF_UNIX;
            auto const path = socket_path.string();
            if (path.size() >= sizeof(addr.sun_path))
            {
                throw std::runtime_error("socket path too long");
            }
            std::strncpy(addr.sun_path, path.c_str(), sizeof(addr.sun_path) - 1);
            return addr;
        }

        ScopedFd CreateServerSocket(std::filesystem::path const& socket_path)
        {
            std::filesystem::remove(socket_path);
            ScopedFd fd(socket(AF_UNIX, SOCK_STREAM, 0));
            if (!fd)
            {
                throw std::runtime_error("socket failed");
            }
            auto addr = MakeSocketAddress(socket_path);
            if (bind(fd.Get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 ||
                listen(fd.Get(), 1) != 0)
            {
                throw std::runtime_error("bind/listen failed");
            }
            return fd;
        }

        void SendAll(int fd, std::string const& payload)
        {
            size_t sent = 0;
            while (sent < payload.size())
            {
                ssize_t const n = send(fd, payload.data() + sent, payload.size() - sent, 0);
                if (n <= 0)
                {
                    throw std::runtime_error("socket send failed");
                }
                sent += static_cast<size_t>(n);
            }
        }
    } // namespace

    void RunSignalDaemon()
    {
        std::signal(SIGTERM, SignalStop);
        std::signal(SIGINT, SignalStop);
        auto const text =
            RunAsr(ReadAsrCredentials(), RecordMicChunks(std::nullopt, &g_stop), std::cerr);
        std::cout << text << '\n';
    }

    void RunImeDaemon()
    {
        auto const paths = GetRuntimePaths();
        std::filesystem::create_directories(paths.socket_.parent_path());
        auto server = CreateServerSocket(paths.socket_);
        g_stop.store(false);

        std::string final_text;
        std::exception_ptr error;
        std::thread worker(
            [&]
            {
                try
                {
                    final_text = RunAsr(ReadAsrCredentials(),
                                        RecordMicChunks(std::nullopt, &g_stop), std::cerr);
                }
                catch (...)
                {
                    error = std::current_exception();
                }
            });

        ScopedFd client(accept(server.Get(), nullptr, nullptr));
        g_stop.store(true);
        if (worker.joinable())
        {
            worker.join();
        }
        if (client)
        {
            SendAll(client.Get(), error ? "\n" : final_text + "\n");
        }
        std::filesystem::remove(paths.socket_);
        if (error)
        {
            std::rethrow_exception(error);
        }
    }

    void StartImeDaemon(std::filesystem::path const& executable)
    {
        auto const paths = GetRuntimePaths();
        if (DaemonAlive(paths.pid_))
        {
            return;
        }
        std::filesystem::remove(paths.pid_);
        std::filesystem::remove(paths.socket_);

        pid_t const pid = fork();
        if (pid < 0)
        {
            throw std::runtime_error("fork failed");
        }
        if (pid > 0)
        {
            return;
        }

        setsid();
        ScopedFd log(open(paths.log_.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0600));
        ScopedFd devnull(open("/dev/null", O_RDONLY));
        if (devnull)
        {
            dup2(devnull.Get(), STDIN_FILENO);
        }
        if (log)
        {
            dup2(log.Get(), STDOUT_FILENO);
            dup2(log.Get(), STDERR_FILENO);
        }
        std::filesystem::create_directories(paths.pid_.parent_path());
        std::ofstream(paths.pid_) << getpid() << '\n';
        execl(executable.c_str(), executable.c_str(), "_ime-daemon", nullptr);
        _exit(127);
    }

    void StopImeDaemon()
    {
        auto const paths = GetRuntimePaths();
        ScopedFd fd(socket(AF_UNIX, SOCK_STREAM, 0));
        if (!fd)
        {
            return;
        }
        auto addr = MakeSocketAddress(paths.socket_);
        if (connect(fd.Get(), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0)
        {
            return;
        }

        std::string text;
        char buffer[4096];
        while (true)
        {
            ssize_t const n = recv(fd.Get(), buffer, sizeof(buffer), 0);
            if (n <= 0)
            {
                break;
            }
            text.append(buffer, static_cast<size_t>(n));
        }
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
        {
            text.pop_back();
        }
        for (char& ch : text)
        {
            if (ch == '\n')
            {
                ch = ' ';
            }
        }
        if (!text.empty())
        {
            InjectText(text);
        }
    }
} // namespace talky
