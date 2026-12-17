cmake_minimum_required(VERSION 3.22)
project(LowEndLab VERSION 1.0.0)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(LowEndLab
    COMPANY_NAME "OlAudio"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Lelb
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Low End Lab"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx EQ
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(LowEndLab PRIVATE
    Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_features(LowEndLab PRIVATE cxx_std_17)
target_compile_definitions(LowEndLab PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(LowEndLab PRIVATE
    juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
