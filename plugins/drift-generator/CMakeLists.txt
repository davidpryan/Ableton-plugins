cmake_minimum_required(VERSION 3.22)
project(DriftGenerator VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(DG_BUILD_TESTS "Build the JUCE-free engine test executable (Tests/engine_test.cpp)" OFF)
option(DG_TESTS_ONLY  "With DG_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)
set(DG_JUCE_DIR "" CACHE PATH "Use a local JUCE checkout instead of fetching")

if(DG_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp Source/Engine/DriftEngine.cpp)
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(DG_TESTS_ONLY)
        return()
    endif()
endif()

if(DG_JUCE_DIR)
    add_subdirectory(${DG_JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# AU only exists on macOS; JUCE skips formats a platform can't build.
set(DG_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND DG_FORMATS AU)
endif()
if(WIN32)
    set(DG_COPY TRUE)
else()
    set(DG_COPY FALSE)
endif()

juce_add_plugin(DriftGenerator
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.driftgenerator"
    PRODUCT_NAME "Drift Generator"
    FORMATS ${DG_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${DG_COPY}
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Drfg
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    DESCRIPTION "Generative ambient MIDI: drifting loops, probability fields and Euclidean rhythms"
    VERSION ${PROJECT_VERSION})

file(GLOB DG_SOURCES CONFIGURE_DEPENDS
    Source/*.cpp Source/Engine/*.cpp Source/UI/*.cpp)
target_sources(DriftGenerator PRIVATE ${DG_SOURCES})
target_include_directories(DriftGenerator PRIVATE Source)

target_compile_definitions(DriftGenerator PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(DriftGenerator
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
