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
├── asiosdk/                       # Add here AsioSDK files
├── lib/JUCE/                      # Add here JUCE files
├── JACK2/include/                 # Copy the content of JACK2/include/ from your install location to this folder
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
   ```
- [AsioSDK](https://www.steinberg.net/de/developers/)
- **Attention**: Checkout the Directory strucutre to move the necessary include files to the dirs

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
