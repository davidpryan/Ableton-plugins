cmake_minimum_required(VERSION 3.22)
project(BloomVerb VERSION 1.0.0 LANGUAGES C CXX)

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

juce_add_plugin(BloomVerb
    COMPANY_NAME "BloomAudio"
    PLUGIN_MANUFACTURER_CODE Blmx
    PLUGIN_CODE Blvb
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Bloom Verb"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Reverb
    BUNDLE_ID com.bloomaudio.bloomverb)

target_sources(BloomVerb PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Params.cpp
    Source/PresetManager.cpp Source/FactoryPresets.cpp Source/DSP/BloomEngine.cpp Source/DSP/ClassicModes.cpp)

target_compile_definitions(BloomVerb PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(BloomVerb PRIVATE
    juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

if (MSVC)
    target_compile_options(BloomVerb PRIVATE /O2 /fp:fast)
else()
    target_compile_options(BloomVerb PRIVATE -O3)
endif()

# Standalone DSP test (no JUCE): cmake -DBLOOM_BUILD_TESTS=ON
option(BLOOM_BUILD_TESTS "Build DSP unit tests" OFF)
if (BLOOM_BUILD_TESTS)
    add_executable(bloom_engine_test Tests/engine_test.cpp Source/DSP/BloomEngine.cpp Source/DSP/ClassicModes.cpp)
    target_include_directories(bloom_engine_test PRIVATE Source/DSP)
endif()
