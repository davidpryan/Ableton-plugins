cmake_minimum_required(VERSION 3.22)
project(AcousticBody VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(AB_BUILD_TESTS "Build the JUCE-free engine test (Tests/engine_test.cpp)" OFF)
option(AB_TESTS_ONLY  "With AB_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(AB_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp)
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(AB_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.12 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# AU only exists on macOS; JUCE skips formats a platform can't build.
set(AB_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND AB_FORMATS AU)
endif()

juce_add_plugin(AcousticBody
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.acousticbody"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Acbd
    FORMATS ${AB_FORMATS}
    PRODUCT_NAME "Acoustic Body"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION}
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx EQ)

target_sources(AcousticBody PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(AcousticBody PRIVATE Source)
target_compile_definitions(AcousticBody PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0)
target_link_libraries(AcousticBody
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Renders the editor to PNG (run under xvfb-run on Linux): AcousticBodyScreenshot <output dir>
option(AB_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(AB_BUILD_SCREENSHOT)
    juce_add_console_app(AcousticBodyScreenshot PRODUCT_NAME "AcousticBodyScreenshot")
    target_sources(AcousticBodyScreenshot PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp Tests/Screenshot.cpp)
    target_include_directories(AcousticBodyScreenshot PRIVATE Source)
    target_compile_definitions(AcousticBodyScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Acoustic Body" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="1.0.0")
    target_link_libraries(AcousticBodyScreenshot PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
