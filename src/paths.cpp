#include "paths.hpp"
#include "env.hpp"

namespace talky
{
    RuntimePaths GetRuntimePaths()
    {
        auto const base = std::filesystem::path(GetEnvOr("XDG_RUNTIME_DIR", "/tmp"));
        return {base / "talky.sock", base / "talky.pid", base / "talky.log"};
    }
} // namespace talky
