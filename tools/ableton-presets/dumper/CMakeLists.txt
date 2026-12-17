cmake_minimum_required(VERSION 3.22)
project(PresetDumper VERSION 1.0.0)

# Hosts one built VST3 and writes each factory program's VST3 component and
# controller state to JSON. tools/ableton-presets/make_pack.py turns that JSON
# into Ableton Live device presets (.adv).

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_console_app(PresetDumper PRODUCT_NAME "preset-dumper")
target_sources(PresetDumper PRIVATE Main.cpp)
target_compile_features(PresetDumper PRIVATE cxx_std_17)
target_compile_definitions(PresetDumper PRIVATE
    JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(PresetDumper PRIVATE
    juce::juce_audio_processors juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
