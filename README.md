# Magneto

Magneto is an AI-powered studio designed for seamless, hands-free computer interaction. It leverages voice commands to interact with a user's system, using advanced audio processing, Voice Activity Detection (VAD), and Large Language Models (LLMs) via the Ollama API.

## 🚀 Features

- **Audio Recording and Transcription**: Transcribe selected microphone audio locally with whisper.cpp, either live or after manual recording.
- **Intelligent Voice Activity Detection (VAD)**: Uses RMS and Zero Crossing Rate (ZCR) to distinguish between speech and ambient noise, ensuring precise recording.
- **LLM Integration**: Sends completed live voice commands to a local Ollama model and displays its replies.
- **Local speech output**: Synthesizes replies in-process with audio.cpp and Kokoro.
- **Advanced Signal Processing**: Utilizes `Eigen3` and FFT for noise reduction (Spectral Subtraction) to improve voice clarity.
- **Modular Architecture**: Built with C++20 and Qt6, following a highly decoupled design for easy extension (e.g., adding new STT/TTS engines).
- **Feedback**: A QML-based GUI displays recording, transcription, and playback status.
- **System monitoring**: Displays live CPU, RAM, and supported GPU utilization.

Computer control is not yet integrated with transcription.

## 🛠️ Technology Stack

- **Language**: C++20
- **Framework**: Qt6 (Core, Gui, Quick, Network, Test)
- **Audio I/O**: `miniaudio`
- **Speech recognition**: `whisper.cpp` and a compatible GGML model
- **Speech synthesis**: audio.cpp C API and a Kokoro GGUF model
- **Linear Algebra & FFT**: `Eigen3`
- **JSON Handling**: `nlohmann/json`
- **Logging**: `spdlog`
- **AI Backend**: [Ollama](https://ollama.ai/)
- **Build System**: CMake with vcpkg

## 📁 Project Structure

```text
Magneto/
├── CMakeLists.txt          # Main build configuration
├── CMakePresets.json       # Preconfigured build presets
├── vcpkg.json              # Dependency manifest
├── main.cpp                # Application entry point
├── include/                # Public header files
│   ├── AudioCapture.h      # Audio input management
│   ├── AudioDeviceManager.h# Hardware device enumeration
│   ├── MagnetoEngine.h     # Core orchestration logic
│   ├── OllamaClient.h      # Ollama API integration
│   ├── Playback.h          # Audio output management
│   ├── RecordingManager.h  # Recording lifecycle management
│   ├── VADManager.h        # Voice Activity Detection logic
│   └── ...                 # Other headers
├── src/                    # Implementation files
│   ├── AudioCapture.cpp
│   ├── MagnetoEngine.cpp
│   ├── OllamaClient.cpp
│   └── ...                 # Other implementations
├── qml/                    # QML User Interface files
├── tests/                  # Unit tests (GoogleTest & QTest)
├── models/                 # Local model weights (ignored by git)
├── dependencies/           # Locally installed dependencies
└── build/                  # Build artifacts (ignored by git)
```

## 🏗️ Building and Running

### Prerequisites

- **Ubuntu Linux**
- **Roboto fonts** (`sudo apt install fonts-roboto`).
- **CMake** (3.16+)
- **vcpkg** (for dependency management)
- **Ollama** running and reachable from the application.
- The [audio.cpp](https://github.com/0xShug0/audio.cpp) C API library, a Kokoro model, and eSpeak NG runtime/data.
- A built [whisper.cpp](https://github.com/ggml-org/whisper.cpp) checkout or installation and a downloaded GGML Whisper model.

By default CMake looks for whisper.cpp in the sibling `../whisper.cpp` directory.
Set `-DWHISPER_ROOT=/path/to/whisper.cpp` during configuration if it is elsewhere.
Place the Whisper model at `models/ggml-small.en.bin`; set
`-DWHISPER_MODEL_PATH=/path/to/model.bin` at configure time or the
`MAGNETO_WHISPER_MODEL` environment variable at runtime to use another model.
See the whisper.cpp model download instructions for obtaining a model.

Build audio.cpp's C API with `-DAUDIOCPP_BUILD_C_API=ON` and
`cmake --build build --target audiocpp`, or use an official audio.cpp C API
release package. The Ubuntu CPU portable package supports a wider range of
processors than the non-portable build. Extract the package into
`dependencies/audio.cpp/` and keep its shared libraries together. This directory
is ignored by Git and is not removed when the project build directory is cleaned.
Set `-DAUDIOCPP_ROOT=/path/to/package` to use another installation; CMake looks
for headers in `include/` and libraries in `libs/`, `lib/`, or `build/bin/`.
Existing build directories may still have the old audio.cpp paths cached. To
use the new default, reconfigure with
`cmake --preset default-debug -U AUDIOCPP_ROOT -U AUDIOCPP_INCLUDE_DIR -U AUDIOCPP_LIB`
(or use the corresponding preset for that build).

Download the Kokoro Q8 model as described in the
[audio.cpp Kokoro guide](https://github.com/0xShug0/audio.cpp/blob/main/docs/models/kokoro_tts.md).
Place the model at `models/kokoro-82m-q8_0.gguf`; set
`-DTTS_MODEL_PATH=/path/to/kokoro.gguf` when configuring, or
`MAGNETO_TTS_MODEL` at runtime. On Ubuntu, install `libespeak-ng1` and
`espeak-ng-data` if the English phonemizer is not already available.
Model weights are ignored by Git. Existing CMake build directories retain cached
model paths; reconfigure them with `-DWHISPER_MODEL_PATH=...` and
`-DTTS_MODEL_PATH=...` if they still point to the old locations.

### Build Instructions

Using the provided CMake presets:

1. **Configure and Build (Debug mode):**
   ```bash
   cmake --preset default-debug
   cmake --build --preset debug
   ```

2. **Build (Release mode):**
   ```bash
   cmake --preset default-release
   cmake --build --preset release
   ```

3. **Run the Application:**
   ```bash
   ./build/debug/Magneto
   ```

Open **Audio Settings** in the top bar to select capture and playback devices,
start or stop a manual recording, and play it back. Stopping a recording starts
transcription; recognized text appears in the center of the dashboard. Inference
runs in the background; errors such as a missing model appear in the status area.

For live transcription, select a capture device in **Audio Settings** and press
the **MIC** button in the center. Press it again to stop. VAD identifies speech,
retaining a short lead-in; speech is
transcribed at short pauses, after about four seconds of continuous speech, or
when speech ends. Stopping
flushes the remaining speech, and queued transcription continues in the
background. Latency and recognition quality depend on the model, hardware,
microphone, and VAD thresholds. If more than 30 seconds of speech would be queued,
listening stops with an error instead of silently discarding queued audio.

VAD analyzes 10 ms frames and marks the start of a command when speech is
detected and its end after two consecutive seconds without detected speech. Shorter pauses remain part of
the same command. Stopping live transcription before the silence threshold
interrupts, rather than completes, the command. These boundaries do not execute
commands or wait for the background transcription to finish.
The live transcript panel groups transcription chunks by command and updates
as they finish, including after a command has ended. The list resets when a
new live transcription session starts.
In this command list, bracketed and parenthesized Whisper annotations such as
`[BLANK_AUDIO]` and `(footsteps)` are removed. Completed entries containing no
recognized speech are omitted; transcription errors remain visible. The text below the orb shows the most recently transcribed live command; manual
recordings show their transcription there instead. The live transcript panel
retains the command history.

After transcription finishes, completed commands with recognized speech are sent
individually to the Ollama server configured in `main.cpp`. Replies appear
incrementally below their commands. Interrupted, failed, and noise-only commands
are not sent. Install and run Ollama with `gemma4:26b`, or set
`MAGNETO_OLLAMA_MODEL` to another installed model. Manual recordings are
transcribed but are not sent to Ollama.

Replies are also synthesized in order by audio.cpp for speech playback on
the playback device selected in Audio Settings. For speech only, bracketed and
parenthesized annotations, common Markdown formatting, and emoji are removed, and
paragraph text is retained with line breaks replaced by spaces. Link labels are
spoken, but destinations and images are omitted; the displayed response is
unchanged. An unfinished annotation is omitted from speech. While the model is
responding, speech is sent at a sentence boundary after at least 30 words, or
after 300 complete words. The remaining words are sent when the response
finishes. Words are separated by spaces; groups are not split by character
count. Kokoro runs in a background thread, using the `af_heart` English voice
and CPU backend; the next group can be synthesized while the current audio plays.
Each group is generated before playback, so synthesis delays can cause pauses.
Audio delivery pauses when the playback buffer fills and resumes as it drains.
Generated speech audio is not saved to disk. Previously saved files in
`audio_chunks/` are not automatically deleted. If synthesis fails,
already buffered complete audio
frames continue playing; an incomplete frame is discarded and reported.
Oversized or invalid audio and playback device errors are also reported.
Failed playback attempts are logged with their error details.
If the model fails, speech already sent may still play, but unsent text is
discarded. A translucent
panel over the orb shows the current speech request and slowly scrolls longer
text; its scroll is not synchronized to individual spoken words. The orb is
orange while responses or speech are streaming. The speech model indicator
shows whether the local model is checking, loading, ready, or unavailable; it also
warns when no playback device is selected and displays the latest output error
until playback starts successfully. A missing or invalid model is reported in
the status area; restart after correcting the model path or files. Cancelling a
response discards its pending audio, but an inference already in progress must
finish before the worker can process another request or exit. Microphone transcription
is suppressed during playback and for 750 ms afterward to reduce feedback; a
command in progress is interrupted.
Starting a new live session clears the transcript, ignores old replies, and
cancels queued speech. Model responses are not executed as computer commands.

The browser, email, and music tabs use local demo data and in-memory demo
providers. News filters and article summaries, email read/flag/archive controls,
and simulated playlist controls are interactive, but no real provider is
connected: no emails are sent and music controls do not play audio. Demo changes
are discarded when the application closes. The code panel, typed commands, and
quick actions remain unavailable. Resizing scales the dashboard, and the
services panel remains 10 pixels from the right window edge. The waveform is
visually amplified without changing the recorded or transcribed audio.
The module panel exposes separate news, mail, and music provider properties for
replacing the demo service when real providers are implemented.
The animated orb is drawn in QML rather than loaded from a GIF; its `orbColor`
property controls the color of its glow, particles, and core.
CPU usage is calculated from `/proc/stat` over a two-second interval, and RAM
usage uses `MemAvailable` from `/proc/meminfo`. GPU usage comes from the first
available DRM `gpu_busy_percent` sensor or, for NVIDIA, `nvidia-smi` if installed.
Unavailable metrics appear as `N/A`; the NVIDIA query may wake a suspended GPU.

## 🧪 Testing

The project includes a suite of unit tests using GoogleTest for core logic and QTest for GUI components.

To run the tests:
```bash
cmake --preset default-debug
cmake --build --preset debug
./build/debug/unit_tests
QT_QPA_PLATFORM=offscreen ctest --test-dir build/debug --output-on-failure
```

The real-inference tests are optional. To run them, set `MAGNETO_TEST_WHISPER_MODEL`
to a Whisper model and `MAGNETO_TEST_SPEECH_WAV` to whisper.cpp's `samples/jfk.wav`.

## 🎯 Roadmap

- [x] Transcribe manual recordings with Whisper and display the result.
- [x] Add VAD-based live transcription.
- [ ] Integrate Text-to-Speech (TTS) engine.
- [ ] Implement full computer control via LLM function calling.
- [ ] Advanced noise cancellation algorithms.
