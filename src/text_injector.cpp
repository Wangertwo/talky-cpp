#include "text_injector.hpp"
#include "scoped_resource.hpp"
#include <cstdlib>
#include <stdexcept>

namespace talky
{
    namespace
    {
        void WriteSelection(char const* selection, std::string const& text)
        {
            std::string const command = std::string("xclip -selection ") + selection;
            ScopedPipe pipe(command, "w");
            if (fwrite(text.data(), 1, text.size(), pipe.Get()) != text.size())
            {
                throw std::runtime_error("failed to write xclip input");
            }
            if (pipe.Close() != 0)
            {
                throw std::runtime_error("xclip failed");
            }
        }
    } // namespace

    void InjectText(std::string const& text)
    {
        if (text.empty())
        {
            return;
        }
        WriteSelection("primary", text);
        WriteSelection("clipboard", text);
        if (std::system("xdotool key --clearmodifiers shift+Insert") != 0)
        {
            throw std::runtime_error("xdotool failed");
        }
    }
} // namespace talky
