cmake_minimum_required(VERSION 3.22)
project(VocalSuite VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    # Static runtime so the .vst3 has no VC++ redistributable dependency
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(VS_BUILD_PLUGIN "Build the JUCE plug-in" ON)
option(VS_BUILD_TESTS  "Build the offline DSP test harness (no JUCE needed)" ON)
option(VS_COPY_AFTER_BUILD "Copy the VST3 into the system VST3 folder after building (needs admin on Windows)" OFF)
set(VS_JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (leave empty to download JUCE 8)")

# ---------------------------------------------------------------- DSP core (no JUCE)
add_library(VocalSuiteDSP STATIC
    Source/dsp/SuiteEngine.cpp
    Source/dsp/PitchEngine.cpp
    Source/dsp/PitchTracker.cpp)
target_include_directories(VocalSuiteDSP PUBLIC Source)
set_target_properties(VocalSuiteDSP PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(VocalSuiteDSP PRIVATE /W4 /fp:fast)
else()
    target_compile_options(VocalSuiteDSP PRIVATE -Wall -Wextra -O2)
endif()

# ---------------------------------------------------------------- Plug-in
if(VS_BUILD_PLUGIN)
    if(VS_JUCE_DIR)
        add_subdirectory(${VS_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 8.0.18-security
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(JUCE)
    endif()

    juce_add_plugin(VocalSuite
        COMPANY_NAME "OlAudio"
        COMPANY_WEBSITE "https://github.com/davidpryan/Ableton-plugins"
        BUNDLE_ID com.olaudio.vocalsuite
        PLUGIN_MANUFACTURER_CODE Olau
        PLUGIN_CODE Vsut
        FORMATS AU VST3 Standalone
        PRODUCT_NAME "Vocal Suite"
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD ${VS_COPY_AFTER_BUILD}
        VST3_CATEGORIES Fx Pitch\ Shift)

    target_sources(VocalSuite PRIVATE
        Source/Parameters.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PresetManager.cpp)

    target_compile_definitions(VocalSuite PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(VocalSuite
        PRIVATE
            VocalSuiteDSP
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------- Tests
if(VS_BUILD_TESTS)
    add_executable(VocalSuiteTests tests/EngineTests.cpp)
    target_link_libraries(VocalSuiteTests PRIVATE VocalSuiteDSP)
    enable_testing()
    add_test(NAME VocalSuiteTests COMMAND VocalSuiteTests)
endif()
