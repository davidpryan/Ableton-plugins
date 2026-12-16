cmake_minimum_required(VERSION 3.22)
project(SampleMap VERSION 1.0.0 LANGUAGES C CXX)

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

option(SAMPLEMAP_BUILD_TESTS "Build the engine tests" OFF)

set(SAMPLEMAP_ENGINE_SOURCES
    Source/Engine/Features.cpp
    Source/Engine/Classifier.cpp
    Source/Engine/DrumGen.cpp
    Source/Engine/MapLayout.cpp
    Source/Engine/PadEngine.cpp
    Source/Engine/Sequencer.cpp
    Source/Presets.cpp)

set(SAMPLEMAP_PLUGIN_SOURCES
    Source/Library.cpp
    Source/PluginProcessor.cpp
    Source/UI/LookAndFeel.cpp
    Source/UI/MapView.cpp
    Source/UI/Widgets.cpp
    Source/UI/PluginEditor.cpp)

juce_add_plugin(SampleMap
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.samplemap"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Smap
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Sample Map"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Drum Sampler
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    DESCRIPTION "Sample browser by sound, kit builder, drum generator and step sequencer")

target_sources(SampleMap PRIVATE ${SAMPLEMAP_ENGINE_SOURCES} ${SAMPLEMAP_PLUGIN_SOURCES})
target_include_directories(SampleMap PRIVATE Source)
target_compile_definitions(SampleMap PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_MP3AUDIOFORMAT=1 JUCE_USE_FLAC=1 JUCE_USE_OGGVORBIS=1)
target_link_libraries(SampleMap
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(NOT MSVC)
    target_compile_options(SampleMap PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum -Wno-sign-conversion -Wno-conversion)
else()
    target_compile_options(SampleMap PRIVATE /fp:fast /bigobj)
endif()

if(SAMPLEMAP_BUILD_TESTS)
    add_executable(samplemap_engine_test Tests/engine_test.cpp ${SAMPLEMAP_ENGINE_SOURCES})
    target_include_directories(samplemap_engine_test PRIVATE Source)
    target_compile_features(samplemap_engine_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(samplemap_engine_test PRIVATE /fp:fast /bigobj)
    else()
        target_compile_options(samplemap_engine_test PRIVATE -ffast-math -O2)
    endif()
endif()

# Renders the editor to PNG (run under xvfb-run on Linux): SampleMapScreenshot <output dir> [sample folder]
option(SAMPLEMAP_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(SAMPLEMAP_BUILD_SCREENSHOT)
    juce_add_console_app(SampleMapScreenshot PRODUCT_NAME "SampleMapScreenshot")
    target_sources(SampleMapScreenshot PRIVATE ${SAMPLEMAP_ENGINE_SOURCES} ${SAMPLEMAP_PLUGIN_SOURCES} Tests/Screenshot.cpp)
    target_include_directories(SampleMapScreenshot PRIVATE Source)
    target_compile_definitions(SampleMapScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_USE_FLAC=1 JUCE_USE_OGGVORBIS=1
        JucePlugin_Name="Sample Map" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=1 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="1.0.0")
    target_link_libraries(SampleMapScreenshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    if(NOT MSVC)
        target_compile_options(SampleMapScreenshot PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum)
    endif()
endif()
