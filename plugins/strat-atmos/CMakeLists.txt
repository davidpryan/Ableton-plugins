cmake_minimum_required(VERSION 3.22)
project(StratAtmos VERSION 1.1.0 LANGUAGES C CXX)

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

option(STRATATMOS_BUILD_TESTS "Build the engine tests" OFF)

set(STRATATMOS_ENGINE_SOURCES
    Source/Engine/StratEngine.cpp
    Source/Presets.cpp)

# JUCE ignores AU on Windows and Linux.
juce_add_plugin(StratAtmos
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.stratatmos"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Stat
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Strat Atmos"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Strat Atmos needs audio input to process your guitar."
    DESCRIPTION "Guitar amp, pedalboard, cabinet and ambience")

target_sources(StratAtmos PRIVATE
    ${STRATATMOS_ENGINE_SOURCES}
    Source/PluginProcessor.cpp
    Source/UI/LookAndFeel.cpp
    Source/UI/PluginEditor.cpp)
target_include_directories(StratAtmos PRIVATE Source)
target_compile_definitions(StratAtmos PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(StratAtmos
    PRIVATE juce::juce_audio_utils juce::juce_audio_formats
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(NOT MSVC)
    target_compile_options(StratAtmos PRIVATE -Wno-shadow -Wno-float-equal -Wno-switch-enum)
endif()

if(STRATATMOS_BUILD_TESTS)
    add_executable(strat_atmos_engine_test Tests/engine_test.cpp ${STRATATMOS_ENGINE_SOURCES})
    target_include_directories(strat_atmos_engine_test PRIVATE Source)
    target_compile_features(strat_atmos_engine_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(strat_atmos_engine_test PRIVATE /bigobj)
    else()
        target_compile_options(strat_atmos_engine_test PRIVATE -O2)
    endif()
endif()

# Renders the editor to PNG (run under xvfb-run on Linux): StratAtmosScreenshot <output dir>
option(STRATATMOS_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(STRATATMOS_BUILD_SCREENSHOT)
    juce_add_console_app(StratAtmosScreenshot PRODUCT_NAME "StratAtmosScreenshot")
    target_sources(StratAtmosScreenshot PRIVATE
        ${STRATATMOS_ENGINE_SOURCES} Source/PluginProcessor.cpp Source/UI/LookAndFeel.cpp Source/UI/PluginEditor.cpp Tests/Screenshot.cpp)
    target_include_directories(StratAtmosScreenshot PRIVATE Source)
    target_compile_definitions(StratAtmosScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Strat Atmos" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="1.1.0")
    target_link_libraries(StratAtmosScreenshot PRIVATE juce::juce_audio_utils juce::juce_audio_formats juce::juce_recommended_config_flags)
    if(NOT MSVC)
        target_compile_options(StratAtmosScreenshot PRIVATE -Wno-shadow -Wno-float-equal -Wno-switch-enum)
    endif()
endif()
