<div align="center">

<img src="assets/logo.png" width="120" alt="VirtualLooper Logo" />

# VirtualLooper

**Open-source, cross-platform multi-track audio looper built with C++17 and the JUCE framework.**

<p align="center">
  <img src="https://img.shields.io/badge/version-0.5.13-blue?style=flat-square" alt="Version" />
  <img src="https://img.shields.io/badge/C%2B%2B-17-00599C?style=flat-square&logo=c%2B%2B&logoColor=white" alt="C++17" />
  <img src="https://img.shields.io/static/v1?style=flat-square&message=JUCE&color=222222&logo=JUCE&logoColor=8DC63F&label=" alt="JUCE" />
  <img src="https://img.shields.io/badge/build-CMake%203.22%2B-064F8C?style=flat-square&logo=cmake&logoColor=white" alt="CMake" />
  <img src="https://img.shields.io/badge/platform-Linux%20%7C%20Windows%20%7C%20macOS-informational?style=flat-square" alt="Platforms" />
  <img src="https://img.shields.io/github/license/AlexsdeG/VirtualLooper?style=flat-square&color=5D6D7E" alt="License" />
</p>

</div>


<center>
  <img src="./VirtualLooper.png" alt="App Screenshot">
</center>


## Overview

VirtualLooper is an open-source, cross-platform audio looper application built in C++ using the [JUCE Framework](https://juce.com/). With real-time audio processing features, users can record, edit, and manipulate audio loops on the fly. Additionally, the project includes seamless integration for using modern CMake builds directly in Visual Studio Code, inspired by the [juce_cmake_vscode_example](https://github.com/tomoyanonymous/juce_cmake_vscode_example).

## Features

- 🎛️ **Multi-Track Looping:** Record, overdub, and mix 5 loop tracks simultaneously (available).
- ⚡ **Real-Time Audio Processing:** Sample-accurate transitions, lock-free command queues, and output limiter (available).
- 🎚️ **Effects Processing:** Input and per-track effects with chained track FX and tempo sync (available).
- 🔱 **MIDI Support:** MIDI Learn, controller templates, soft takeover, Clock In/Out, and LED feedback (available).
- 🔄 **Loop Management:** Create, edit, undo, save/load `.jls` projects, and export WAV (available).
- 🔧 **Customizable Settings:** Real audio device selector, keybindings (QWERTZ/QWERTY presets), and appearance settings (available).
- 💻 **Cross-Platform:** Builds on Windows, macOS, and Linux (available).
- 🧩 **Plugin Support:** VST3/AU plugin builds for DAW integration (planned).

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

#### Win/Mac/Linux

- [JUCE Framework](https://github.com/juce-framework/JUCE) (included as a Git submodule at `lib/JUCE`; run `git submodule update --init`)
- [CMake](https://cmake.org/) 3.22 or newer
- [Ninja](https://github.com/ninja-build/ninja) (recommended)
- Optional: [JACK2](https://jackaudio.org/downloads/) on Linux (auto-detected via `VL_ENABLE_JACK`)
- Optional: [ASIO SDK](https://www.steinberg.net/developers/asiosdk-open/) on Windows (enable with `-DVL_ENABLE_ASIO=ON -DASIO_SDK_DIR=/path/to/asiosdk`)
- A C++17 compiler (Visual Studio 2022, Xcode, or GCC/Clang)

<details>
<summary>Linux Install</summary>

#### JUCE
- Download .zip from website
- Extract it
- Move it to root/lib/JUCE

#### Cmake
- Download .sh from website

```bash
chmod +x ~/Downloads/cmake-4.xx.x-linux-x86_64.sh
sudo ./cmake-4.xx.x-linux-x86_64.sh
sudo mv ~/Downloads/cmake-4.xx.x-linux-x86_64 /opt/cmake

sudo ln -sf /opt/cmake/bin/cmake /usr/local/bin/cmake
sudo ln -sf /opt/cmake/bin/ccmake /usr/local/bin/ccmake
sudo ln -sf /opt/cmake/bin/cmake-gui /usr/local/bin/cmake-gui
```

#### Ninja
- Download ninja-linux.zip from website
- Extract it

```bash
chmod +x ~/Downloads/ninja
sudo mv ~/Downloads/ninja /usr/local/bin/
```

#### AsioSDK
- Download .zip from website
- Extract folder

```bash
sudo mv ~/Downloads/ASIOSDK /usr/include/asiosdk
```
---
</details>

<details>
<summary>Fedora Additional Packages</summary>

```bash
# 1. System & Build Tools (Compiler, CMake, Git)
sudo dnf install gcc-c++ cmake make git

# 2. Graphics & Windowing (X11, OpenGL, Fonts)
sudo dnf install libX11-devel libXext-devel libXrandr-devel mesa-libGL-devel freetype-devel

# 3. Audio Stack (ALSA & JACK2)
sudo dnf install alsa-lib-devel jackd2 qjackctl jack-audio-connection-kit-devel

# 4. UI Frameworks (GTK3 & WebKit)
sudo dnf install gtk3-devel webkit2gtk3-devel

# 5. Networking & Web
sudo dnf install libcurl-devel

# 6. Runtime Environments
sudo dnf install dotnet-sdk-9.0
```
</details>

<details>
<summary>Ubuntu Additional Packages</summary>

```bash
# 1. System-Update
sudo apt update && sudo apt upgrade -y

# 2. Grundlegende Build-Tools und CMake
sudo apt install -y build-essential cmake ninja-build git

# 3. Grafik & System Bibliotheken (Korrektur für mesa-libGL & X11)
sudo apt install -y libx11-dev libxext-dev libxrandr-dev libfreetype6-dev libgl1-mesa-dev

# 4. Audio Stack (ALSA & JACK2)
sudo apt install -y libasound2-dev libcurl4-openssl-dev jackd2 qjackctl libjack-jackd2-dev

# 5. UI-Bibliotheken (WICHTIG: 4.1 statt 4.0 für Mint 22/Ubuntu 24.04)
sudo apt install -y libwebkit2gtk-4.1-dev libgtk-3-dev

# 6. .NET SDK 9.0
sudo apt install -y dotnet-sdk-9.0
```
</details>

### Installation

1. **Clone the repository:**
   
   ```bash
   git clone https://github.com/AlexsdeG/VirtualLooper.git
   cd VirtualLooper
   ```

2. **Open in VSCode:**

   Open the cloned repository with VSCode
   - Select CMakeLists.txt in src/ folder
   - Click Build/Run/Debug in VSCode
   - If any errors occur (eg linking) delete the build folder and try again

3. **Build:**

   - Windows:
   ```bash
   cmake -S . -B build -G "Visual Studio 17 2022" -A x64
   cmake --build build --config Release -- /m
   ```

   - macOS/Linux:
   ```bash
   rm -rf build
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build build -- -j$(nproc)
   ```

### Windows (Windows 11)

Follow these steps to set up and build VirtualLooper on a Windows 11 machine.

Prerequisites

- Visual Studio 2022 or 2023 with the "Desktop development with C++" workload. Make sure to include the MSVC toolset, the Windows 10/11 SDK and the C++ CMake tools component.
- CMake (project requires CMake >= 3.22; use the latest stable release when possible)
- Ninja (recommended generator) or use the Visual Studio generator
- Git
- JUCE: included as a submodule at `lib/JUCE` (`git submodule update --init`)
- Optional: ASIO SDK (for ASIO support) — pass `-DVL_ENABLE_ASIO=ON -DASIO_SDK_DIR=D:/asiosdk`
- Optional: ASIO4ALL (for consumer audio interfaces)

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
