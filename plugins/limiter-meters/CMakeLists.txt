cmake_minimum_required(VERSION 3.22)
project(LimiterMeters VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(LM_BUILD_TESTS "Build the JUCE-free engine test (Tests/engine_test.cpp)" OFF)
option(LM_TESTS_ONLY  "With LM_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(LM_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp)
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(LM_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(LimiterMeters
    COMPANY_NAME "OlAudio"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Lmtm
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Limiter and Meters"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION}
    VST3_CATEGORIES Fx Dynamics Analyzer)

target_sources(LimiterMeters PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Presets.cpp)
target_include_directories(LimiterMeters PRIVATE Source)
target_compile_definitions(LimiterMeters PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(LimiterMeters
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
