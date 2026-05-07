# VirtualLooper Build & Packaging Guide

This document provides complete instructions for building VirtualLooper on Windows and Linux, and creating distributable packages for each platform.

## Table of Contents

- [Prerequisites](#prerequisites)
  - [Windows](#windows)
  - [Linux](#linux)
- [Building from Source](#building-from-source)
  - [Windows](#windows-build)
  - [Linux](#linux-build)
- [Creating Distributable Packages](#creating-distributable-packages)
  - [Windows Packages](#windows-packages)
    - [Portable ZIP](#portable-zip)
    - [NSIS Installer](#nsis-installer)
  - [Linux Packages](#linux-packages)
    - [AppImage](#appimage)
    - [DEB Package](#deb-package)
    - [RPM Package](#rpm-package)

---

## Prerequisites

### Windows

1. **Visual Studio 2022** or **Visual Studio Build Tools 2022**
   - Required for C++ compilation with MSVC
   - [Download](https://visualstudio.microsoft.com/downloads/)

2. **CMake** (version 3.15+)
   - [Download](https://cmake.org/download/) or install via `winget install cmake`

3. **Ninja** (recommended for faster builds)
   - [Download](https://github.com/ninja-build/ninja/releases) or `winget install ninja`
   - Extract and add to `PATH`

4. **JUCE Framework**
   - Download from [juce.com](https://juce.com/get-juce/download)
   - Extract to `lib/JUCE/` in the repository root

5. **JACK2 (Optional)**
   - For audio routing
   - [Download](https://jackaudio.org/downloads/)
   - Default path: `C:/Program Files/JACK2/include`

6. **ASIO SDK (Optional)**
   - For professional audio drivers
   - [Download](https://www.steinberg.net/developers/asiosdk-open/)
   - Default path: `D:/asiosdk/common`

7. **NSIS** (for creating .exe installer)
   - [Download](http://nsis.sourceforge.net/Main_Page) or `winget install nsis`

8. **dumpbin** (comes with Visual Studio)
   - Used to check DLL dependencies `winget install --id Microsoft.VisualStudio.2022.BuildTools --override "--add Microsoft.VisualStudio.Workload.NativeDesktop --includeRecommended --passive --wait"`

### Linux

#### Ubuntu / Debian

```bash
sudo apt update && sudo apt upgrade -y

# Build tools
sudo apt install -y build-essential cmake ninja-build git

# Graphics and UI libraries
sudo apt install -y libx11-dev libxext-dev libxrandr-dev libfreetype6-dev libgl1-mesa-dev

# Audio stack (ALSA & JACK2)
sudo apt install -y libasound2-dev libcurl4-openssl-dev jackd2 qjackctl libjack-jackd2-dev

# UI frameworks
sudo apt install -y libwebkit2gtk-4.1-dev libgtk-3-dev

# Package tools (for creating DEB/RPM)
sudo apt install -y ruby ruby-dev build-essential rpm
gem install --user-install fpm
# Find your Ruby version
RUBY_VERSION=$(ls ~/.local/share/gem/ruby/ | head -1)
# Add to PATH (do this for current session)
export PATH="$PATH:$HOME/.local/share/gem/ruby/$RUBY_VERSION/bin"
# Add permanently to ~/.bashrc
echo "export PATH=\"\$PATH:\$HOME/.local/share/gem/ruby/$RUBY_VERSION/bin\"" >> ~/.bashrc
source ~/.bashrc

# AppImage tools
sudo apt install -y appimagetool appimage-builder
```

#### Fedora

```bash
# Build tools
sudo dnf install gcc-c++ cmake make git ninja-build

# Graphics and windowing
sudo dnf install libX11-devel libXext-devel libXrandr-devel mesa-libGL-devel freetype-devel

# Audio stack
sudo dnf install alsa-lib-devel jackd2 qjackctl jack-audio-connection-kit-devel

# UI frameworks
sudo dnf install gtk3-devel webkit2gtk3-devel libcurl-devel

# Package tools
sudo dnf install ruby ruby-devel rpm-build
sudo gem install fpm

# AppImage tools
sudo dnf install appimagetool appimage-builder
```

#### General Linux Steps

1. **JUCE Framework**
   ```bash
   # Download and extract JUCE
   mkdir -p lib
   cd lib
   unzip ~/Downloads/JUCE.zip
   # or: git clone https://github.com/juce-framework/JUCE.git
   cd ..
   ```

2. **JACK2 (if needed)**
   ```bash
   sudo apt install libjack-jackd2-dev  # or equivalent for your distro
   ```

3. **ASIO SDK (if needed on Linux)**
   ```bash
   sudo mkdir -p /usr/include/asiosdk
   sudo unzip ~/Downloads/ASIOSDK.zip -d /usr/include/asiosdk/
   ```

---

## Building from Source

### Windows Build

#### Quick Release Build (Ninja)

```bash
cd VirtualLooper
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -- -j%NUMBER_OF_PROCESSORS%
```

The executable will be at: `build\bin\VirtualLooper.exe`

#### Visual Studio Generator (Multi-Config)

```bash
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release -- /m
```

Output: `build\bin\Release\VirtualLooper.exe`

#### Debug Build (Optional)

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build -- -j%NUMBER_OF_PROCESSORS%
```

#### Troubleshooting

- **JUCE not found**: Add `-DJUCE_DIR=/path/to/JUCE` to the cmake configure command.
- **JACK2/ASIO paths**: Update paths in root `CMakeLists.txt` if installing to non-default locations.
- **Build cache errors**: Delete `build/` folder and reconfigure.

---

### Linux Build

#### Quick Release Build (Ninja)

```bash
cd VirtualLooper
rm -rf build
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -- -j$(nproc)
```

The executable will be at: `build/bin/VirtualLooper`

#### Make Generator (if Ninja unavailable)

```bash
cmake -S . -B build -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build -- -j$(nproc)
```

#### Debug Build (Optional)

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build -- -j$(nproc)
```

#### Verify the Build

```bash
file build/bin/VirtualLooper
ldd build/bin/VirtualLooper  # Check runtime dependencies
./build/bin/VirtualLooper    # Test run
```

#### Troubleshooting

- **JUCE not found**: Ensure `lib/JUCE/` exists. If in a different location, use `-DJUCE_DIR=/path/to/JUCE`.
- **Missing libraries**: Run `ldd build/bin/VirtualLooper` and install missing dev packages.
- **Compiler warnings**: These are generally safe and do not prevent execution. To treat as errors, add `-DCMAKE_CXX_FLAGS=-Werror`.

---

## Creating Distributable Packages

### Package Folder Structure

All release packages are organized in a `package/` folder at the project root, suitable for uploading and releasing:

```
package/
├── win/
│   ├── VirtualLooper-0.5.2-win64-portable/
│   │   ├── VirtualLooper.exe
│   │   └── assets/
│   └── VirtualLooper-0.5.2-win64.exe          (NSIS installer)
└── linux/
    ├── VirtualLooper-0.5.2-x86_64/            (AppImage bundle)
    │   ├── VirtualLooper-0.5.2-x86_64.AppImage
    │   ├── virtuallooper.png
    │   └── virtuallooper.desktop
    ├── virtuallooper_0.5.2_amd64.deb          (Debian package)
    └── virtuallooper-0.5.2-1.el8.x86_64.rpm   (RPM package)
```

The `package/` folder is in `.gitignore` and ready for distributing release versions.

### Windows Packages

#### Portable ZIP

A portable ZIP contains the executable and required runtime libraries, suitable for users who want to simply extract and run.

**Step 1: Build Release**

```bash
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

**Step 2: Create Portable Directory**

```powershell
# Using PowerShell
mkdir -Force package\win\VirtualLooper-0.5.2-win64-portable
copy build\bin\Release\VirtualLooper.exe package\win\VirtualLooper-0.5.2-win64-portable\
xcopy /E /I assets package\win\VirtualLooper-0.5.2-win64-portable\assets
```

**Step 3: Find and Copy Required DLLs (if necessary)**

Most JUCE applications compile statically or link against system runtime. Check:

```powershell
# Developer Command Prompt or PowerShell (with VC tools):
dumpbin /DEPENDENTS build\bin\Release\VirtualLooper.exe
```

If external DLLs are needed (e.g., `libjack.dll`, `msvcr120.dll`), copy them to `package\win\VirtualLooper-0.5.2-win64-portable\`.

**Step 4: Create ZIP**

```powershell
Compress-Archive -Path package\win\VirtualLooper-0.5.2-win64-portable\* -DestinationPath package\win\VirtualLooper-0.5.2-win64-portable.zip
```

**Distribution**: Users extract the ZIP and run `VirtualLooper.exe`.

---

#### NSIS Installer

The NSIS installer is created automatically via CPack during the build process on Windows.

**Step 1: Ensure NSIS is Installed**

```bash
# Verify NSIS is in PATH
makensis /VERSION
```

**Step 2: Configure and Build**

```bash
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

**Step 3: Generate Installer via CPack**

```bash
cd build
cpack -G NSIS
```

Move the installer to the package folder:

```powershell
move VirtualLooper-0.5.2-win64.exe ..\package\win\
```

Output: `package/win/VirtualLooper-0.5.2-win64.exe`

**Step 4: (Optional) Manual NSIS Script**

If you prefer manual control, create `installer.nsi`:

```nsis
; VirtualLooper NSIS Installer
Name "VirtualLooper"
OutFile "VirtualLooper-Setup-0.5.2.exe"
InstallDir "$PROGRAMFILES64\VirtualLooper"

; Installer pages
Page directory
Page instfiles

; Uninstaller page
UninstPage uninstConfirm
UninstPage instfiles

Section "Install"
  SetOutPath "$INSTDIR\bin"
  File "build\bin\Release\VirtualLooper.exe"
  
  SetOutPath "$INSTDIR\assets"
  File /r "assets\*.*"
  
  ; Create Start Menu shortcuts
  CreateDirectory "$SMPROGRAMS\VirtualLooper"
  CreateShortCut "$SMPROGRAMS\VirtualLooper\VirtualLooper.lnk" "$INSTDIR\bin\VirtualLooper.exe"
  CreateShortCut "$DESKTOP\VirtualLooper.lnk" "$INSTDIR\bin\VirtualLooper.exe"
SectionEnd

Section "Uninstall"
  Delete "$INSTDIR\bin\VirtualLooper.exe"
  Delete "$INSTDIR\assets\*.*"
  Delete "$SMPROGRAMS\VirtualLooper\VirtualLooper.lnk"
  Delete "$DESKTOP\VirtualLooper.lnk"
  RMDir /r "$INSTDIR"
SectionEnd
```

Compile with:

```bash
makensis installer.nsi
move VirtualLooper-Setup-0.5.2.exe package\win\
```

**Distribution**: Users download and run the `.exe` installer.

---

### Linux Packages

#### AppImage

An AppImage is a single, portable executable that works across many Linux distributions.

**Step 1: Build Release**

```bash
cd VirtualLooper
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -- -j$(nproc)
```

**Step 2: Create AppDir Structure**

```bash
mkdir -p package/linux/AppDir/usr/bin
mkdir -p package/linux/AppDir/usr/share/applications
mkdir -p package/linux/AppDir/usr/share/icons/hicolor/256x256/apps
mkdir -p package/linux/VirtualLooper-0.5.2-x86_64

# Copy executable
cp build/bin/VirtualLooper package/linux/AppDir/usr/bin/

# Copy icon
cp assets/logo.png package/linux/AppDir/usr/share/icons/hicolor/256x256/apps/virtuallooper.png
```

**Step 3: Create .desktop File**

```bash
# Copy the shared .desktop file
cp virtuallooper.desktop package/linux/AppDir/usr/share/applications/
```

**Step 4: Download AppImage Tools**

```bash
mkdir -p package/linux/tools
# Download linuxdeploy and appimagetool
wget https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage
chmod +x linuxdeploy-x86_64.AppImage
mv linuxdeploy-x86_64.AppImage package/linux/tools/

wget https://github.com/AppImage/AppImageKit/releases/download/continuous/appimagetool-x86_64.AppImage
chmod +x appimagetool-x86_64.AppImage
mv appimagetool-x86_64.AppImage package/linux/tools/
```

**Step 5: Bundle into AppImage**

```bash
# Using linuxdeploy to collect dependencies
./package/linux/tools/linuxdeploy-x86_64.AppImage \
  --appdir package/linux/AppDir \
  --desktop-file package/linux/AppDir/usr/share/applications/virtuallooper.desktop \
  --icon-file package/linux/AppDir/usr/share/icons/hicolor/256x256/apps/virtuallooper.png \
  --output appimage

# Or manually with appimagetool
./package/linux/tools/appimagetool-x86_64.AppImage package/linux/AppDir VirtualLooper-0.5.2-x86_64.AppImage
```

**Step 6: Move to Package Folder**

```bash
# Move AppImage and supporting files to release package folder
cp VirtualLooper-0.5.2-x86_64.AppImage package/linux/VirtualLooper-0.5.2-x86_64/
cp assets/logo.png package/linux/VirtualLooper-0.5.2-x86_64/virtuallooper.png
cp package/linux/AppDir/usr/share/applications/virtuallooper.desktop package/linux/VirtualLooper-0.5.2-x86_64/
```

**Result**: `package/linux/VirtualLooper-0.5.2-x86_64/` — contains AppImage, icon, and .desktop file.

**Distribution**: Users download from `package/linux/VirtualLooper-0.5.2-x86_64/`, make the `.AppImage` executable (`chmod +x`), and run it.

**Testing on Different Distros**: AppImages should work on Ubuntu 18.04+, Fedora 30+, Arch, etc., provided the kernel and glibc are compatible.

---

#### DEB Package

For Debian/Ubuntu distributions.

**Option A: Using CPack (if install() rules are present)**

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -- -j$(nproc)
cd build
cpack -G DEB
mv VirtualLooper-0.5.2-Linux.deb ../package/linux/virtuallooper_0.5.2_amd64.deb
```

Output: `package/linux/virtuallooper_0.5.2_amd64.deb`

**Option B: Using fpm (quick, no CMake install rules needed)**

```bash
# Build first
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -- -j$(nproc)

# Create staging directory with proper structure
mkdir -p /tmp/virtuallooper-deb-stage/usr/local/bin
mkdir -p /tmp/virtuallooper-deb-stage/usr/share/applications
mkdir -p /tmp/virtuallooper-deb-stage/usr/share/icons

# Copy files to staging directory
cp build/bin/VirtualLooper /tmp/virtuallooper-deb-stage/usr/local/bin/
cp virtuallooper.desktop /tmp/virtuallooper-deb-stage/usr/share/applications/
cp assets/logo.png /tmp/virtuallooper-deb-stage/usr/share/icons/virtuallooper.png

# Create DEB with fpm from staging directory
mkdir -p package/linux
fpm -s dir -t deb \
  -n virtuallooper \
  -v 0.5.2 \
  --architecture amd64 \
  --description "Cross-platform audio looper" \
  --url "https://github.com/AlexsdeG/VirtualLooper" \
  --license MIT \
  -C /tmp/virtuallooper-deb-stage \
  usr/local/bin/VirtualLooper \
  usr/share/applications/virtuallooper.desktop \
  usr/share/icons/virtuallooper.png

# Move to package folder
mv virtuallooper_0.5.2_amd64.deb package/linux/

# Clean up staging directory
rm -rf /tmp/virtuallooper-deb-stage
```

**After installation on target system:**
```bash
sudo dpkg -i package/linux/virtuallooper_0.5.2_amd64.deb
# App will appear in start menu and can be launched from application menu
```

---

#### RPM Package

For Fedora/RHEL/CentOS distributions. **Note:** RPM packages can be created on Debian/Ubuntu/Mint systems using `fpm`, though they are primarily intended for Red Hat-based distros.

**Option A: Using CPack (Fedora/RHEL only)**

CPack with RPM generator is only available on Fedora/RHEL systems.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -- -j$(nproc)
cd build
cpack -G RPM
mv VirtualLooper-0.5.2-Linux.rpm ../package/linux/
```

Output: `package/linux/VirtualLooper-0.5.2-Linux.rpm`

**Option B: Using fpm (Works on Ubuntu/Debian/Mint to create Fedora RPM)**

This approach allows creating RPM packages on Debian-based systems like Ubuntu and Linux Mint for distribution to Fedora/RHEL users.

**Prerequisites on Ubuntu/Debian/Mint:**
```bash
sudo apt install -y ruby ruby-dev build-essential rpm
gem install --user-install fpm

# Set up PATH for current session
RUBY_VERSION=$(ls ~/.local/share/gem/ruby/ | head -1)
export PATH="$PATH:$HOME/.local/share/gem/ruby/$RUBY_VERSION/bin"

# Verify fpm works
fpm --version
```

**Build and create RPM:**

```bash
# Build first
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -- -j$(nproc)

# Create staging directory with proper structure
mkdir -p /tmp/virtuallooper-rpm-stage/usr/local/bin
mkdir -p /tmp/virtuallooper-rpm-stage/usr/share/applications
mkdir -p /tmp/virtuallooper-rpm-stage/usr/share/icons

# Copy files to staging directory
cp build/bin/VirtualLooper /tmp/virtuallooper-rpm-stage/usr/local/bin/
cp virtuallooper.desktop /tmp/virtuallooper-rpm-stage/usr/share/applications/
cp assets/logo.png /tmp/virtuallooper-rpm-stage/usr/share/icons/virtuallooper.png

# Create RPM with fpm from staging directory
mkdir -p package/linux
fpm -s dir -t rpm \
  -n virtuallooper \
  -v 0.5.2 \
  --architecture x86_64 \
  --description "Cross-platform audio looper" \
  --url "https://github.com/AlexsdeG/VirtualLooper" \
  --license MIT \
  -C /tmp/virtuallooper-rpm-stage \
  usr/local/bin/VirtualLooper \
  usr/share/applications/virtuallooper.desktop \
  usr/share/icons/virtuallooper.png

# Move to package folder
mv virtuallooper-0.5.2-1.x86_64.rpm package/linux/

# Clean up staging directory
rm -rf /tmp/virtuallooper-rpm-stage
```

**Install on target Fedora/RHEL system:**

```bash
sudo dnf install package/linux/virtuallooper-0.5.2-1.x86_64.rpm
# or
sudo rpm -ivh package/linux/virtuallooper-0.5.2-1.x86_64.rpm
```

---

## Quick Reference: Build Commands

### Windows Release

```bash
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release -- /m
# Executable: build\bin\Release\VirtualLooper.exe
```

### Linux Release

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -- -j$(nproc)
# Executable: build/bin/VirtualLooper
```

### Windows NSIS Installer

```bash
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
cd build
cpack -G NSIS
move VirtualLooper-0.5.2-win64.exe ..\package\win\
# Installer: package/win/VirtualLooper-0.5.2-win64.exe
```

### Linux AppImage

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -- -j$(nproc)
# Then follow AppImage steps above
# Output: package/linux/VirtualLooper-0.5.2-x86_64/
```

### Linux DEB

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -- -j$(nproc)
cd build
cpack -G DEB
mv VirtualLooper-0.5.2-Linux.deb ../package/linux/virtuallooper_0.5.2_amd64.deb
# Package: package/linux/virtuallooper_0.5.2_amd64.deb
```

### Linux RPM

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -- -j$(nproc)
cd build
cpack -G RPM
mv VirtualLooper-0.5.2-Linux.rpm ../package/linux/
# Package: package/linux/VirtualLooper-0.5.2-Linux.rpm
```

---

## Troubleshooting

| Issue | Solution |
|-------|----------|
| JUCE not found | Ensure `lib/JUCE/` exists; use `-DJUCE_DIR=/custom/path` if elsewhere |
| Missing libraries on Linux | Run `ldd build/bin/VirtualLooper` and install missing `-dev` packages |
| NSIS not found on Windows | Install NSIS or add to PATH |
| CPack generator not available | Ensure CMake is up to date; check required tools are installed |
| fpm not found on Linux | Install via `gem install --user-install fpm`. Find your Ruby version: `ls ~/.local/share/gem/ruby/`. Add to PATH: `export PATH="$PATH:$HOME/.local/share/gem/ruby/X.X.X/bin"` (replace X.X.X with your version). Add to `~/.bashrc` for persistence: `echo 'export PATH="$PATH:$HOME/.local/share/gem/ruby/X.X.X/bin"' >> ~/.bashrc` |
| DEB package installs but app not in start menu | Ensure `.desktop` file is created and packaged in `/usr/share/applications/` directory. The DEB Option B instructions include this; if using CPack, add a post-install script to create the `.desktop` entry |
| AppImage fails on target | Check kernel version and GLIBC compatibility; test on representative distro |
| Permission denied (Linux) | Run `chmod +x AppDir/usr/bin/VirtualLooper` or `chmod +x *.AppImage` |

---

## Additional Resources

- [JUCE Documentation](https://docs.juce.com/)
- [CMake Documentation](https://cmake.org/cmake/help/latest/)
- [AppImage Specification](https://appimage.org/)
- [fpm Documentation](https://github.com/jordansissel/fpm/wiki)
- [NSIS Documentation](http://nsis.sourceforge.net/Docs/)
