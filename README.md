# Talky C++

C++ rewrite of Talky: Volcengine streaming ASR/TTS for Linux desktop voice input.

## Dependencies

CMake fetches IXWebSocket, nlohmann/json, CLI11, dr_wav, and PortAudio when system packages are unavailable. System libraries still required:

- C++20 compiler
- CMake 3.24+
- OpenSSL
- zlib
- Optional runtime tools for desktop/TTS playback: `xclip`, `xdotool`, `ffplay`

## Build

```bash
cmake -S . -B build
cmake --build build
```

## Configuration

Copy `.env.example` to `.env` and fill in Volcengine credentials:

```bash
cp .env.example .env
$EDITOR .env
```

## Usage

```bash
build/talky file hello.wav
build/talky mic 5
build/talky daemon
build/talky start
build/talky stop
build/talky tts "你好" -o out.mp3
build/talky tts --play "你好"
echo "text" | build/talky tts -
```

`file` mode requires 16kHz / mono / 16-bit WAV input. `start` / `stop` use `$XDG_RUNTIME_DIR/talky.{sock,pid,log}` or `/tmp` when `XDG_RUNTIME_DIR` is unset.
