#pragma once

#include <iosfwd>
#include <string>
#include <vector>

namespace talky
{
    struct AsrCredentials
    {
        std::string appid_;
        std::string token_;
        std::string resource_;
        std::string endpoint_;
    };

    std::string RunAsr(AsrCredentials const& credentials, std::vector<std::string> const& chunks,
                       std::ostream& progress);
} // namespace talky
