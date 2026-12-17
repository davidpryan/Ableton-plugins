cmake_minimum_required(VERSION 3.22)
project(Character VERSION 1.1.0 LANGUAGES C CXX)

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

option(CHARACTER_BUILD_TESTS "Build the engine tests" ON)

# AU only exists on macOS; JUCE skips formats a platform can't build.
set(CHARACTER_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND CHARACTER_FORMATS AU)
endif()

set(CHARACTER_ENGINE_SOURCES
    Source/Engine/CharacterEngine.cpp
    Source/Presets.cpp)

juce_add_plugin(Character
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.character"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Chrc
    FORMATS ${CHARACTER_FORMATS}
    PRODUCT_NAME "Character"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect
    DESCRIPTION "Analog saturation, single and multiband")

target_sources(Character PRIVATE
    ${CHARACTER_ENGINE_SOURCES}
    Source/PluginProcessor.cpp
    Source/UI/LookAndFeel.cpp
    Source/UI/PluginEditor.cpp)
# shared analog-modelling library (tape, tube, console, inflator, destroy), also used by Console Strip
set(ANALOG_SHARED_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../shared)
target_include_directories(Character PRIVATE Source ${ANALOG_SHARED_DIR})
target_compile_definitions(Character PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Character
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(NOT MSVC)
    target_compile_options(Character PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum)
else()
    target_compile_options(Character PRIVATE /fp:fast)
endif()

if(CHARACTER_BUILD_TESTS)
    add_executable(character_engine_test Tests/engine_test.cpp ${CHARACTER_ENGINE_SOURCES})
    target_include_directories(character_engine_test PRIVATE Source ${ANALOG_SHARED_DIR})
    target_compile_features(character_engine_test PRIVATE cxx_std_17)
    if(MSVC)
        target_compile_options(character_engine_test PRIVATE /fp:fast /bigobj)
    else()
        target_compile_options(character_engine_test PRIVATE -ffast-math -O2)
    endif()
endif()

# Renders the editor to PNG (run under xvfb-run on Linux): CharacterScreenshot <output dir>
option(CHARACTER_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(CHARACTER_BUILD_SCREENSHOT)
    juce_add_console_app(CharacterScreenshot PRODUCT_NAME "CharacterScreenshot")
    target_sources(CharacterScreenshot PRIVATE
        ${CHARACTER_ENGINE_SOURCES} Source/PluginProcessor.cpp Source/UI/LookAndFeel.cpp Source/UI/PluginEditor.cpp Tests/Screenshot.cpp)
    target_include_directories(CharacterScreenshot PRIVATE Source ${ANALOG_SHARED_DIR})
    target_compile_definitions(CharacterScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Character" JucePlugin_IsSynth=0 JucePlugin_WantsMidiInput=0
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="1.1.0")
    target_link_libraries(CharacterScreenshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    if(NOT MSVC)
        target_compile_options(CharacterScreenshot PRIVATE -ffast-math -Wno-shadow -Wno-float-equal -Wno-switch-enum)
    endif()
endif()
