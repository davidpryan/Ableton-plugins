cmake_minimum_required(VERSION 3.22)
project(LowWalker VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(LW_BUILD_TESTS "Build the JUCE-free engine test executable (Tests/engine_test.cpp)" OFF)
option(LW_TESTS_ONLY  "With LW_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)
set(LW_JUCE_DIR "" CACHE PATH "Use a local JUCE checkout instead of fetching")

if(LW_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp Source/Engine/WalkerEngine.cpp)
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(LW_TESTS_ONLY)
        return()
    endif()
endif()

if(LW_JUCE_DIR)
    add_subdirectory(${LW_JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# AU only exists on macOS; JUCE skips formats a platform can't build.
set(LW_FORMATS AU VST3 Standalone)

juce_add_plugin(LowWalker
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.lowwalker"
    PRODUCT_NAME "Low Walker"
    FORMATS ${LW_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE LwWk
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    DESCRIPTION "Bassline generator that follows your notes and chords"
    VERSION ${PROJECT_VERSION})

target_sources(LowWalker PRIVATE
    Source/Engine/WalkerEngine.cpp Source/Presets.cpp Source/PreviewSynth.cpp
    Source/PluginProcessor.cpp Source/UI/PluginEditor.cpp)
target_include_directories(LowWalker PRIVATE Source)

target_compile_definitions(LowWalker PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(LowWalker
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Renders the editor to PNG and drives the processor (run under xvfb-run on Linux): LowWalkerCheck <output dir>
option(LW_BUILD_CHECK "Build the editor screenshot and processor check tool" OFF)
if(LW_BUILD_CHECK)
    juce_add_console_app(LowWalkerCheck PRODUCT_NAME "LowWalkerCheck")
    target_sources(LowWalkerCheck PRIVATE Tests/plugin_check.cpp
        Source/Engine/WalkerEngine.cpp Source/Presets.cpp Source/PreviewSynth.cpp
        Source/PluginProcessor.cpp Source/UI/PluginEditor.cpp)
    target_include_directories(LowWalkerCheck PRIVATE Source)
    target_compile_definitions(LowWalkerCheck PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
    target_link_libraries(LowWalkerCheck PRIVATE juce::juce_audio_utils juce::juce_gui_extra juce::juce_recommended_config_flags)
endif()
