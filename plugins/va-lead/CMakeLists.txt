cmake_minimum_required(VERSION 3.22)
project(VALead VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Pass -DJUCE_DIR=/path/to/JUCE to use a local checkout; otherwise JUCE is fetched at configure time.
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

option(VALEAD_BUILD_TESTS "Build the engine tests" ON)

set(VALEAD_ENGINE_SOURCES
    Source/Engine/Params.cpp
    Source/Engine/Fx.cpp
    Source/Engine/VaEngine.cpp
    Source/Presets.cpp)

juce_add_plugin(VALead
    COMPANY_NAME "OlAudio"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Vald
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "VA Lead"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    DESCRIPTION "Virtual-analog lead synth")

target_sources(VALead PRIVATE
    ${VALEAD_ENGINE_SOURCES}
    Source/PluginProcessor.cpp
    Source/UI/UIKit.cpp
    Source/UI/PluginEditor.cpp)
target_include_directories(VALead PRIVATE Source)
target_compile_definitions(VALead PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(VALead
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(NOT MSVC)
    target_compile_options(VALead PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum)
else()
    target_compile_options(VALead PRIVATE /fp:fast)
endif()

if(VALEAD_BUILD_TESTS)
    add_executable(valead_engine_test Tests/engine_test.cpp ${VALEAD_ENGINE_SOURCES})
    target_include_directories(valead_engine_test PRIVATE Source)
    target_compile_features(valead_engine_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(valead_engine_test PRIVATE /fp:fast /bigobj)
    else()
        target_compile_options(valead_engine_test PRIVATE -ffast-math -O2)
    endif()
endif()

# Renders each editor tab to PNG (run under xvfb-run): VALeadScreenshot <output dir>
option(VALEAD_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(VALEAD_BUILD_SCREENSHOT)
    juce_add_console_app(VALeadScreenshot PRODUCT_NAME "VALeadScreenshot")
    target_sources(VALeadScreenshot PRIVATE
        ${VALEAD_ENGINE_SOURCES} Source/PluginProcessor.cpp Source/UI/UIKit.cpp Source/UI/PluginEditor.cpp Tests/Screenshot.cpp)
    target_include_directories(VALeadScreenshot PRIVATE Source)
    target_compile_definitions(VALeadScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="VA Lead" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="1.0.0")
    target_link_libraries(VALeadScreenshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    if(NOT MSVC)
        target_compile_options(VALeadScreenshot PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum)
    endif()
endif()
