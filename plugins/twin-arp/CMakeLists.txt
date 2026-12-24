cmake_minimum_required(VERSION 3.22)
project(TwinArp VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(TW_BUILD_TESTS "Build the JUCE-free engine test executable (Tests/engine_test.cpp)" OFF)
option(TW_TESTS_ONLY  "With TW_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)
set(TW_JUCE_DIR "" CACHE PATH "Use a local JUCE checkout instead of fetching")

if(TW_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp Source/Engine/TwinEngine.cpp)
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(TW_TESTS_ONLY)
        return()
    endif()
endif()

if(TW_JUCE_DIR)
    add_subdirectory(${TW_JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# AU only exists on macOS; JUCE skips formats a platform can't build.
if(WIN32)
    set(TW_COPY TRUE)
else()
    set(TW_COPY FALSE)
endif()

juce_add_plugin(TwinArp
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.twinarp"
    PRODUCT_NAME "Twin Arp"
    FORMATS AU VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${TW_COPY}
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE TwAr
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    DESCRIPTION "Two polyphonic arpeggiators with key split, patterns and MIDI output"
    VERSION ${PROJECT_VERSION})

target_sources(TwinArp PRIVATE
    Source/Engine/TwinEngine.cpp
    Source/PluginProcessor.cpp
    Source/Presets.cpp
    Source/UI/PluginEditor.cpp)
target_include_directories(TwinArp PRIVATE Source)

target_compile_definitions(TwinArp PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(TwinArp
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
