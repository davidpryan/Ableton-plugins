cmake_minimum_required(VERSION 3.22)
project(DrumLanes VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(DL_BUILD_TESTS "Build the engine and processor tests" OFF)
option(DL_TESTS_ONLY  "With DL_BUILD_TESTS: engine test only, skip JUCE and the plug-in" OFF)
set(DL_JUCE_DIR "" CACHE PATH "Use a local JUCE checkout instead of fetching")

if(DL_BUILD_TESTS)
    enable_testing()
    add_executable(engine_test Tests/engine_test.cpp Source/Engine/LaneEngine.cpp)
    target_include_directories(engine_test PRIVATE Source)
    add_test(NAME engine_test COMMAND engine_test)
    if(DL_TESTS_ONLY)
        return()
    endif()
endif()

if(DL_JUCE_DIR)
    add_subdirectory(${DL_JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(DL_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND DL_FORMATS AU)
endif()
if(WIN32)
    set(DL_COPY TRUE)
else()
    set(DL_COPY FALSE)
endif()

juce_add_plugin(DrumLanes
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.drumlanes"
    PRODUCT_NAME "Drum Lanes"
    FORMATS ${DL_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${DL_COPY}
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Drln
    VST3_CATEGORIES Instrument Drum
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    DESCRIPTION "Eight-lane MIDI drum step sequencer"
    VERSION ${PROJECT_VERSION})

file(GLOB DL_SOURCES CONFIGURE_DEPENDS Source/*.cpp Source/Engine/*.cpp)
target_sources(DrumLanes PRIVATE ${DL_SOURCES})
target_include_directories(DrumLanes PUBLIC Source)

target_compile_definitions(DrumLanes PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(DrumLanes
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(DL_BUILD_TESTS)
    add_executable(processor_test Tests/processor_test.cpp)
    target_link_libraries(processor_test PRIVATE DrumLanes)
    target_include_directories(processor_test PRIVATE Source
        $<TARGET_PROPERTY:DrumLanes,INCLUDE_DIRECTORIES>)
    target_compile_definitions(processor_test PRIVATE
        $<TARGET_PROPERTY:DrumLanes,COMPILE_DEFINITIONS>)
endif()
