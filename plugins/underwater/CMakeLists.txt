cmake_minimum_required(VERSION 3.22)
project(Underwater VERSION 1.1.0 LANGUAGES C CXX)

option(UW_BUILD_TESTS "Build the JUCE-free engine test" OFF)
option(UW_TESTS_ONLY "With UW_BUILD_TESTS: skip JUCE and the plug-in" OFF)
if(UW_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp)
    target_compile_features(engine_test PRIVATE cxx_std_17)
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(UW_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(UW_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND UW_FORMATS AU)
endif()

juce_add_plugin(Underwater
    COMPANY_NAME "OlAudio"
    PLUGIN_MANUFACTURER_CODE Olau
    BUNDLE_ID "com.olaudio.underwater"
    PLUGIN_CODE Uwtr
    FORMATS ${UW_FORMATS}
    PRODUCT_NAME "Underwater"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Filter Modulation)

target_sources(Underwater PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_features(Underwater PRIVATE cxx_std_17)
target_compile_definitions(Underwater PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Underwater PRIVATE
    juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
