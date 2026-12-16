cmake_minimum_required(VERSION 3.22)
project(VoxMachine VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(VOXMACHINE_BUILD_TESTS "Build the engine tests" OFF)
option(VOXMACHINE_TESTS_ONLY "Only build the engine tests (no JUCE)" OFF)
option(VOXMACHINE_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)

set(VOXMACHINE_ENGINE_SOURCES
    Source/Engine/CarrierSynth.cpp
    Source/Engine/Vocoder.cpp
    Source/Engine/Talkbox.cpp
    Source/Engine/PitchTracker.cpp
    Source/Engine/VoxEngine.cpp
    Source/Presets.cpp)

if(VOXMACHINE_BUILD_TESTS OR VOXMACHINE_TESTS_ONLY)
    add_executable(voxmachine_engine_test Tests/engine_test.cpp ${VOXMACHINE_ENGINE_SOURCES})
    target_include_directories(voxmachine_engine_test PRIVATE Source)
    target_compile_features(voxmachine_engine_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(voxmachine_engine_test PRIVATE /fp:fast /O2 /W3)
    else()
        target_compile_options(voxmachine_engine_test PRIVATE -ffast-math -O2 -Wall -Wextra)
    endif()
endif()

if(VOXMACHINE_TESTS_ONLY)
    return()
endif()

# Pass -DJUCE_DIR=/path/to/JUCE to use a local checkout; otherwise JUCE is fetched at configure time.
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(VOXMACHINE_PLUGIN_SOURCES
    Source/PluginProcessor.cpp
    Source/UI/PluginEditor.cpp)

juce_add_plugin(VoxMachine
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.voxmachine"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Vxmc
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Vox Machine"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Vocals
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    DESCRIPTION "Vocoder, talkbox and choir stacker for synth-voice leads")

target_sources(VoxMachine PRIVATE ${VOXMACHINE_ENGINE_SOURCES} ${VOXMACHINE_PLUGIN_SOURCES})
target_include_directories(VoxMachine PRIVATE Source)
target_compile_definitions(VoxMachine PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(VoxMachine
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(MSVC)
    target_compile_options(VoxMachine PRIVATE /fp:fast)
else()
    target_compile_options(VoxMachine PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum -Wno-sign-conversion
        -Wno-conversion -Wno-implicit-float-conversion -Wno-float-conversion)
endif()

# Renders the editor to PNG (run under xvfb-run on Linux): VoxMachineScreenshot <output dir>
if(VOXMACHINE_BUILD_SCREENSHOT)
    juce_add_console_app(VoxMachineScreenshot PRODUCT_NAME "VoxMachineScreenshot")
    target_sources(VoxMachineScreenshot PRIVATE ${VOXMACHINE_ENGINE_SOURCES} ${VOXMACHINE_PLUGIN_SOURCES} Tests/Screenshot.cpp)
    target_include_directories(VoxMachineScreenshot PRIVATE Source)
    target_compile_definitions(VoxMachineScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Vox Machine" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="1.0.0")
    target_link_libraries(VoxMachineScreenshot PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
    if(NOT MSVC)
        target_compile_options(VoxMachineScreenshot PRIVATE -ffast-math)
    endif()
endif()
