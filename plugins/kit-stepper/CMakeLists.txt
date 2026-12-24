cmake_minimum_required(VERSION 3.22)
project(KitStepper VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(KS_BUILD_TESTS "Build the JUCE-free engine test (Tests/engine_test.cpp)" OFF)
option(KS_TESTS_ONLY  "With KS_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

set(KS_ENGINE_SOURCES
    Source/Engine/Voice.cpp
    Source/Engine/BuiltIns.cpp
    Source/Engine/Pattern.cpp
    Source/Engine/Sampler.cpp
    Source/Engine/Sequencer.cpp
    Source/Presets.cpp)

if(KS_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp ${KS_ENGINE_SOURCES})
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(KS_TESTS_ONLY)
        return()
    endif()
endif()

# Pass -DJUCE_DIR=/path/to/JUCE to use a local checkout; otherwise JUCE is fetched at configure time.
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(KitStepper
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.kitstepper"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Kstp
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Kit Stepper"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum Sampler
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    DESCRIPTION "Ten-channel drum machine with a pattern sequencer")

set(KS_PLUGIN_SOURCES Source/PluginProcessor.cpp Source/UI/PluginEditor.cpp)

target_sources(KitStepper PRIVATE ${KS_ENGINE_SOURCES} ${KS_PLUGIN_SOURCES})
target_include_directories(KitStepper PRIVATE Source)
target_compile_definitions(KitStepper PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(KitStepper
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Drives the real processor headlessly and renders the editor: KitStepperProcessorTest [screenshot.png]
option(KS_PROCESSOR_TEST "Build the processor smoke test (Tests/processor_test.cpp)" OFF)
if(KS_PROCESSOR_TEST)
    juce_add_console_app(KitStepperProcessorTest PRODUCT_NAME "KitStepperProcessorTest")
    target_sources(KitStepperProcessorTest PRIVATE ${KS_ENGINE_SOURCES} ${KS_PLUGIN_SOURCES} Tests/processor_test.cpp)
    target_include_directories(KitStepperProcessorTest PRIVATE Source)
    target_compile_definitions(KitStepperProcessorTest PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(KitStepperProcessorTest PRIVATE juce::juce_audio_utils
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
