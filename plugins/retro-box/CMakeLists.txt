cmake_minimum_required(VERSION 3.22)
project(RetroBox VERSION 1.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(RB_BUILD_TESTS "Build the standalone DSP harness" ON)
option(RB_BUILD_PLUGIN "Build the JUCE plug-in" ON)

if(RB_BUILD_TESTS)
    add_executable(rb_harness Tests/harness.cpp)
    target_include_directories(rb_harness PRIVATE Source)
    enable_testing()
    add_test(NAME dsp_harness COMMAND rb_harness)
endif()

if(RB_BUILD_PLUGIN)
    include(FetchContent)
    set(FETCHCONTENT_QUIET OFF)
    if(DEFINED ENV{JUCE_DIR_OVERRIDE})
        add_subdirectory($ENV{JUCE_DIR_OVERRIDE} juce EXCLUDE_FROM_ALL)
    else()
        FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW ON)
        FetchContent_MakeAvailable(JUCE)
    endif()

    juce_add_plugin(RetroBox
        COMPANY_NAME "Retro Box Audio"
        PLUGIN_MANUFACTURER_CODE Rbxa
        PLUGIN_CODE RbBx
        FORMATS AU VST3
        PRODUCT_NAME "Retro Box"
        VST3_CATEGORIES Fx Distortion
        IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE)

    target_sources(RetroBox PRIVATE
        Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/PresetManager.cpp Source/FactoryPresets.cpp)
    target_compile_definitions(RetroBox PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(RetroBox PRIVATE
        juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

option(RB_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(RB_BUILD_PLUGIN AND RB_BUILD_SCREENSHOT)
    juce_add_console_app(RetroBoxScreenshot PRODUCT_NAME "RetroBoxScreenshot")
    target_sources(RetroBoxScreenshot PRIVATE Tests/Screenshot.cpp
        Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/PresetManager.cpp Source/FactoryPresets.cpp)
    target_include_directories(RetroBoxScreenshot PRIVATE Source)
    target_compile_definitions(RetroBoxScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Retro Box" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(RetroBoxScreenshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra juce::juce_recommended_config_flags)
endif()
