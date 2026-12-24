cmake_minimum_required(VERSION 3.22)
project(BreakSampler VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BSM_BUILD_TESTS "Build the JUCE-free engine test (Tests/engine_test.cpp)" OFF)

if(BSM_BUILD_TESTS)
    add_executable(bsm_engine_test Tests/engine_test.cpp)
    target_include_directories(bsm_engine_test PRIVATE Source/Engine)
    if(NOT MSVC)
        target_compile_options(bsm_engine_test PRIVATE -O2)
    endif()
endif()

include(FetchContent)
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(BreakSampler
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.breaksampler"
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Brks
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Break Sampler"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VERSION ${PROJECT_VERSION}
    VST3_CATEGORIES Instrument Sampler
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    DESCRIPTION "Break slicer and resequencer with 12-bit vintage sampler colour")

target_sources(BreakSampler PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(BreakSampler PRIVATE Source)
target_compile_definitions(BreakSampler PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_MP3AUDIOFORMAT=1 JUCE_USE_FLAC=1 JUCE_USE_OGGVORBIS=1)
target_link_libraries(BreakSampler
    PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
