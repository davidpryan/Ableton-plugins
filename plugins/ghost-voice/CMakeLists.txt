cmake_minimum_required(VERSION 3.22)
project(GhostVoice VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    # Static runtime so the .vst3 has no VC++ redistributable dependency
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(GV_BUILD_PLUGIN "Build the JUCE plug-in" ON)
option(GV_BUILD_TESTS  "Build the offline DSP test harness (no JUCE needed)" ON)
option(GV_COPY_AFTER_BUILD "Copy the VST3 into the system VST3 folder after building (needs admin on Windows)" OFF)
set(GV_JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (leave empty to download JUCE 8)")

# ---------------------------------------------------------------- DSP core (no JUCE)
add_library(GhostVoiceDSP STATIC
    Source/dsp/GhostVoiceEngine.cpp
    Source/dsp/PitchTracker.cpp)
target_include_directories(GhostVoiceDSP PUBLIC Source)
set_target_properties(GhostVoiceDSP PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(GhostVoiceDSP PRIVATE /W4 /fp:fast)
else()
    target_compile_options(GhostVoiceDSP PRIVATE -Wall -Wextra -O2)
endif()

# ---------------------------------------------------------------- Plug-in
if(GV_BUILD_PLUGIN)
    if(GV_JUCE_DIR)
        add_subdirectory(${GV_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE)
    else()
        include(FetchContent)
        FetchContent_Declare(JUCE
            GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
            GIT_TAG 8.0.18-security
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(JUCE)
    endif()

    # AU only exists on macOS; JUCE skips formats a platform can't build.
    set(GV_FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND GV_FORMATS AU)
    endif()

    juce_add_plugin(GhostVoice
        COMPANY_NAME "OlAudio"
        COMPANY_WEBSITE "https://github.com/davidpryan/Ableton-plugins"
        BUNDLE_ID com.olaudio.ghostvoice
        PLUGIN_MANUFACTURER_CODE Olau
        PLUGIN_CODE Ghvo
        FORMATS ${GV_FORMATS}
        AU_MAIN_TYPE kAudioUnitType_Effect
        PRODUCT_NAME "Ghost Voice"
        VERSION ${PROJECT_VERSION}
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD ${GV_COPY_AFTER_BUILD}
        VST3_CATEGORIES Fx Pitch\ Shift)

    file(GLOB GV_UI_SOURCES CONFIGURE_DEPENDS Source/ui/*.cpp)
    target_sources(GhostVoice PRIVATE
        Source/Parameters.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/PresetManager.cpp
        Source/HelpText.cpp
        ${GV_UI_SOURCES})

    target_compile_definitions(GhostVoice PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(GhostVoice
        PRIVATE
            GhostVoiceDSP
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------- Tests
if(GV_BUILD_TESTS)
    add_executable(GhostVoiceTests tests/EngineTests.cpp)
    target_link_libraries(GhostVoiceTests PRIVATE GhostVoiceDSP)
    enable_testing()
    add_test(NAME GhostVoiceTests COMMAND GhostVoiceTests)
endif()
