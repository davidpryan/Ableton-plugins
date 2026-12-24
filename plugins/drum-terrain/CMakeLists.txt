cmake_minimum_required(VERSION 3.22)
project(DrumTerrain VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(DT_BUILD_TESTS "Build the engine and processor tests" OFF)
option(DT_TESTS_ONLY  "With DT_BUILD_TESTS: engine test only, skip JUCE and the plug-in" OFF)
set(DT_JUCE_DIR "" CACHE PATH "Use a local JUCE checkout instead of fetching")

if(DT_BUILD_TESTS)
    enable_testing()
    add_executable(engine_test Tests/engine_test.cpp Source/Engine/TerrainEngine.cpp)
    target_include_directories(engine_test PRIVATE Source)
    add_test(NAME engine_test COMMAND engine_test)
    if(DT_TESTS_ONLY)
        return()
    endif()
endif()

if(DT_JUCE_DIR)
    add_subdirectory(${DT_JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(DT_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND DT_FORMATS AU)
endif()
if(WIN32)
    set(DT_COPY TRUE)
else()
    set(DT_COPY FALSE)
endif()

juce_add_plugin(DrumTerrain
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.drumterrain"
    PRODUCT_NAME "Drum Terrain"
    FORMATS ${DT_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${DT_COPY}
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Drtr
    VST3_CATEGORIES Instrument Drum
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    DESCRIPTION "Map-based MIDI drum generator"
    VERSION ${PROJECT_VERSION})

file(GLOB DT_SOURCES CONFIGURE_DEPENDS Source/*.cpp Source/Engine/*.cpp)
target_sources(DrumTerrain PRIVATE ${DT_SOURCES})
target_include_directories(DrumTerrain PUBLIC Source)

target_compile_definitions(DrumTerrain PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_MODAL_LOOPS_PERMITTED=$<BOOL:${DT_BUILD_TESTS}>)

target_link_libraries(DrumTerrain
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(DT_BUILD_TESTS)
    add_executable(processor_test Tests/processor_test.cpp)
    target_link_libraries(processor_test PRIVATE DrumTerrain)
    target_include_directories(processor_test PRIVATE Source
        $<TARGET_PROPERTY:DrumTerrain,INCLUDE_DIRECTORIES>)
    target_compile_definitions(processor_test PRIVATE
        $<TARGET_PROPERTY:DrumTerrain,COMPILE_DEFINITIONS>)
endif()
