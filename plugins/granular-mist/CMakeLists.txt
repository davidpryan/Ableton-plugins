cmake_minimum_required(VERSION 3.22)
project(GranularMist VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: use a local checkout if JUCE_DIR is given, otherwise fetch a pinned release.
include(FetchContent)
if (JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(juce)
endif()

juce_add_plugin(GranularMist
    COMPANY_NAME "OlAudio"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Gmst
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Granular Mist"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx
    BUNDLE_ID com.olaudio.granularmist)

target_sources(GranularMist PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Params.cpp Source/Morph.cpp
    Source/PresetManager.cpp Source/FactoryPresets.cpp Source/DSP/MistEngine.cpp)

target_compile_definitions(GranularMist PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(GranularMist PRIVATE
    juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

if (MSVC)
    target_compile_options(GranularMist PRIVATE /O2 /fp:fast)
else()
    target_compile_options(GranularMist PRIVATE -O3)
endif()

# Standalone DSP test (no JUCE): cmake -DMIST_BUILD_TESTS=ON
option(MIST_BUILD_TESTS "Build DSP unit tests" OFF)
if (MIST_BUILD_TESTS)
    add_executable(mist_engine_test Tests/engine_test.cpp Source/DSP/MistEngine.cpp)
    target_include_directories(mist_engine_test PRIVATE Source/DSP)
endif()

# Editor screenshot tool (run under xvfb-run on Linux): cmake -DMIST_BUILD_SCREENSHOT=ON
option(MIST_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if (MIST_BUILD_SCREENSHOT)
    juce_add_console_app(GranularMistScreenshot PRODUCT_NAME "GranularMistScreenshot")
    target_sources(GranularMistScreenshot PRIVATE
        Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Params.cpp Source/Morph.cpp
        Source/PresetManager.cpp Source/FactoryPresets.cpp Source/DSP/MistEngine.cpp Tests/Screenshot.cpp)
    target_include_directories(GranularMistScreenshot PRIVATE Source)
    target_compile_definitions(GranularMistScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Granular Mist" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(GranularMistScreenshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
