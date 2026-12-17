cmake_minimum_required(VERSION 3.22)
project(TranscribeLab VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(TL_BUILD_TESTS "Build the JUCE-free engine test (Tests/engine_test.cpp)" OFF)
option(TL_TESTS_ONLY  "With TL_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(TL_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp Source/Engine/Analysis.cpp)
    target_include_directories(engine_test PRIVATE Source)
    if(MSVC)
        target_compile_options(engine_test PRIVATE /W4 /bigobj)
    else()
        target_compile_options(engine_test PRIVATE -O2 -Wall -Wextra)
    endif()
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(TL_TESTS_ONLY)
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

# AU only exists on macOS; JUCE skips formats a platform can't build.
set(TL_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND TL_FORMATS AU)
endif()

juce_add_plugin(TranscribeLab
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.transcribelab"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Trlb
    FORMATS ${TL_FORMATS}
    PRODUCT_NAME "Transcribe Lab"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION}
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Analyzer
    DESCRIPTION "Slow-down A-B looper with chord, key and BPM detection")

set(TL_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Engine/Analysis.cpp)
set(TL_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0
            JUCE_USE_MP3AUDIOFORMAT=1 JUCE_USE_FLAC=1 JUCE_USE_OGGVORBIS=1)

target_sources(TranscribeLab PRIVATE ${TL_SOURCES})
target_include_directories(TranscribeLab PRIVATE Source)
target_compile_definitions(TranscribeLab PUBLIC ${TL_DEFS})
target_link_libraries(TranscribeLab
    PRIVATE juce::juce_audio_utils juce::juce_audio_formats
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Renders the editor to PNG (run under xvfb-run on Linux): TranscribeLabScreenshot <output dir>
option(TL_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(TL_BUILD_SCREENSHOT)
    juce_add_console_app(TranscribeLabScreenshot PRODUCT_NAME "TranscribeLabScreenshot")
    target_sources(TranscribeLabScreenshot PRIVATE ${TL_SOURCES} Tests/Screenshot.cpp)
    target_include_directories(TranscribeLabScreenshot PRIVATE Source)
    target_compile_definitions(TranscribeLabScreenshot PRIVATE ${TL_DEFS} JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(TranscribeLabScreenshot PRIVATE juce::juce_audio_utils juce::juce_audio_formats juce::juce_recommended_config_flags)
endif()
