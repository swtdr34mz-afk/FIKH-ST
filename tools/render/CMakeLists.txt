# The panel as a picture, headless (Linux):  cmake -S tools/render -B build-render -DFKST_JUCE_DIR=/path/to/JUCE
cmake_minimum_required(VERSION 3.22)
project(FkStRender VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(FKST_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(FKST_JUCE_DIR)
    add_subdirectory(${FKST_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()
set(R ${CMAKE_CURRENT_SOURCE_DIR}/../..)
add_library(fikh_core_r STATIC ${R}/dsp/fikh_core.c)
target_include_directories(fikh_core_r PUBLIC ${R}/dsp)
target_compile_options(fikh_core_r PRIVATE -O2 -ffp-contract=off)
set(FK_SRC ${R}/swtd-remote/SwtdRemote.cpp ${R}/src/PluginProcessor.cpp ${R}/src/PluginEditor.cpp ${R}/src/Art.cpp ${R}/src/Render3D.cpp ${R}/src/Engine.cpp)
set(FK_DEFS
    JucePlugin_Name="FIKH-ST" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0
    JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0
    JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XSHM=0 JUCE_USE_XRENDER=0 JUCE_USE_XCURSOR=0
    JUCE_MODAL_LOOPS_PERMITTED=0)
juce_add_binary_data(FkStRenderData SOURCES
    ${R}/fonts/FiraSans-SemiBold.ttf ${R}/fonts/FiraSans-Bold.ttf ${R}/fonts/AnonymousPro-Bold.ttf ${R}/res/swtdr34mz-tag.png)
foreach(t fkst_render fkst_ui_test fkst_race_test)
    juce_add_console_app(${t} PRODUCT_NAME "${t}")
    target_include_directories(${t} PRIVATE ${R}/dsp ${R}/src ${R}/swtd-remote)
    target_compile_definitions(${t} PRIVATE ${FK_DEFS})
    target_link_libraries(${t} PRIVATE FkStRenderData fikh_core_r juce::juce_audio_utils juce::juce_recommended_config_flags)
endforeach()
target_sources(fkst_render PRIVATE render.cpp ${FK_SRC})
target_sources(fkst_ui_test PRIVATE ui_test.cpp ${FK_SRC})
target_sources(fkst_race_test PRIVATE race_test.cpp ${FK_SRC})
