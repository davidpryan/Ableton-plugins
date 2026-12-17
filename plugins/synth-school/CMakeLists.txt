cmake_minimum_required(VERSION 3.22)
project(SynthSchool VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(SYNTHSCHOOL_BUILD_TESTS "Build the JUCE-free engine test (Tests/engine_test.cpp)" OFF)
option(SYNTHSCHOOL_TESTS_ONLY  "With SYNTHSCHOOL_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(SYNTHSCHOOL_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp)
    target_include_directories(engine_test PRIVATE Source)
    if(MSVC)
        target_compile_options(engine_test PRIVATE /W4)
    else()
        target_compile_options(engine_test PRIVATE -O2 -Wall -Wextra)
    endif()
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(SYNTHSCHOOL_TESTS_ONLY)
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

set(SYNTHSCHOOL_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND SYNTHSCHOOL_FORMATS AU)
endif()

juce_add_plugin(SynthSchool
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.synthschool"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE SynS
    FORMATS ${SYNTHSCHOOL_FORMATS}
    PRODUCT_NAME "Synth School"
    IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION}
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth
    DESCRIPTION "Guided synth with lessons, sound-matching challenges and preset explainers")

target_sources(SynthSchool PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(SynthSchool PRIVATE Source)
target_compile_definitions(SynthSchool PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(SynthSchool
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Renders the editor to PNG (run under xvfb-run on Linux): SynthSchoolScreenshot <output dir>
option(SYNTHSCHOOL_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(SYNTHSCHOOL_BUILD_SCREENSHOT)
    juce_add_console_app(SynthSchoolScreenshot PRODUCT_NAME "SynthSchoolScreenshot")
    target_sources(SynthSchoolScreenshot PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Tests/Screenshot.cpp)
    target_include_directories(SynthSchoolScreenshot PRIVATE Source)
    target_compile_definitions(SynthSchoolScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(SynthSchoolScreenshot PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
