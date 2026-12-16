cmake_minimum_required(VERSION 3.22)
project(FieldRecorder VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(FIELDREC_BUILD_TESTS "Build the JUCE-free engine test executable (Tests/engine_test.cpp)" OFF)
option(FIELDREC_TESTS_ONLY  "With FIELDREC_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

set(FIELDREC_ENGINE_SOURCES Source/Engine/FieldEngine.cpp Source/Presets.cpp)

if(FIELDREC_BUILD_TESTS)
    add_executable(field_recorder_engine_test Tests/engine_test.cpp ${FIELDREC_ENGINE_SOURCES})
    target_include_directories(field_recorder_engine_test PRIVATE Source)
    target_compile_features(field_recorder_engine_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(field_recorder_engine_test PRIVATE /W4)
    else()
        target_compile_options(field_recorder_engine_test PRIVATE -O2 -Wall -Wextra)
    endif()
    enable_testing()
    add_test(NAME field_recorder_engine_test COMMAND field_recorder_engine_test)
    if(FIELDREC_TESTS_ONLY)
        return()
    endif()
endif()

# Pass -DJUCE_DIR=/path/to/JUCE to use a local checkout; otherwise JUCE is fetched at configure time.
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(FieldRecorder
    COMPANY_NAME "OlAudio"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Frcd
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Field Recorder"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    DESCRIPTION "Procedural rain, street, room-tone and crowd ambience beds")

target_sources(FieldRecorder PRIVATE
    ${FIELDREC_ENGINE_SOURCES}
    Source/PluginProcessor.cpp
    Source/UI/PluginEditor.cpp)
target_include_directories(FieldRecorder PRIVATE Source)
target_compile_definitions(FieldRecorder PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(FieldRecorder
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(NOT MSVC)
    target_compile_options(FieldRecorder PRIVATE -Wno-shadow -Wno-float-equal -Wno-switch-enum)
endif()
