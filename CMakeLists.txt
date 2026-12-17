# FIKH-ST - the plugin (VST3; AU on the Mac; LV2 on Linux) and the standalone app, with JUCE 8.
#   cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release
# JUCE comes from GitHub (or -DFKST_JUCE_DIR=/path/to/JUCE).
cmake_minimum_required(VERSION 3.22)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()
# Windows: build the MSVC runtime into the plugin (no MSVCP140.dll needed). Must be set before project(),
# and MSVC is not known yet there, so check WIN32. Otherwise hosts with an older runtime DLL fail to scan it.
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

file(STRINGS VERSION FKST_VERSION LIMIT_COUNT 1)
project(FIKHST VERSION ${FKST_VERSION} LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(FKST_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
set(FKST_FORMATS "" CACHE STRING "the formats (empty: VST3 and Standalone; AU on the Mac, LV2 on Linux)")
if(FKST_JUCE_DIR)
    add_subdirectory(${FKST_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

if(FKST_FORMATS)
    set(FORMATS ${FKST_FORMATS})
else()
    set(FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND FORMATS AU)
    elseif(UNIX)
        list(APPEND FORMATS LV2)
    endif()
endif()

# the sound core: the FM-1 mod's own C code, one translation unit; no fused multiply-add (as on the FM-1)
add_library(fikh_core STATIC dsp/fikh_core.c)
target_include_directories(fikh_core PUBLIC dsp)
set_target_properties(fikh_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(fikh_core PRIVATE /O2 /fp:precise)
else()
    target_compile_options(fikh_core PRIVATE -O2 -ffp-contract=off)
endif()

juce_add_plugin(FikhSt
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.png"    # the app icon (tools/icon/make_icon.py in swtd-common)
    PRODUCT_NAME "FIKH-ST"
    COMPANY_NAME "swtdr34mz"
    BUNDLE_ID "com.swtdr34mz.fikhst"
    PLUGIN_MANUFACTURER_CODE Swtd
    PLUGIN_CODE FkSt
    FORMATS ${FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    LV2URI "https://github.com/swtdr34mz-afk/FIKH-ST"
    MICROPHONE_PERMISSION_ENABLED FALSE
    # the standalone's Audio/MIDI settings have a "Bluetooth MIDI" button; without this text macOS kills the app
    BLUETOOTH_PERMISSION_ENABLED TRUE
    BLUETOOTH_PERMISSION_TEXT "FIKH-ST uses Bluetooth to connect Bluetooth MIDI keyboards and controllers.")

juce_add_binary_data(FkStData SOURCES
    fonts/FiraSans-SemiBold.ttf
    fonts/FiraSans-Bold.ttf
    fonts/AnonymousPro-Bold.ttf
    res/swtdr34mz-tag.png)

target_sources(FikhSt PRIVATE
    swtd-remote/SwtdRemote.cpp src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/Art.cpp
    src/Render3D.cpp
    src/Engine.cpp)

target_include_directories(FikhSt PRIVATE dsp src swtd-remote)

target_compile_definitions(FikhSt PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(FikhSt
    PRIVATE
        FkStData
        fikh_core
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
