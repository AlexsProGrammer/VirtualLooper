cmake_minimum_required(VERSION 3.22)

project(VirtualLooper
    LANGUAGES C CXX
    VERSION 0.5.13
)

### Start RELEASE
# Set Release as default build type if not specified
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Static linking configuration
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build static libraries")

# JUCE static linking options
set(JUCE_BUILD_EXTRAS OFF CACHE BOOL "Don't build JUCE Extras")
set(JUCE_BUILD_EXAMPLES OFF CACHE BOOL "Don't build JUCE Examples")

# Windows-specific static runtime settings
if(MSVC)
    # Use static runtime libraries for Release builds
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
### End RELEASE

# for clang-tidy(this enables finding system header files)
if(CMAKE_EXPORT_COMPILE_COMMANDS)
    set(CMAKE_CXX_STANDARD_INCLUDE_DIRECTORIES ${CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES})
endif()

# ============================================================================
# Git commit hash (for About dialog)
# ============================================================================
set(VL_GIT_COMMIT "unknown")
find_package(Git QUIET)
if(GIT_FOUND AND EXISTS "${CMAKE_SOURCE_DIR}/.git")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse --short HEAD
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        OUTPUT_VARIABLE VL_GIT_COMMIT_RAW
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
    if(VL_GIT_COMMIT_RAW)
        set(VL_GIT_COMMIT "${VL_GIT_COMMIT_RAW}")
    endif()
endif()
message(STATUS "VirtualLooper ${PROJECT_VERSION} (commit ${VL_GIT_COMMIT})")

# ============================================================================
# Optional Audio Backends & Build Options
# ============================================================================
option(VL_ENABLE_ASIO "Enable Steinberg ASIO backend on Windows (requires ASIO_SDK_DIR)" OFF)
set(ASIO_SDK_DIR "" CACHE PATH "Path to the Steinberg ASIO SDK directory (containing common/)")

set(VL_JACK_DEFAULT OFF)
if(UNIX AND NOT APPLE)
    find_path(VL_JACK_INCLUDE_DIR jack/jack.h)
    if(VL_JACK_INCLUDE_DIR)
        set(VL_JACK_DEFAULT ON)
    endif()
endif()
option(VL_ENABLE_JACK "Enable JACK audio backend on Linux" ${VL_JACK_DEFAULT})

option(VIRTUALLOOPER_BUILD_TESTS "Build the VirtualLooperTests console test runner" ON)

if(VL_ENABLE_ASIO)
    if(NOT WIN32)
        message(FATAL_ERROR "VL_ENABLE_ASIO is only supported on Windows.")
    endif()
    if(NOT ASIO_SDK_DIR OR NOT EXISTS "${ASIO_SDK_DIR}/common/iasiodrv.h")
        message(FATAL_ERROR
            "VL_ENABLE_ASIO is ON, but ASIO_SDK_DIR ('${ASIO_SDK_DIR}') does not contain common/iasiodrv.h.\n"
            "Set -DASIO_SDK_DIR=/path/to/asiosdk or disable with -DVL_ENABLE_ASIO=OFF.")
    endif()
    set(VL_JUCE_ASIO 1)
    include_directories("${ASIO_SDK_DIR}/common")
    message(STATUS "ASIO backend: ENABLED (${ASIO_SDK_DIR})")
else()
    set(VL_JUCE_ASIO 0)
    message(STATUS "ASIO backend: DISABLED (enable with -DVL_ENABLE_ASIO=ON -DASIO_SDK_DIR=...)")
endif()

if(VL_ENABLE_JACK)
    find_path(VL_JACK_INCLUDE_DIR jack/jack.h)
    if(NOT VL_JACK_INCLUDE_DIR)
        message(FATAL_ERROR
            "VL_ENABLE_JACK is ON, but jack/jack.h was not found.\n"
            "Install JACK development headers or disable with -DVL_ENABLE_JACK=OFF.")
    endif()
    set(VL_JUCE_JACK 1)
    message(STATUS "JACK backend: ENABLED (${VL_JACK_INCLUDE_DIR})")
else()
    set(VL_JUCE_JACK 0)
    message(STATUS "JACK backend: DISABLED")
endif()

# ============================================================================
# JUCE Submodule
# ============================================================================
if(NOT EXISTS "${CMAKE_SOURCE_DIR}/lib/JUCE/CMakeLists.txt")
    message(FATAL_ERROR
        "JUCE submodule not found in lib/JUCE.\n"
        "Run: git submodule update --init")
endif()

# Enable JUCE. Do not use find_package to prevent mixing up with one globally installed.
add_subdirectory(lib/JUCE)

if(VIRTUALLOOPER_BUILD_TESTS)
    enable_testing()
endif()

add_subdirectory(src)

# ============================================================================
# Install and Packaging Configuration
# ============================================================================

if(WIN32)
    # Windows NSIS installer configuration
    set(CPACK_GENERATOR "NSIS")
    set(CPACK_PACKAGE_NAME "VirtualLooper")
    set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
    set(CPACK_PACKAGE_VENDOR "Pro-Grammer")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "VirtualLooper - Cross-platform audio looper")
    set(CPACK_PACKAGE_INSTALL_DIRECTORY "VirtualLooper")
    
    # NSIS specific settings
    set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
    set(CPACK_NSIS_CREATE_ICONS_EXTRA "CreateDirectory '$SMPROGRAMS\\\\$STARTMENU_FOLDER'\nCreateShortCut '$SMPROGRAMS\\\\$STARTMENU_FOLDER\\\\VirtualLooper.lnk' '$INSTDIR\\\\bin\\\\VirtualLooper.exe'")
    set(CPACK_NSIS_DELETE_ICONS_EXTRA "Delete '$SMPROGRAMS\\\\$STARTMENU_FOLDER\\\\VirtualLooper.lnk'")
    
    # Install target
    install(TARGETS JUCELoopStation
        RUNTIME DESTINATION bin
        COMPONENT applications
    )
    
    # Install assets
    install(DIRECTORY ${CMAKE_SOURCE_DIR}/assets/
        DESTINATION assets
        COMPONENT assets
        PATTERN "*.json"
        PATTERN "*.png"
    )
    
    # Only package the things we actually want!
    set(CPACK_COMPONENTS_ALL applications assets)
    
    include(CPack)
endif()
