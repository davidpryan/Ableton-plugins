cmake_minimum_required(VERSION 3.22)
project(VocalSlicer VERSION 1.0.0)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(VocalSlicer
    COMPANY_NAME "OlAudio"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Vsli
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Vocal Slicer"
    IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Sampler)

target_sources(VocalSlicer PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_features(VocalSlicer PRIVATE cxx_std_17)
target_compile_definitions(VocalSlicer PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_FLAC=1 JUCE_USE_OGGVORBIS=1)
target_link_libraries(VocalSlicer PRIVATE
    juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Engine tests (no JUCE): cmake --build build --target VocalSlicerEngineTest && build/VocalSlicerEngineTest
add_executable(VocalSlicerEngineTest Tests/engine_test.cpp)
target_include_directories(VocalSlicerEngineTest PRIVATE Source/Engine)
target_compile_features(VocalSlicerEngineTest PRIVATE cxx_std_17)
