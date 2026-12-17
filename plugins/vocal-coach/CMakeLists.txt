cmake_minimum_required(VERSION 3.22)
project(VocalCoach VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(VOCALCOACH_BUILD_TESTS "Build the JUCE-free engine tests" ON)
option(VOCALCOACH_TESTS_ONLY "Only build the engine tests (no JUCE download)" OFF)
option(VOCALCOACH_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)

set(VOCALCOACH_ENGINE_SOURCES Source/Engine/PitchTracker.cpp)

if(VOCALCOACH_BUILD_TESTS)
    add_executable(vc_engine_test Tests/engine_test.cpp ${VOCALCOACH_ENGINE_SOURCES})
    target_include_directories(vc_engine_test PRIVATE Source)
    if(MSVC)
        target_compile_options(vc_engine_test PRIVATE /W3)
    else()
        target_compile_options(vc_engine_test PRIVATE -O2 -Wall -Wextra)
    endif()
    enable_testing()
    add_test(NAME vc_engine_test COMMAND vc_engine_test)
endif()
if(VOCALCOACH_TESTS_ONLY)
    return()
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

# AU only exists on macOS; JUCE skips formats a platform can't build.
set(VOCALCOACH_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND VOCALCOACH_FORMATS AU)
endif()

# Vocal Coach is an audio effect that listens to a mic (and MIDI, to follow a melody). As an AU it is a
# "music effect" (aumf), the AU type that takes audio and MIDI.
juce_add_plugin(VocalCoach
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.vocalcoach"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Vcch
    FORMATS ${VOCALCOACH_FORMATS}
    PRODUCT_NAME "Vocal Coach"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Vocal Coach listens to your voice to check your pitch and mic technique."
    VERSION ${PROJECT_VERSION}
    VST3_CATEGORIES Fx Analyzer
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    DESCRIPTION "Sing-along pitch trainer, range finder, warm-ups and mic-technique alerts")

target_sources(VocalCoach PRIVATE
    ${VOCALCOACH_ENGINE_SOURCES}
    Source/PluginProcessor.cpp
    Source/UI/PluginEditor.cpp)
target_include_directories(VocalCoach PRIVATE Source)
target_compile_definitions(VocalCoach PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(VocalCoach
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(NOT MSVC)
    target_compile_options(VocalCoach PRIVATE -Wno-shadow -Wno-float-equal -Wno-switch-enum -Wno-sign-conversion -Wno-conversion)
endif()

# Renders the editor to PNG (run under xvfb-run on Linux): VcScreenshot <output dir>
if(VOCALCOACH_BUILD_SCREENSHOT)
    juce_add_console_app(VcScreenshot PRODUCT_NAME "VcScreenshot")
    target_sources(VcScreenshot PRIVATE ${VOCALCOACH_ENGINE_SOURCES} Source/PluginProcessor.cpp Source/UI/PluginEditor.cpp Tests/Screenshot.cpp)
    target_include_directories(VcScreenshot PRIVATE Source)
    target_compile_definitions(VcScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Vocal Coach" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="1.0.0")
    target_link_libraries(VcScreenshot PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
