cmake_minimum_required(VERSION 3.22)

project(Throwback VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(MSVC)
    add_compile_options(/utf-8)
    # Static runtime: the plugin does not depend on the VC++ redistributable.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---------------------------------------------------------------------------
# JUCE: use a local checkout if JUCE_DIR is given, otherwise download it.
# ---------------------------------------------------------------------------
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

option(TB_BUILD_PLUGIN "Build the plugin (VST3 + Standalone)" ON)
option(TB_BUILD_TESTS "Build the offline DSP test tool" ON)

set(TB_DEFINES
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

set(TB_DSP_SOURCES
    Source/DSP/Degradation.cpp
    Source/DSP/MemoryEngine.cpp
    Source/DSP/BlurReverb.cpp
    Source/Presets/PresetManager.cpp)

if(TB_BUILD_PLUGIN)
juce_add_plugin(Throwback
    COMPANY_NAME "Sekko's Lab"
    COMPANY_WEBSITE ""
    BUNDLE_ID com.sekkoslab.throwback
    PLUGIN_MANUFACTURER_CODE Skko
    PLUGIN_CODE Thrb
    FORMATS VST3 Standalone
    PRODUCT_NAME "Throwback"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Delay Distortion
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(ThrowbackAssets
    HEADER_NAME TBAssets.h
    NAMESPACE TBAssets
    SOURCES
        Resources/painting_bg.jpg
        Resources/girl.png
        Resources/frame.png
        Resources/knob_base.png
        Resources/knob_top.png
        Resources/knob_light.png
        Resources/flower0.png
        Resources/flower1.png
        Resources/flower2.png
        Resources/flower3.png
        Resources/flower4.png
        Resources/flower5.png
        Resources/flower6.png
        Resources/flower7.png
        Resources/factory_presets.json
        Resources/fonts/MonsieurLaDoulaise-Regular.ttf
        Resources/fonts/CormorantGaramond-Regular.ttf
        Resources/fonts/CormorantGaramond-Italic.ttf
        Resources/fonts/CormorantGaramond-Bold.ttf)

target_sources(Throwback PRIVATE
    ${TB_DSP_SOURCES}
    Source/Plugin/PluginProcessor.cpp
    Source/Plugin/PluginEditor.cpp
    Source/UI/Theme.cpp
    Source/UI/Knob.cpp
    Source/UI/PaintingView.cpp
    Source/UI/AdvancedPanel.cpp
    Source/UI/PresetBrowser.cpp)

target_include_directories(Throwback PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
target_compile_definitions(Throwback PUBLIC ${TB_DEFINES})

target_link_libraries(Throwback
    PRIVATE
        ThrowbackAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
endif()

# Developer tool: renders the editor to PNG (not built by the CI workflow).
option(TB_BUILD_SNAPSHOT "Build the UI snapshot tool" OFF)
if(TB_BUILD_PLUGIN AND TB_BUILD_SNAPSHOT)
    juce_add_console_app(tbsnap PRODUCT_NAME "tbsnap")
    target_sources(tbsnap PRIVATE tools/tbsnap.cpp
        ${TB_DSP_SOURCES}
        Source/Plugin/PluginProcessor.cpp
        Source/Plugin/PluginEditor.cpp
        Source/UI/Theme.cpp
        Source/UI/Knob.cpp
        Source/UI/PaintingView.cpp
        Source/UI/AdvancedPanel.cpp
        Source/UI/PresetBrowser.cpp)
    target_include_directories(tbsnap PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
    target_compile_definitions(tbsnap PRIVATE ${TB_DEFINES} JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(tbsnap PRIVATE ThrowbackAssets juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
endif()

# ---------------------------------------------------------------------------
# Offline test tool: runs the engine on a synthetic signal and checks limits.
# ---------------------------------------------------------------------------
if(TB_BUILD_TESTS)
    juce_add_console_app(tbtest PRODUCT_NAME "tbtest")
    target_sources(tbtest PRIVATE tools/tbtest.cpp ${TB_DSP_SOURCES})
    target_include_directories(tbtest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
    target_compile_definitions(tbtest PRIVATE ${TB_DEFINES} JUCE_STANDALONE_APPLICATION=1 TB_NO_ASSETS=1)
    target_link_libraries(tbtest
        PRIVATE
            juce::juce_audio_basics
            juce::juce_audio_processors
            juce::juce_dsp
            juce::juce_core
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
