# VirtualLooper

[![GitHub Stars](https://img.shields.io/github/stars/AlexsdeG/VirtualLooper?style=social)](https://github.com/AlexsdeG/VirtualLooper)
[![GitHub Forks](https://img.shields.io/github/forks/AlexsdeG/VirtualLooper?style=social)](https://github.com/AlexsdeG/VirtualLooper)
[![License](https://img.shields.io/badge/License-MIT-brightgreen.svg)](LICENSE)

## Overview

VirtualLooper is an open-source, cross-platform audio looper application built in C++ using the [JUCE Framework](https://juce.com/). With real-time audio processing features, users can record, edit, and manipulate audio loops on the fly. Additionally, the project includes seamless integration for using modern CMake builds directly in Visual Studio Code, inspired by the [juce_cmake_vscode_example](https://github.com/tomoyanonymous/juce_cmake_vscode_example).

## Features

- 🎛️ **Multi-Track Looping:** Record and mix multiple audio tracks simultaneously.
- ⚡ **Real-Time Audio Processing:** Apply a variety of audio effects with minimal latency.
- 🎚️ **Effects Processing:** Utilize a dedicated effects processor for fine-tuning your loops.
- 🔄 **Loop Management:** Create, edit, and manage individual loop tracks.
- 🔧 **Customizable Settings:** Adjust audio parameters such as buffer sizes, input/output settings, and more.
- 💻 **Cross-Platform:** Compatible with Windows, macOS, and Linux.
- 🧩 **Plugin Support:** Possibility to build as VST or AU plugins for integration with your digital audio workstation (DAW) (coming soon).
- 🔱 **MIDI Support:** Control the software with MIDI Devices (coming soon)-

## Libraries and Dependencies

- **JUCE Framework:** Extensive C++ framework for professional audio application development.
- **juce_cmake_vscode_example:** Provides setup examples to integrate with VS Code using CMake.

## Directory Structure

```plaintext
VirtualLooper/
├── LICENSE                        # Open-source MIT license
├── lib/JUCE/                      # Add here JUCE files
├── README.md                      # Project overview and documentation
└── src/                    
    ├── AudioEngine.cpp            # Audio processing and playback implementation
    ├── AudioEngine.h              # Declaration for the AudioEngine class
    ├── CMakeLists.txt             # CMake configuration for building the src directory
    ├── EffectsProcessor.cpp       # Implementation of audio effects processor
    ├── EffectsProcessor.h         # Header for EffectsProcessor functionalities
    ├── LoopTrack.cpp              # Handling of individual audio loop tracks
    ├── LoopTrack.h                # Header for LoopTrack management
    ├── Main.cpp                   # Application entry point
    ├── MainComponent.cpp          # Main UI component and window implementation
    ├── MainComponent.h            # Header for MainComponent
    ├── SettingsManager.cpp        # Implements settings management features
    ├── SettingsManager.h          # Header file for SettingsManager
    └── UI/                        # Custom UI components and related files
        ├── EffectsPanel.cpp       # Effect Panel
        ├── EffectsPanel.h         # Header for Effect Panel
        ├── LoopTrackComponent.cpp # Loop Track Component
        ├── LoopTrackComponent.h   # Header for Loop Track Component
        ├── SettingsWindow.cpp     # Settings Window
        └── SettingsWindow.h       # Header for Settings Window
```

## Getting Started

### Prerequisites

- [JUCE Framework](https://github.com/juce-framework/JUCE)
- [CMake](https://cmake.org/)
- A C++ compiler (e.g., Visual Studio for Windows, Xcode for macOS, or GCC/Clang for Linux)
- All dependencies from 
- [Ninja](https://github.com/ninja-build/ninja)
- [JACK2](https://jackaudio.org/downloads/)
   Linux: 
   ```bash 
   sudo dnf install jackd qjackctl
   sudo dnf install jack-audio-connection-kit-devel
   ```
- [AsioSDK](https://www.steinberg.net/de/developers/)
- **Attention**: Update CMakeLists.txt in root with correct include paths

**Linux:**
```bash
sudo dnf update
sudo dnf install gcc-c++ git make libX11-devel mesa-libGL-devel alsa-lib-devel freetype-devel libXext-devel
sudo dnf install cmake
sudo dnf install libcurl-devel
sudo dnf install webkit2gtk3-devel gtk3-devel
sudo dnf install libXrandr-devel
sudo dnf install dotnet-sdk-9.0
```

### Installation

1. **Clone the repository:**
   
   ```bash
   git clone https://github.com/AlexsdeG/VirtualLooper.git
   cd VirtualLooper
   ```

2. **Open in VSCode:**

   Open the cloned repository with VSCode
   - Select CMakeLists.txt in src/ fodler
   - Click Build/Run/Debug in VSCode 

### Windows (Windows 11)

Follow these steps to set up and build VirtualLooper on a Windows 11 machine.

Prerequisites

- Visual Studio 2022 or 2023 with the "Desktop development with C++" workload. Make sure to include the MSVC toolset, the Windows 10/11 SDK and the C++ CMake tools component.
- CMake (project requires CMake >= 3.15; use the latest stable release when possible)
- Ninja (recommended generator) or use the Visual Studio generator
- Git
- JUCE: clone into `lib/JUCE` (see commands below)
- ASIO SDK (for ASIO support) — download from Steinberg and place the SDK `common` folder at `D:\asiosdk\common` to match the project's CMake include paths, or update the include path in [CMakeLists.txt](CMakeLists.txt)
- Optional: ASIO4ALL (for consumer audio interfaces), JACK2 (if you plan to use JACK; CMake currently expects `C:\Program Files\JACK2\include`)

Install common tools (example using Chocolatey from an elevated PowerShell):

```powershell
choco install -y git cmake ninja
```

Or download and install CMake and Ninja from their official sites.

Get JUCE

From the repository root, clone JUCE into `lib/JUCE`:

```powershell
# from repo root
git clone https://github.com/juce-framework/JUCE.git lib/JUCE
```

If you prefer a shallow clone to save bandwidth, add `--depth 1`.

ASIO SDK

The Asio SDK must be downloaded from Steinberg (registration required). Extract the SDK and copy the `common` folder into `D:\asiosdk\common` (or update the Windows `include_directories` line in [CMakeLists.txt](CMakeLists.txt) to point at your chosen location).

Configure and build (PowerShell)

```powershell
# from repo root
cmake -S . -B build -G "Ninja" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
# run the app
.\build\bin\JUCELoopStation.exe
```

Using VS Code (CMake Tools)

- Install the extensions `ms-vscode.cpptools` and `ms-vscode.cmake-tools`.
- Open the project folder in VS Code.
- Command Palette -> `CMake: Select a Kit` -> choose your Visual Studio kit (e.g., Visual Studio 17 2022 - x64).
- Command Palette -> `CMake: Configure` -> choose the `Ninja` generator.
- Use `CMake: Build` to compile the selected configuration.

Troubleshooting

- If CMake cannot find JUCE, ensure `lib/JUCE` exists and contains a `CMakeLists.txt`.
- If the ASIO SDK is installed elsewhere, either move the SDK `common` folder to `D:\asiosdk\common` or update the include path in [CMakeLists.txt](CMakeLists.txt).
- To temporarily disable ASIO or JACK, edit [src/CMakeLists.txt](src/CMakeLists.txt) and set `JUCE_ASIO=0` or `JUCE_JACK=0`.

Windows microphone permission

- Allow microphone access: Settings -> Privacy & security -> Microphone -> Allow desktop apps to access the microphone.

Next steps

- After building, run `build\\bin\\JUCELoopStation.exe` to start the app.
- If you want, I can add a PowerShell setup script to automate the cloning and configure/build steps.

## Contributing

Your contributions are welcome! If you'd like to contribute, please follow these steps:

1. Fork the repository.
2. Create a new branch for your features or bug fixes.
3. Implement your changes.
4. Submit a pull request.

When contributing, please make sure to keep attribution to the original author in your modifications.

## License

This project is licensed under the MIT License. See the [LICENSE](LICENSE) file for details.

If you find this project useful, an acknowledgment or mention would be greatly appreciated. Otherwise, feel free to use it as you wish.

## Acknowledgments

- **[JUCE Framework](https://github.com/juce-framework/JUCE):** For making professional audio application development a breeze.
- **[juce_cmake_vscode_example](https://github.com/tomoyanonymous/juce_cmake_vscode_example):** For providing excellent setup examples for VS Code.

## Contact

For queries and contributions, please reach out via [GitHub Issues](https://github.com/AlexsdeG/VirtualLooper/issues).
