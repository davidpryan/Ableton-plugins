cmake_minimum_required(VERSION 3.22)
project(WidthKit VERSION 1.0.0)

option(WK_BUILD_TESTS "Build the JUCE-free engine test (Tests/engine_test.cpp)" OFF)
option(WK_TESTS_ONLY  "With WK_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(WK_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp)
    target_include_directories(engine_test PRIVATE Source)
    target_compile_features(engine_test PRIVATE cxx_std_17)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(WK_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(WidthKit
    COMPANY_NAME "OlAudio"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Wdkt
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Width Kit"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Stereo
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(WidthKit PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_features(WidthKit PRIVATE cxx_std_17)
target_compile_definitions(WidthKit PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(WidthKit PRIVATE
    juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
