cmake_minimum_required(VERSION 3.22)
project(SeedSynth VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SEEDSYNTH_BUILD_TESTS "Build the engine tests" OFF)
option(SEEDSYNTH_TESTS_ONLY "Only build the engine tests (no JUCE)" OFF)
option(SEEDSYNTH_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)

set(SEEDSYNTH_ENGINE_SOURCES
    Source/Engine/SynthEngine.cpp
    Source/Engine/Garden.cpp
    Source/Engine/Matcher.cpp
    Source/Presets.cpp)

if(SEEDSYNTH_BUILD_TESTS OR SEEDSYNTH_TESTS_ONLY)
    add_executable(seedsynth_engine_test Tests/engine_test.cpp ${SEEDSYNTH_ENGINE_SOURCES})
    target_include_directories(seedsynth_engine_test PRIVATE Source)
    target_compile_features(seedsynth_engine_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(seedsynth_engine_test PRIVATE /fp:fast /O2 /W3)
    else()
        target_compile_options(seedsynth_engine_test PRIVATE -ffast-math -O2 -Wall -Wextra)
    endif()
endif()

if(SEEDSYNTH_TESTS_ONLY)
    return()
endif()

# Pass -DJUCE_DIR=/path/to/JUCE to use a local checkout; otherwise JUCE is fetched at configure time.
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(SEEDSYNTH_PLUGIN_SOURCES
    Source/PluginProcessor.cpp
    Source/UI/LookAndFeel.cpp
    Source/UI/Views.cpp
    Source/UI/PluginEditor.cpp)

juce_add_plugin(SeedSynth
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.seedsynth"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Sdsy
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Seed Synth"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    DESCRIPTION "Evolutionary synth: grow patches from a seed, or match a sound")

target_sources(SeedSynth PRIVATE ${SEEDSYNTH_ENGINE_SOURCES} ${SEEDSYNTH_PLUGIN_SOURCES})
target_include_directories(SeedSynth PRIVATE Source)
target_compile_definitions(SeedSynth PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(SeedSynth
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(MSVC)
    target_compile_options(SeedSynth PRIVATE /fp:fast)
else()
    target_compile_options(SeedSynth PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum -Wno-sign-conversion
        -Wno-conversion -Wno-implicit-float-conversion -Wno-float-conversion)
endif()

# Renders the editor to PNG (run under xvfb-run on Linux): SeedSynthScreenshot <output dir>
if(SEEDSYNTH_BUILD_SCREENSHOT)
    juce_add_console_app(SeedSynthScreenshot PRODUCT_NAME "SeedSynthScreenshot")
    target_sources(SeedSynthScreenshot PRIVATE ${SEEDSYNTH_ENGINE_SOURCES} ${SEEDSYNTH_PLUGIN_SOURCES} Tests/Screenshot.cpp)
    target_include_directories(SeedSynthScreenshot PRIVATE Source)
    target_compile_definitions(SeedSynthScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Seed Synth" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="1.0.0")
    target_link_libraries(SeedSynthScreenshot PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
    if(NOT MSVC)
        target_compile_options(SeedSynthScreenshot PRIVATE -ffast-math)
    endif()
endif()
