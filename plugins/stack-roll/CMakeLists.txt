cmake_minimum_required(VERSION 3.22)
project(StackRoll VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(SR_BUILD_TESTS "Build the JUCE-free engine test executable" OFF)
option(SR_TESTS_ONLY  "With SR_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(SR_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp)
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(SR_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.12
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(WIN32)
    set(SR_COPY TRUE)
else()
    set(SR_COPY FALSE)
endif()

juce_add_plugin(StackRoll
    COMPANY_NAME "OlAudio"
    PRODUCT_NAME "Stack Roll"
    FORMATS AU VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${SR_COPY}
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Skrl
    VST3_CATEGORIES Instrument
    VERSION ${PROJECT_VERSION})

target_sources(StackRoll PRIVATE
    Source/PluginProcessor.cpp Source/UI/PluginEditor.cpp Source/UI/StackGrid.cpp)
target_include_directories(StackRoll PRIVATE Source)

target_compile_definitions(StackRoll PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)

target_link_libraries(StackRoll
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
