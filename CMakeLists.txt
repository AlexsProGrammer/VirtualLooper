cmake_minimum_required(VERSION 3.15)

PROJECT(JUCE_LOOP_STATION
LANGUAGES C CXX
VERSION 0.5.12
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

# Platform-specific includes
if(WIN32)
    include_directories("C:/Program Files/JACK2/include")
    include_directories("D:/asiosdk/common")
elseif(APPLE)
    include_directories("/usr/local/include")
    include_directories("/usr/local/include/asiosdk")
elseif(UNIX)
    include_directories("/usr/include/jack")
    include_directories("/usr/include/asiosdk")
endif()

# Enable JUCE. Do not use find_package to prevent mixing up with one globally installed.
add_subdirectory(lib/JUCE)

option(VIRTUALLOOPER_BUILD_TESTS "Build the VirtualLooperTests console test runner" ON)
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
    set(CPACK_PACKAGE_VERSION "0.5.12")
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
