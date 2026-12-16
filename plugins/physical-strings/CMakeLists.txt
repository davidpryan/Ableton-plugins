cmake_minimum_required(VERSION 3.22)
project(PhysicalStrings VERSION 1.0.0 LANGUAGES C CXX)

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

option(PHYSICALSTRINGS_BUILD_TESTS "Build the engine tests" OFF)

set(PHYSICALSTRINGS_ENGINE_SOURCES
    Source/Engine/StringsEngine.cpp
    Source/Presets.cpp)

juce_add_plugin(PhysicalStrings
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.physicalstrings"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Phst
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Physical Strings"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    DESCRIPTION "Music box, kalimba, harp, marimba and tanpura physical models")

target_sources(PhysicalStrings PRIVATE
    ${PHYSICALSTRINGS_ENGINE_SOURCES}
    Source/PluginProcessor.cpp
    Source/UI/LookAndFeel.cpp
    Source/UI/PluginEditor.cpp)
target_include_directories(PhysicalStrings PRIVATE Source)
target_compile_definitions(PhysicalStrings PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(PhysicalStrings
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(NOT MSVC)
    target_compile_options(PhysicalStrings PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum)
else()
    target_compile_options(PhysicalStrings PRIVATE /fp:fast)
endif()

if(PHYSICALSTRINGS_BUILD_TESTS)
    add_executable(physicalstrings_engine_test Tests/engine_test.cpp ${PHYSICALSTRINGS_ENGINE_SOURCES})
    target_include_directories(physicalstrings_engine_test PRIVATE Source)
    target_compile_features(physicalstrings_engine_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(physicalstrings_engine_test PRIVATE /fp:fast /bigobj /O2)
    else()
        target_compile_options(physicalstrings_engine_test PRIVATE -ffast-math -O2)
    endif()
endif()

# Renders the editor to PNG (run under xvfb-run on Linux): PhysicalStringsScreenshot <output dir>
option(PHYSICALSTRINGS_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(PHYSICALSTRINGS_BUILD_SCREENSHOT)
    juce_add_console_app(PhysicalStringsScreenshot PRODUCT_NAME "PhysicalStringsScreenshot")
    target_sources(PhysicalStringsScreenshot PRIVATE
        ${PHYSICALSTRINGS_ENGINE_SOURCES} Source/PluginProcessor.cpp
        Source/UI/LookAndFeel.cpp Source/UI/PluginEditor.cpp Tests/Screenshot.cpp)
    target_include_directories(PhysicalStringsScreenshot PRIVATE Source)
    target_compile_definitions(PhysicalStringsScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Physical Strings" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="1.0.0")
    target_link_libraries(PhysicalStringsScreenshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    if(NOT MSVC)
        target_compile_options(PhysicalStringsScreenshot PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum)
    endif()
endif()
