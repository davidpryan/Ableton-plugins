cmake_minimum_required(VERSION 3.22)
project(StyleCoach VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(SC_BUILD_TESTS "Build the JUCE-free core test (Tests/core_test.cpp)" OFF)
option(SC_TESTS_ONLY  "With SC_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

set(SC_CORE_SOURCES Source/Core/Analyzer.cpp Source/Core/Targets.cpp Source/Core/Advisor.cpp Source/Core/Energy.cpp)

if(SC_BUILD_TESTS)
    add_executable(style_coach_core_test Tests/core_test.cpp ${SC_CORE_SOURCES})
    target_include_directories(style_coach_core_test PRIVATE Source)
    if(NOT MSVC)
        target_compile_options(style_coach_core_test PRIVATE -O2)
    endif()
    enable_testing()
    add_test(NAME style_coach_core_test COMMAND style_coach_core_test)
    if(SC_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(StyleCoach
    COMPANY_NAME "OlAudio"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Stco
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Style Coach"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION}
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Analyzer)

target_sources(StyleCoach PRIVATE
    Source/PluginProcessor.cpp
    Source/ReferenceTrack.cpp
    Source/AiCoach.cpp
    Source/PresetManager.cpp
    Source/FactoryPresets.cpp
    Source/UI/PluginEditor.cpp
    Source/UI/Views.cpp
    ${SC_CORE_SOURCES})
target_include_directories(StyleCoach PRIVATE Source)

# HTTPS for the optional AI coach: WinINet on Windows and NSURLSession on macOS are built in.
# Linux builds (CI only) leave curl out, so the AI panel reports that it isn't available there.
target_compile_definitions(StyleCoach PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0
    JUCE_USE_MP3AUDIOFORMAT=1 JUCE_USE_FLAC=1 JUCE_USE_OGGVORBIS=1)
target_link_libraries(StyleCoach
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(MSVC)
    target_compile_options(StyleCoach PRIVATE /O2)
endif()
