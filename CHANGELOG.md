# Changelog

All notable changes to VirtualLooper are documented in this file.

## [0.5.3] - 2027-01-01

### Added
- Separate `VirtualLooperTests` console test runner executable with CTest integration (`VIRTUALLOOPER_BUILD_TESTS` option, default `ON`).
- `--test-filter=<text>` flag in the test runner to execute matching suites only.
- Expected-failure support (`registerExpectedFailure` / `markExpectedFailure`) and `expectNear` tolerance helper in `TestSuite`.
- Deterministic headless `EngineRig` test helper (`src/Tests/Helpers/EngineRig.h`) with signal generators (`impulse`, `constant`, `sine`, `sweep`) and measurement utilities (`firstSampleAbove`, `rms`, `maxJump`, `strongestFrequency`).
- Optional custom settings directory overrides for `SettingsManager` and `KeybindingManager`, and headless `openAudioDevice` option for `MainComponent`, isolating UI tests from user settings and hardware audio devices.
- GitHub Actions CI workflow (`.github/workflows/build.yml`) with Linux release + CTest, Linux ASan/UBSan, Windows build-only, and macOS build-only jobs.

### Changed
- `TestRunner::runAllTests()` now returns the failure count and prints failures and summaries to stdout in addition to `test_log.txt`; `VirtualLooperTests` exits with non-zero status on unexpected failures or unexpected passes.
- Removed test sources, `--run-tests`, and the "Run System Tests" menu entry from the `JUCELoopStation` application binary.
- Updated `AudioEngineTests`, `LoopTrackTests`, `RobotEffectTests`, `ChorusEffectTests`, and `HeaderComponentTests` to use tolerant float comparisons (`expectNear`).
- Marked known failing effect tests tracked by plans 05 and 06 as expected failures.
- Aligned version strings across `CMakeLists.txt`, `src/CMakeLists.txt`, `src/Main.cpp`, and `CPACK_PACKAGE_VERSION` to `0.5.3`.

## [0.5.2]

- Previous release tag.
- Updated README with screenshot and updated `BUILD.md` for Windows and Linux Fedora RPM packaging.

## 2024-12-04

- Added an additional debug configuration for Visual Studio (by @kinoshita-lab [#5](https://github.com/tomoyanonymous/juce_cmake_vscode_example/pull/5))
- Changed the default version of JUCE to 8.0.4 (by @kinoshita-lab [#6](https://github.com/tomoyanonymous/juce_cmake_vscode_example/pull/6))
- Updated an instruction, especially for windows users.

## 2023-01-09

Changed the default version of JUCE to 7.0.3.
