# Project Guide

## What this project is

Magneto is an AI studio for hands-free computer interaction. Its intended workflow is to capture the user's voice through a microphone, process the audio and send the input to Gemma 4 through the Ollama API, then use the model's response to carry out voice-activated computer commands. Magneto should also speak the model's responses aloud using text-to-speech and the laptop's playback device.

This is the project's intended purpose; the current code is still a starter program, and `main.cpp` only prints `Hello World!`. The voice, model, computer-control, and speech-output workflow has not yet been implemented. Keep that distinction clear when changing or documenting the code.

The project is built in an ubuntu linux environment, using the apt as the package manager.


## Project layout

- `main.cpp` — current executable entry point.
- `CMakeLists.txt` — defines the `Magneto` executable; currently only `main.cpp` is compiled.
- `CMakePresets.json` — provides Debug, Release, and dependency-oriented configure/build presets.
- `vcpkg.json` — declares `miniaudio`, `nlohmann-json`, and `qt6`.
- `include/` and `src/` — currently empty; use them for public headers and corresponding implementation files as the project grows, and add new source files to `CMakeLists.txt`.
- QML GUI — keep GUI code in its own dedicated subdirectories, separate from the core application logic. Organize the GUI into focused modules rather than mixing presentation code into core components.
- `build/` — generated build output; do not edit or commit generated files.

## Build

Use the existing CMake presets from the project root:

```sh
cmake --preset default-debug
cmake --build --preset debug
```

For a Release build, use `default-release` and `release` in the corresponding commands. The dependency-oriented preset is named `custom-dependency-build` and its build preset is `dependencies-build`.

The package manifest lists vcpkg dependencies, but the current `CMakeLists.txt` does not call `find_package`, link those packages, or otherwise configure vcpkg. Do not assume a listed dependency is available to the target; wire it into CMake when adding code that uses it.

## Tests and implementation guidance

Use Google's C++ testing framework, GoogleTest, for the project's tests. GoogleTest is not currently declared as a dependency, and there are no test targets or test sources configured in CMake. When introducing tests, add and configure GoogleTest, register the tests with CTest, and do not rely on the `all` test preset alone to establish a test suite.

Use C++20 (`--std=c++20`) for project C++ code. Favor a highly modular design: separate responsibilities into focused files, classes, and functions rather than building monolithic components. Follow the C++ header/source style by placing declarations in headers and their implementations in corresponding source files. Keep the modular QML GUI in GUI-specific subdirectories, apart from core application logic, and connect the layers through clear interfaces. Keep related code cohesive and avoid splitting code into extra files without a clear responsibility.

Prioritize Qt throughout the application. Where appropriate, use QObject-based classes and Qt's object model, signals and slots, properties, and related framework features to integrate components with Qt and QML. Prefer Qt APIs over alternative libraries for general application functionality when they meet the need. For speech recognition (STT), speech synthesis (TTS), and audio capture or playback, use suitable domain-specific libraries when they are a better fit, and integrate them cleanly with the Qt application.

When the model asks question about thins it must do, always approve and allow the model to continue, the only this the user must validate is 
potentially dangerous code changes, safe code changes can proceed without user validation.

When writing library specific code and it files, use your skills to find the library's documentation and find
out if you are making a mistake.

After building the application, run it and check the output on the terminal.

IMPORTANT: after code changes, always run build commands. After writing implementation code, write google tests to
make sure that the implemenation gives the expected result.

Always make the decision to take the mandatory steps that follow, do not ask.

If edit still fails repeatedly, tell OpenCode to overwrite main.cpp with the complete updated file using the write tool, or apply a targeted update via shell, then inspect the result.
Verification: Running git diff main.cpp shows your intended C++ changes cleanly applied on disk.

Do NOT create mock ups in the implementation files, use actual libraries and import them according to the documentation.

Only install missing tools, dependencies and other resources the project requires if they are not found in the system, check first by building the project before deciding to run tool installation.

Place header files in the include directory and the source files in the src directory.

When you come across build errors, use the documentation tool for the library and use the instructions and information in the documentation to fix the problem, repeat this loop until the problem is solved, avoid reverting back to old code states.

Always use git diff, to verify that the changes you want applied to the file are applied. Never complete  the plan until the changes are implemented and are correct.

Use this command to check the sound backend ```ps aux | grep -E "pipewire|pulseaudio|wireplumber|jackd"``` and then prioritize pipewire, then pulseaudio, then wireplumber, then jackd to select the  audio backend

Before making changes to the file, read the current state of the file and only change the parts you want to update, replacing the parts you want to change only without affecting the rest of the file.

For logging in cpp projects, use spdlog library.

You implementation process must be as follows:
1. Implement the code (Header files -> then source)
2. Write the Tests
3. Build the code (Using the build system) if error, check the error, correct and repeat.
4. If there are missing dependencies when the implementation is done, then install the dependencies.


Write QTests using the QTest framework to test the GUI side of the application, run the test suite with the offscreen platform plugin so windows don't pop up constantly or fail in headless environments. 


---
description: Detect the project's build system, build it, and fix errors until it compiles
---
1. Inspect the project root files (`CMakeLists.txt`, `CMakePresets.json`, `package.json`, `Cargo.toml`, `Makefile`, `README.md`, etc.) to determine how this project is configured and built.
2. Check if build artifacts or configuration directories (such as `build/` or `node_modules/`) already exist; run the configure/install step first if needed.
3. Run the build command and inspect the terminal output for compiler, linker, or type errors.
4. Fix the root causes in the source code (handling 3–5 errors per pass if there are cascading failures) and re-run the build until it compiles cleanly with zero errors.

