# JUCE Loop Station Project
# src/CMakeLists.txt

set(VIRTUALLOOPER_SHARED_SOURCES
    # Core files
    MainComponent.cpp
    AudioEngine.cpp
    AudioDevice.cpp
    AudioSessionManager.cpp
    EffectsProcessor.cpp
    LoopTrack.cpp
    SettingsManager.cpp
    KeybindingManager.cpp

    # MIDI
    Midi/MidiMapper.cpp
    Midi/MidiInputManager.cpp
    Midi/MidiFeedback.cpp

    # UI Components
    UI/LoopTrackComponent.cpp
    UI/HeaderComponent.cpp
    # UI/EffectsPanel.cpp
    UI/SettingsWindow.cpp
    UI/MenuStateManager.cpp
    UI/KeybindingsTab.cpp
    UI/MidiTab.cpp
    UI/InputController.cpp
    UI/OscillatorComponent.cpp

    # Effects
    Effects/Extra/OLAPitchShifter.cpp
    Effects/Extra/PhaseVocoderPitchShifter.cpp
    Effects/Extra/PitchDetector.cpp

    Effects/Input/DelayEffect.cpp
    Effects/Input/PanningDelayEffect.cpp
    Effects/Input/ChorusEffect.cpp
    Effects/Input/RadioEffect.cpp
    Effects/Input/VoCoderEffect.cpp

    Effects/Track/BeatRepeatEffect.cpp
    Effects/Track/BeatShiftEffect.cpp
    Effects/Track/VinylFlickEffect.cpp
)

set(VIRTUALLOOPER_COMMON_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=1
    JUCE_REPORT_APP_USAGE=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_JACK=${VL_JUCE_JACK}
    JUCE_WASAPI=1
    JUCE_ASIO=${VL_JUCE_ASIO}
    VL_GIT_COMMIT="${VL_GIT_COMMIT}"
    JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}"
    $<$<CONFIG:Debug>:JUCE_CHECK_MEMORY_LEAKS=1>
    $<$<CONFIG:Release>:NDEBUG=1>
    $<$<CONFIG:Release>:JUCE_CHECK_MEMORY_LEAKS=0>
)

set(VIRTUALLOOPER_JUCE_MODULES
    LoopStationBinaryData
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_core
    juce::juce_data_structures
    juce::juce_dsp
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics
    juce::juce_gui_extra
)

# Add binary data resources
juce_add_binary_data(LoopStationBinaryData
    SOURCES
    ${CMAKE_SOURCE_DIR}/assets/logo.png
    ${CMAKE_SOURCE_DIR}/assets/effects.json
    ${CMAKE_SOURCE_DIR}/assets/menu.json
)

# ============================================================================
# GUI Application Target
# ============================================================================
juce_add_gui_app(JUCELoopStation
    PRODUCT_NAME "VirtualLooper"
    COMPANY_NAME "Pro-Grammer"
    COMPANY_COPYRIGHT "Copyright © 2025 Pro-Grammer"
    COMPANY_WEBSITE "https://pro-grammer.de"
    COMPANY_EMAIL "info@pro-grammer.de"
    VERSION "${PROJECT_VERSION}"
    ICON_BIG "${CMAKE_SOURCE_DIR}/assets/logo.png"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "VirtualLooper requires microphone access for audio recording."
)

target_compile_features(JUCELoopStation PUBLIC cxx_std_17)
target_compile_definitions(JUCELoopStation PUBLIC ${VIRTUALLOOPER_COMMON_DEFINITIONS})
juce_generate_juce_header(JUCELoopStation)

target_sources(JUCELoopStation PRIVATE
    Main.cpp
    ${VIRTUALLOOPER_SHARED_SOURCES}
)

target_include_directories(JUCELoopStation PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(JUCELoopStation
    PRIVATE
        ${VIRTUALLOOPER_JUCE_MODULES}
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/assets/effects.json
    ${CMAKE_SOURCE_DIR}/assets/menu.json
    PROPERTIES MACOSX_PACKAGE_LOCATION Resources
)
target_sources(JUCELoopStation PRIVATE
    ${CMAKE_SOURCE_DIR}/assets/effects.json
    ${CMAKE_SOURCE_DIR}/assets/menu.json
)

set_target_properties(JUCELoopStation PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    $<$<CONFIG:Release>:INTERPROCEDURAL_OPTIMIZATION ON>
    $<$<CONFIG:Release>:POSITION_INDEPENDENT_CODE ON>
)

# Security hardening flags (Plan 11 Part B)
if(MSVC)
    target_compile_options(JUCELoopStation PRIVATE /guard:cf)
    target_link_options(JUCELoopStation PRIVATE /guard:cf /DYNAMICBASE /NXCOMPAT)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(JUCELoopStation PRIVATE
        -fstack-protector-strong
        $<$<CONFIG:Release>:-D_FORTIFY_SOURCE=2>
    )
    if(UNIX AND NOT APPLE)
        target_link_options(JUCELoopStation PRIVATE -Wl,-z,relro,-z,now)
    endif()
endif()

# ============================================================================
# Console Test Runner Target
# ============================================================================
if(VIRTUALLOOPER_BUILD_TESTS)
    juce_add_console_app(VirtualLooperTests
        PRODUCT_NAME "VirtualLooperTests"
        COMPANY_NAME "Pro-Grammer"
        VERSION "${PROJECT_VERSION}"
    )

    target_compile_features(VirtualLooperTests PUBLIC cxx_std_17)
    target_compile_definitions(VirtualLooperTests PUBLIC ${VIRTUALLOOPER_COMMON_DEFINITIONS})
    juce_generate_juce_header(VirtualLooperTests)

    target_sources(VirtualLooperTests PRIVATE
        Tests/TestMain.cpp
        Tests/TestRunner.cpp
        Tests/EffectTests/ElectricEffectTests.cpp
        ${VIRTUALLOOPER_SHARED_SOURCES}
    )

    target_include_directories(VirtualLooperTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

    target_link_libraries(VirtualLooperTests
        PRIVATE
            ${VIRTUALLOOPER_JUCE_MODULES}
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    set_target_properties(VirtualLooperTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )

    add_test(NAME VirtualLooperTests COMMAND VirtualLooperTests)
endif()

# Set Visual Studio startup project
if(MSVC)
    set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT JUCELoopStation)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
