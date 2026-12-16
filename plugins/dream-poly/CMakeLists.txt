cmake_minimum_required(VERSION 3.22)
project(DreamPoly VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(DP_BUILD_TESTS "Build the JUCE-free engine test executable (Tests/engine_test.cpp)" OFF)
option(DP_TESTS_ONLY  "With DP_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(DP_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp Source/Engine/DreamEngine.cpp)
    target_include_directories(engine_test PRIVATE Source/Engine)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(DP_TESTS_ONLY)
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
    set(DP_COPY TRUE)
else()
    set(DP_COPY FALSE)
endif()

juce_add_plugin(DreamPoly
    COMPANY_NAME "OlAudio"
    PRODUCT_NAME "Dream Poly"
    FORMATS AU VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${DP_COPY}
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Dpol
    VST3_CATEGORIES Instrument Synth
    VERSION ${PROJECT_VERSION})

file(GLOB DP_SOURCES CONFIGURE_DEPENDS Source/*.cpp Source/Engine/*.cpp Source/UI/*.cpp)
target_sources(DreamPoly PRIVATE ${DP_SOURCES})
target_include_directories(DreamPoly PRIVATE Source)

target_compile_definitions(DreamPoly PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(DreamPoly
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
