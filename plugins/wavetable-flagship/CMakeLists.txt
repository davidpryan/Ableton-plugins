cmake_minimum_required(VERSION 3.22)

project(Tessera VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ---------------------------------------------------------------------------
# JUCE: pass -DJUCE_DIR=/path/to/JUCE to use a local checkout, otherwise it
# is fetched from GitHub at configure time.
# ---------------------------------------------------------------------------
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

option(TESSERA_BUILD_TESTS "Build the offline DSP test harness" ON)

set(TESSERA_FORMATS AU VST3 Standalone)

juce_add_plugin(Tessera
    COMPANY_NAME "Hearth Audio"
    COMPANY_WEBSITE "https://github.com/davidpryan/Ableton-plugins"
    BUNDLE_ID com.hearthaudio.tessera
    PLUGIN_MANUFACTURER_CODE Hrth
    PLUGIN_CODE Tsra
    FORMATS ${TESSERA_FORMATS}
    PRODUCT_NAME "Tessera"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    DESCRIPTION "Tessera wavetable synthesizer")

file(GLOB_RECURSE TESSERA_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h)
target_sources(Tessera PRIVATE ${TESSERA_SOURCES})
target_include_directories(Tessera PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)

target_compile_definitions(Tessera PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Tessera
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(Tessera PRIVATE /fp:fast)
else()
    target_compile_options(Tessera PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum)
endif()

# ---------------------------------------------------------------------------
# Offline test harness: renders notes through the full engine without a host.
# ---------------------------------------------------------------------------
if(TESSERA_BUILD_TESTS)
    juce_add_console_app(TesseraTests PRODUCT_NAME "TesseraTests")
    file(GLOB_RECURSE TESSERA_DSP_SOURCES CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/Source/dsp/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Source/params/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Source/presets/*.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/Source/PluginProcessor.cpp)
    target_sources(TesseraTests PRIVATE ${TESSERA_DSP_SOURCES}
        ${CMAKE_CURRENT_SOURCE_DIR}/Tests/TestMain.cpp)
    target_include_directories(TesseraTests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
    target_compile_definitions(TesseraTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 TESSERA_HEADLESS=1
        JucePlugin_Name="Tessera" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0
        JucePlugin_VersionString="1.0.0")
    target_link_libraries(TesseraTests PRIVATE
        juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
        juce::juce_recommended_config_flags)
    if(MSVC)
        target_compile_options(TesseraTests PRIVATE /fp:fast)
    else()
        target_compile_options(TesseraTests PRIVATE -ffast-math)
    endif()
endif()

# ---------------------------------------------------------------------------
# UI screenshot tool: renders every editor page to PNG files (run under xvfb-run).
# ---------------------------------------------------------------------------
option(TESSERA_BUILD_SCREENSHOT "Build the editor screenshot tool" ON)
if(TESSERA_BUILD_SCREENSHOT)
    juce_add_console_app(TesseraScreenshot PRODUCT_NAME "TesseraScreenshot")
    file(GLOB_RECURSE TESSERA_ALL_SOURCES CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp)
    target_sources(TesseraScreenshot PRIVATE ${TESSERA_ALL_SOURCES}
        ${CMAKE_CURRENT_SOURCE_DIR}/Tests/Screenshot.cpp)
    target_include_directories(TesseraScreenshot PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/Source)
    target_compile_definitions(TesseraScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Tessera" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0
        JucePlugin_VersionString="1.0.0")
    target_link_libraries(TesseraScreenshot PRIVATE
        juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp
        juce::juce_recommended_config_flags)
    if(NOT MSVC)
        target_compile_options(TesseraScreenshot PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum)
    endif()
endif()
