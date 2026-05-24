#pragma once

#include <atomic>
#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace talky
{
    std::vector<std::string> RecordMicChunks(std::optional<std::chrono::milliseconds> duration,
                                             std::atomic_bool* stop);
}
