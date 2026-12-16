cmake_minimum_required(VERSION 3.22)
project(MixMasterAssistant VERSION 1.0.0 LANGUAGES C CXX)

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

option(MMA_BUILD_TESTS "Build the engine tests" ON)

# AU only exists on macOS; JUCE skips formats a platform can't build.
set(MMA_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND MMA_FORMATS AU)
endif()

set(MMA_ENGINE_SOURCES
    Source/Engine/Modules.cpp
    Source/Engine/Analysis.cpp
    Source/Engine/Assistant.cpp
    Source/Engine/MasterEngine.cpp
    Source/Presets.cpp)

juce_add_plugin(MixMasterAssistant
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.mixmasterassistant"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Mmas
    FORMATS ${MMA_FORMATS}
    PRODUCT_NAME "Mix and Master Assistant"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Mastering EQ Dynamics
    AU_MAIN_TYPE kAudioUnitType_Effect
    DESCRIPTION "Mastering chain, mix assistant, auto-EQ and resonance suppressor")

target_sources(MixMasterAssistant PRIVATE
    ${MMA_ENGINE_SOURCES}
    Source/PluginProcessor.cpp
    Source/UI/LookAndFeel.cpp
    Source/UI/PluginEditor.cpp)
target_include_directories(MixMasterAssistant PRIVATE Source)
target_compile_definitions(MixMasterAssistant PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(MixMasterAssistant
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(NOT MSVC)
    target_compile_options(MixMasterAssistant PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum)
else()
    target_compile_options(MixMasterAssistant PRIVATE /fp:fast)
endif()

if(MMA_BUILD_TESTS)
    add_executable(mma_engine_test Tests/engine_test.cpp ${MMA_ENGINE_SOURCES})
    target_include_directories(mma_engine_test PRIVATE Source)
    target_compile_features(mma_engine_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(mma_engine_test PRIVATE /fp:fast /bigobj)
    else()
        target_compile_options(mma_engine_test PRIVATE -ffast-math -O2)
    endif()
endif()

# Renders the editor to PNG (run under xvfb-run on Linux): MmaScreenshot <output dir>
option(MMA_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(MMA_BUILD_SCREENSHOT)
    juce_add_console_app(MmaScreenshot PRODUCT_NAME "MmaScreenshot")
    target_sources(MmaScreenshot PRIVATE
        ${MMA_ENGINE_SOURCES} Source/PluginProcessor.cpp Source/UI/LookAndFeel.cpp Source/UI/PluginEditor.cpp Tests/Screenshot.cpp)
    target_include_directories(MmaScreenshot PRIVATE Source)
    target_compile_definitions(MmaScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Mix and Master Assistant" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="1.0.0")
    target_link_libraries(MmaScreenshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    if(NOT MSVC)
        target_compile_options(MmaScreenshot PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum)
    endif()
endif()
