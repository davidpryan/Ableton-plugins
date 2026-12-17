cmake_minimum_required(VERSION 3.22)
project(MotionFX VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(MOTIONFX_BUILD_TESTS "Build the JUCE-free engine test (Tests/engine_test.cpp)" OFF)
option(MOTIONFX_TESTS_ONLY  "With MOTIONFX_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(MOTIONFX_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp)
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(MOTIONFX_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(MotionFX
    COMPANY_NAME "OlAudio"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Mtfx
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Motion FX"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION}
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    VST3_CATEGORIES Fx Modulation)

target_sources(MotionFX PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Presets.cpp)
target_include_directories(MotionFX PRIVATE Source)
target_compile_definitions(MotionFX PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(MotionFX
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Renders the editor to PNG (run under xvfb-run on Linux): MotionFXScreenshot <output dir>
option(MOTIONFX_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(MOTIONFX_BUILD_SCREENSHOT)
    juce_add_console_app(MotionFXScreenshot PRODUCT_NAME "MotionFXScreenshot")
    target_sources(MotionFXScreenshot PRIVATE
        Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Presets.cpp Tests/Screenshot.cpp)
    target_include_directories(MotionFXScreenshot PRIVATE Source)
    target_compile_definitions(MotionFXScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Motion FX" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(MotionFXScreenshot PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
