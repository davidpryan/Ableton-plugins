cmake_minimum_required(VERSION 3.22)
project(Compressor VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(COMP_BUILD_TESTS "Build the JUCE-free engine test (Tests/engine_test.cpp)" OFF)
option(COMP_TESTS_ONLY  "With COMP_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(COMP_BUILD_TESTS)
    add_executable(compressor_engine_test Tests/engine_test.cpp Source/DSP/Engine.cpp)
    target_include_directories(compressor_engine_test PRIVATE Source)
    if(NOT MSVC)
        target_compile_options(compressor_engine_test PRIVATE -O2)
    endif()
    enable_testing()
    add_test(NAME compressor_engine_test COMMAND compressor_engine_test)
    if(COMP_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Compressor
    COMPANY_NAME "OlAudio"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Cmpr
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Compressor"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION}
    VST3_CATEGORIES Fx Dynamics)

target_sources(Compressor PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/ParamLayout.cpp
    Source/PresetManager.cpp Source/FactoryPresets.cpp Source/DSP/Engine.cpp)
target_include_directories(Compressor PRIVATE Source)
target_compile_definitions(Compressor PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(Compressor
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(MSVC)
    target_compile_options(Compressor PRIVATE /O2)
endif()

# Renders the editor to PNG (run under xvfb-run on Linux): CompressorScreenshot <output dir>
option(COMP_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(COMP_BUILD_SCREENSHOT)
    juce_add_console_app(CompressorScreenshot PRODUCT_NAME "CompressorScreenshot")
    target_sources(CompressorScreenshot PRIVATE
        Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/ParamLayout.cpp
        Source/PresetManager.cpp Source/FactoryPresets.cpp Source/DSP/Engine.cpp Tests/Screenshot.cpp)
    target_include_directories(CompressorScreenshot PRIVATE Source)
    target_compile_definitions(CompressorScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Compressor" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(CompressorScreenshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
