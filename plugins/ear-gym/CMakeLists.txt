cmake_minimum_required(VERSION 3.22)
project(EarGym VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(EARGYM_BUILD_TESTS "Build the JUCE-free engine test (Tests/engine_test.cpp)" OFF)
option(EARGYM_TESTS_ONLY  "With EARGYM_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(EARGYM_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp)
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(EARGYM_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# AU only exists on macOS; JUCE skips formats a platform can't build.
set(EARGYM_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND EARGYM_FORMATS AU)
endif()

juce_add_plugin(EarGym
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.eargym"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Eagm
    FORMATS ${EARGYM_FORMATS}
    PRODUCT_NAME "Ear Gym"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION}
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Analyzer)

target_sources(EarGym PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(EarGym PRIVATE Source)
target_compile_definitions(EarGym PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(EarGym
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
