cmake_minimum_required(VERSION 3.22)
project(FilterLab VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(FILTERLAB_BUILD_TESTS "Build the JUCE-free engine test (Tests/engine_test.cpp)" OFF)
option(FILTERLAB_TESTS_ONLY  "With FILTERLAB_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(FILTERLAB_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp)
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(FILTERLAB_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# AU only exists on macOS; JUCE skips formats a platform can't build.
set(FILTERLAB_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FILTERLAB_FORMATS AU)
endif()

juce_add_plugin(FilterLab
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.filterlab"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Fltl
    FORMATS ${FILTERLAB_FORMATS}
    PRODUCT_NAME "Filter Lab"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION}
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Filter)

target_sources(FilterLab PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(FilterLab PRIVATE Source)
target_compile_definitions(FilterLab PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(FilterLab
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
