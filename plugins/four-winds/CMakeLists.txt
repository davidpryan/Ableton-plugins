cmake_minimum_required(VERSION 3.22)
project(FourWinds VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(FW_BUILD_TESTS "Build the JUCE-free engine test executable (Tests/engine_test.cpp)" OFF)
option(FW_TESTS_ONLY  "With FW_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)
set(FW_JUCE_DIR "" CACHE PATH "Use a local JUCE checkout instead of fetching")

if(FW_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp Source/Engine/WindsEngine.cpp Source/Presets.cpp)
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(FW_TESTS_ONLY)
        return()
    endif()
endif()

if(FW_JUCE_DIR)
    add_subdirectory(${FW_JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# AU only exists on macOS; JUCE skips formats a platform can't build.
set(FW_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FW_FORMATS AU)
endif()
if(WIN32)
    set(FW_COPY TRUE)
else()
    set(FW_COPY FALSE)
endif()

juce_add_plugin(FourWinds
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.fourwinds"
    PRODUCT_NAME "Four Winds"
    FORMATS ${FW_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${FW_COPY}
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Fwnd
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    DESCRIPTION "Four generative note lines for melodies, rhythms and harmonies, with MIDI out"
    VERSION ${PROJECT_VERSION})

file(GLOB FW_SOURCES CONFIGURE_DEPENDS
    Source/*.cpp Source/Engine/*.cpp Source/UI/*.cpp)
target_sources(FourWinds PRIVATE ${FW_SOURCES})
target_include_directories(FourWinds PRIVATE Source)

target_compile_definitions(FourWinds PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(FourWinds
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
