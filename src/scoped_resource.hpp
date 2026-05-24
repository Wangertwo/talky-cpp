#pragma once

#include <cstdio>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <utility>

namespace talky
{
    class ScopedFd
    {
    public:
        explicit ScopedFd(int fd = -1) : fd_(fd) {}

        ~ScopedFd()
        {
            if (fd_ >= 0)
            {
                close(fd_);
            }
        }

        ScopedFd(ScopedFd const&) = delete;
        ScopedFd& operator=(ScopedFd const&) = delete;

        ScopedFd(ScopedFd&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}

        ScopedFd& operator=(ScopedFd&& other) noexcept
        {
            if (this != &other)
            {
                Reset(std::exchange(other.fd_, -1));
            }
            return *this;
        }

        int Get() const
        {
            return fd_;
        }

        explicit operator bool() const
        {
            return fd_ >= 0;
        }

        int Release()
        {
            return std::exchange(fd_, -1);
        }

        void Reset(int fd = -1)
        {
            if (fd_ >= 0)
            {
                close(fd_);
            }
            fd_ = fd;
        }

    private:
        int fd_ = -1;
    };

    class ScopedPipe
    {
    public:
        ScopedPipe(std::string const& command, char const* mode)
            : pipe_(popen(command.c_str(), mode))
        {
            if (pipe_ == nullptr)
            {
                throw std::runtime_error("failed to run command: " + command);
            }
        }

        ~ScopedPipe()
        {
            if (pipe_ != nullptr)
            {
                pclose(pipe_);
            }
        }

        ScopedPipe(ScopedPipe const&) = delete;
        ScopedPipe& operator=(ScopedPipe const&) = delete;

        ScopedPipe(ScopedPipe&& other) noexcept : pipe_(std::exchange(other.pipe_, nullptr)) {}

        ScopedPipe& operator=(ScopedPipe&& other) noexcept
        {
            if (this != &other)
            {
                Close();
                pipe_ = std::exchange(other.pipe_, nullptr);
            }
            return *this;
        }

        FILE* Get() const
        {
            return pipe_;
        }

        int Close()
        {
            FILE* pipe = std::exchange(pipe_, nullptr);
            return pipe == nullptr ? 0 : pclose(pipe);
        }

    private:
        FILE* pipe_ = nullptr;
    };
} // namespace talky
