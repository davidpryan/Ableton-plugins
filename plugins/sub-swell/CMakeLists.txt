cmake_minimum_required(VERSION 3.22)
project(SubSwell VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(SS_BUILD_TESTS "Build the JUCE-free engine test executable (Tests/engine_test.cpp)" OFF)
option(SS_TESTS_ONLY  "With SS_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(SS_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp Source/Engine/SubEngine.cpp)
    target_include_directories(engine_test PRIVATE Source Source/Engine)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(SS_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
if(DEFINED ENV{JUCE_DIR} AND EXISTS "$ENV{JUCE_DIR}/CMakeLists.txt")
    add_subdirectory($ENV{JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(WIN32)
    set(SS_COPY TRUE)
else()
    set(SS_COPY FALSE)
endif()

juce_add_plugin(SubSwell
    COMPANY_NAME "SubSwell"
    PRODUCT_NAME "Sub Swell"
    FORMATS AU VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${SS_COPY}
    PLUGIN_MANUFACTURER_CODE Ssw1
    PLUGIN_CODE Sbsw
    VST3_CATEGORIES Instrument Synth
    VERSION ${PROJECT_VERSION})

file(GLOB SS_SOURCES CONFIGURE_DEPENDS
    Source/*.cpp Source/Engine/*.cpp Source/UI/*.cpp)
target_sources(SubSwell PRIVATE ${SS_SOURCES})
target_include_directories(SubSwell PRIVATE Source)

target_compile_definitions(SubSwell PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

option(SS_PROCESSOR_TEST "Build a headless smoke-test of the real processor (Tests/processor_test.cpp)" OFF)
if(SS_PROCESSOR_TEST)
    juce_add_console_app(SubSwellProcessorTest PRODUCT_NAME "SubSwellProcessorTest")
    target_sources(SubSwellProcessorTest PRIVATE Tests/processor_test.cpp
        Source/PluginProcessor.cpp Source/Presets.cpp Source/Engine/SubEngine.cpp
        Source/UI/PluginEditor.cpp Source/UI/UIKit.cpp)
    target_include_directories(SubSwellProcessorTest PRIVATE Source)
    target_compile_definitions(SubSwellProcessorTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(SubSwellProcessorTest PRIVATE juce::juce_audio_utils juce::juce_gui_extra
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

target_link_libraries(SubSwell
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
