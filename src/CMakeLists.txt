# JUCE Loop Station Project
# src/CMakeLists.txt

# Add GUI application (instead of plugin)
juce_add_gui_app(JUCELoopStation
    PRODUCT_NAME "VirtualLooper"
    COMPANY_NAME "Pro-Grammer"
    COMPANY_COPYRIGHT "Copyright © 2025 Pro-Grammer"
    COMPANY_WEBSITE "https://pro-grammer.de"
    COMPANY_EMAIL "info@pro-grammer.de"
    VERSION "0.5.2"
    ICON_BIG "${CMAKE_SOURCE_DIR}/assets/logo.png"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "VirtualLooper requires microphone access for audio recording."
)

# Set C++ standard
target_compile_features(JUCELoopStation PUBLIC cxx_std_17)

# Set compiler definitions
target_compile_definitions(JUCELoopStation
    PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=1
    JUCE_REPORT_APP_USAGE=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_JACK=1
    JUCE_WASAPI=1
    JUCE_ASIO=1

    ### RELEASE
    # Add release-specific definitions
    $<$<CONFIG:Release>:NDEBUG=1>
    $<$<CONFIG:Release>:JUCE_CHECK_MEMORY_LEAKS=0>
)

# Add binary data resources (if needed)
# Uncomment and customize this if you have assets like images, fonts, etc.
juce_add_binary_data(LoopStationBinaryData
   SOURCES
   ${CMAKE_SOURCE_DIR}/assets/logo.png
#    ${CMAKE_SOURCE_DIR}/assets/fonts/default_font.ttf
   ${CMAKE_SOURCE_DIR}/assets/effects.json
   ${CMAKE_SOURCE_DIR}/assets/menu.json
)

# Generate JUCE header
juce_generate_juce_header(JUCELoopStation)

# Add source files
target_sources(JUCELoopStation PRIVATE
    # Main files
    Main.cpp
    MainComponent.cpp
    AudioEngine.cpp
    AudioDevice.cpp
    AudioSessionManager.cpp
    EffectsProcessor.cpp
    LoopTrack.cpp
    SettingsManager.cpp
    KeybindingManager.cpp
    
    # UI Components
    UI/LoopTrackComponent.cpp
    UI/HeaderComponent.cpp
    # UI/EffectsPanel.cpp
    UI/SettingsWindow.cpp
    UI/MenuStateManager.cpp
    UI/KeybindingsTab.cpp
    UI/InputController.cpp
    UI/OscillatorComponent.cpp
    
    # Tests
    Tests/TestRunner.cpp
    Tests/EffectTests/ElectricEffectTests.cpp
    # Tests/TestSuite.h (header only)

    Effects/Extra/OLAPitchShifter.cpp
    Effects/Extra/PhaseVocoderPitchShifter.cpp
    Effects/Extra/PitchDetector.cpp

    Effects/Input/DelayEffect.cpp
    Effects/Input/PanningDelayEffect.cpp
    Effects/Input/ChorusEffect.cpp
    Effects/Input/RadioEffect.cpp
    Effects/Input/VoCoderEffect.cpp

    Effects/Track/BeatRepeatEffect.cpp
    Effects/Track/TrackBeatRepeatEffect.cpp
    Effects/Track/BeatShiftEffect.cpp
)

# Add include directories
target_include_directories(JUCELoopStation
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

# Link with JUCE modules
target_link_libraries(JUCELoopStation
    PRIVATE
        # Add binary data if you enabled it above
        LoopStationBinaryData
        
        # Audio related modules
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_audio_utils
        
        # Core modules
        juce::juce_core
        juce::juce_data_structures
        juce::juce_dsp
        juce::juce_events
        
        # GUI modules
        juce::juce_graphics
        juce::juce_gui_basics
        juce::juce_gui_extra
        
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
# Copy effects.json and menu.json to the build directory
set_source_files_properties(
    ${CMAKE_SOURCE_DIR}/assets/effects.json 
    ${CMAKE_SOURCE_DIR}/assets/menu.json 
    PROPERTIES MACOSX_PACKAGE_LOCATION Resources
)
# target_sources(JUCELoopStation PRIVATE 
#     ${CMAKE_SOURCE_DIR}/assets/effects.json 
#     ${CMAKE_SOURCE_DIR}/assets/menu.json
# )
target_sources(JUCELoopStation PRIVATE 
    ${CMAKE_SOURCE_DIR}/assets/effects.json 
    ${CMAKE_SOURCE_DIR}/assets/menu.json
)
# add_custom_command(
#     TARGET JUCELoopStation POST_BUILD
#     COMMAND ${CMAKE_COMMAND} -E copy
#         "${CMAKE_SOURCE_DIR}/assets/effects.json"
#         "$<TARGET_FILE_DIR:JUCELoopStation>/effects.json"
#     COMMENT "Copying effects.json to build directory"
# )

# Set output directory
set_target_properties(JUCELoopStation PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    ### RELEASE
    # Enable release optimizations
    $<$<CONFIG:Release>:INTERPROCEDURAL_OPTIMIZATION ON>
    $<$<CONFIG:Release>:POSITION_INDEPENDENT_CODE ON>
)

# Set Visual Studio startup project
if(MSVC)
    set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT JUCELoopStation)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
