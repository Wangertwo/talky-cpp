#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace talky
{
    std::vector<std::string> ReadWavChunks(std::filesystem::path const& path, size_t chunk_samples);
}
