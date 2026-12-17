cmake_minimum_required(VERSION 3.22)
project(GrooveLab VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(GL_BUILD_TESTS "Build the JUCE-free engine test executable (Tests/engine_test.cpp)" OFF)
option(GL_TESTS_ONLY  "With GL_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(GL_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp Source/Engine/GrooveEngine.cpp)
    target_include_directories(engine_test PRIVATE Source Source/Engine)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(GL_TESTS_ONLY)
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
    set(GL_COPY TRUE)
else()
    set(GL_COPY FALSE)
endif()

juce_add_plugin(GrooveLab
    COMPANY_NAME "GrooveLab"
    PRODUCT_NAME "Groove Lab"
    FORMATS AU VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${GL_COPY}
    PLUGIN_MANUFACTURER_CODE Glab
    PLUGIN_CODE Glbn
    VST3_CATEGORIES Instrument Synth
    VERSION ${PROJECT_VERSION})

file(GLOB GL_SOURCES CONFIGURE_DEPENDS
    Source/*.cpp Source/Engine/*.cpp Source/UI/*.cpp)
target_sources(GrooveLab PRIVATE ${GL_SOURCES})
target_include_directories(GrooveLab PRIVATE Source)

target_compile_definitions(GrooveLab PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

option(GL_PROCESSOR_TEST "Build a headless smoke-test of the real processor (Tests/processor_test.cpp)" OFF)
if(GL_PROCESSOR_TEST)
    juce_add_console_app(GrooveLabProcessorTest PRODUCT_NAME "GrooveLabProcessorTest")
    target_sources(GrooveLabProcessorTest PRIVATE Tests/processor_test.cpp
        Source/PluginProcessor.cpp Source/Presets.cpp Source/DrumSynth.cpp Source/Engine/GrooveEngine.cpp
        Source/UI/PluginEditor.cpp Source/UI/StepGrid.cpp Source/UI/UIKit.cpp)
    target_include_directories(GrooveLabProcessorTest PRIVATE Source)
    target_compile_definitions(GrooveLabProcessorTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(GrooveLabProcessorTest PRIVATE juce::juce_audio_utils juce::juce_gui_extra
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

target_link_libraries(GrooveLab
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
