cmake_minimum_required(VERSION 3.22)
project(PrismEQ VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(PEQ_BUILD_TESTS "Build the JUCE-free engine test (Tests/engine_test.cpp)" OFF)
option(PEQ_TESTS_ONLY  "With PEQ_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(PEQ_BUILD_TESTS)
    find_package(Threads REQUIRED)
    add_executable(engine_test Tests/engine_test.cpp Source/DSP/EqEngine.cpp)
    target_include_directories(engine_test PRIVATE Source)
    target_link_libraries(engine_test PRIVATE Threads::Threads)
    if(MSVC)
        target_compile_options(engine_test PRIVATE /W3)
    else()
        target_compile_options(engine_test PRIVATE -O2 -Wall -Wextra)
    endif()
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(PEQ_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(PrismEQ
    COMPANY_NAME "OlAudio"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Prsm
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Prism EQ"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION}
    VST3_CATEGORIES Fx EQ)

target_sources(PrismEQ PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Params.cpp Source/Presets.cpp
    Source/DSP/EqEngine.cpp Source/UI/GraphView.cpp Source/UI/Panels.cpp Source/UI/Wave2Panels.cpp)
target_include_directories(PrismEQ PRIVATE Source)
target_compile_definitions(PrismEQ PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(PrismEQ
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
