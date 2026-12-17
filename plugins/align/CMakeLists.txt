cmake_minimum_required(VERSION 3.22)
project(Align VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(ALIGN_BUILD_TESTS "Build the JUCE-free engine test (Tests/engine_test.cpp)" OFF)
option(ALIGN_TESTS_ONLY  "With ALIGN_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(ALIGN_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp)
    target_include_directories(engine_test PRIVATE Source)
    if(MSVC)
        target_compile_options(engine_test PRIVATE /W4)
    else()
        target_compile_options(engine_test PRIVATE -O2 -Wall -Wextra)
    endif()
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(ALIGN_TESTS_ONLY)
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

set(ALIGN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND ALIGN_FORMATS AU)
endif()

juce_add_plugin(Align
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.align"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Algn
    FORMATS ${ALIGN_FORMATS}
    PRODUCT_NAME "Align"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION}
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Tools
    DESCRIPTION "Phase alignment for multi-mic sources and timing alignment for vocal doubles")

target_sources(Align PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(Align PRIVATE Source)
target_compile_definitions(Align PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(Align
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Renders the editor to PNG (run under xvfb-run on Linux): AlignScreenshot <output dir>
option(ALIGN_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(ALIGN_BUILD_SCREENSHOT)
    juce_add_console_app(AlignScreenshot PRODUCT_NAME "AlignScreenshot")
    target_sources(AlignScreenshot PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Tests/Screenshot.cpp)
    target_include_directories(AlignScreenshot PRIVATE Source)
    target_compile_definitions(AlignScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(AlignScreenshot PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
