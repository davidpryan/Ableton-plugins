cmake_minimum_required(VERSION 3.22)
project(HumToMidi VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(HTM_BUILD_TESTS "Build the JUCE-free engine tests" ON)
option(HTM_TESTS_ONLY "Only build the engine tests (no JUCE download)" OFF)
option(HTM_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)

set(HTM_ENGINE_SOURCES
    Source/Engine/PitchTracker.cpp
    Source/Engine/NoteTracker.cpp
    Source/Engine/Beatbox.cpp
    Source/Engine/HumEngine.cpp
    Source/Presets.cpp)

if(HTM_BUILD_TESTS)
    add_executable(htm_engine_test Tests/engine_test.cpp ${HTM_ENGINE_SOURCES})
    target_include_directories(htm_engine_test PRIVATE Source)
    if(MSVC)
        target_compile_options(htm_engine_test PRIVATE /W3)
    else()
        target_compile_options(htm_engine_test PRIVATE -O2 -Wall -Wextra)
    endif()
    enable_testing()
    add_test(NAME htm_engine_test COMMAND htm_engine_test)
endif()
if(HTM_TESTS_ONLY)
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

# AU only exists on macOS. Hum to MIDI is an audio effect that outputs MIDI; as an AU it is a
# "music effect" (aumf), the AU type that takes audio and MIDI.
set(HTM_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND HTM_FORMATS AU)
endif()

set(HTM_PLUGIN_SOURCES
    Source/PluginProcessor.cpp
    Source/PreviewSynth.cpp
    Source/UI/PluginEditor.cpp)

juce_add_plugin(HumToMidi
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.humtomidi"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Hmid
    FORMATS ${HTM_FORMATS}
    PRODUCT_NAME "Hum to MIDI"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Hum to MIDI listens to your voice to turn it into MIDI notes."
    VST3_CATEGORIES Fx Analyzer
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    DESCRIPTION "Voice and beatbox to MIDI")

target_sources(HumToMidi PRIVATE ${HTM_ENGINE_SOURCES} ${HTM_PLUGIN_SOURCES})
target_include_directories(HumToMidi PRIVATE Source)
target_compile_definitions(HumToMidi PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(HumToMidi
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(NOT MSVC)
    target_compile_options(HumToMidi PRIVATE -Wno-shadow -Wno-float-equal -Wno-switch-enum -Wno-sign-conversion -Wno-conversion)
endif()

# Renders the editor to PNG (run under xvfb-run on Linux): HtmScreenshot <output dir>
if(HTM_BUILD_SCREENSHOT)
    juce_add_console_app(HtmScreenshot PRODUCT_NAME "HtmScreenshot")
    target_sources(HtmScreenshot PRIVATE ${HTM_ENGINE_SOURCES} ${HTM_PLUGIN_SOURCES} Tests/Screenshot.cpp)
    target_include_directories(HtmScreenshot PRIVATE Source)
    target_compile_definitions(HtmScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Hum to MIDI" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=1 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="1.0.0")
    target_link_libraries(HtmScreenshot PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
