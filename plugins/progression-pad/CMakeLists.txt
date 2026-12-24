cmake_minimum_required(VERSION 3.22)
project(ProgressionPad VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(PP_BUILD_TESTS "Build the JUCE-free engine test executable (Tests/engine_test.cpp)" OFF)
option(PP_TESTS_ONLY  "With PP_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)
set(PP_JUCE_DIR "" CACHE PATH "Use a local JUCE checkout instead of fetching")

if(PP_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp Source/Engine/Player.cpp Source/Engine/Chords.cpp Source/Presets.cpp)
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(PP_TESTS_ONLY)
        return()
    endif()
endif()

if(PP_JUCE_DIR)
    add_subdirectory(${PP_JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# AU only exists on macOS; JUCE skips formats a platform can't build.
set(PP_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND PP_FORMATS AU)
endif()
if(WIN32)
    set(PP_COPY TRUE)
else()
    set(PP_COPY FALSE)
endif()

juce_add_plugin(ProgressionPad
    COMPANY_NAME "OlAudio"
    BUNDLE_ID "com.olaudio.progressionpad"
    PRODUCT_NAME "Progression Pad"
    FORMATS ${PP_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${PP_COPY}
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Prgp
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    DESCRIPTION "Chord pads with next-chord hints and a host-synced progression timeline, MIDI out"
    VERSION ${PROJECT_VERSION})

file(GLOB PP_SOURCES CONFIGURE_DEPENDS
    Source/*.cpp Source/Engine/*.cpp Source/UI/*.cpp)
target_sources(ProgressionPad PRIVATE ${PP_SOURCES})
target_include_directories(ProgressionPad PRIVATE Source)

target_compile_definitions(ProgressionPad PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(ProgressionPad
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Editor screenshot for the docs (Linux: xvfb-run -a <exe> <outputDir>)
option(PP_SCREENSHOT "Build the editor screenshot tool" OFF)
if(PP_SCREENSHOT)
    juce_add_console_app(ProgressionPadShot PRODUCT_NAME "ProgressionPadShot")
    target_sources(ProgressionPadShot PRIVATE Tests/Screenshot.cpp ${PP_SOURCES})
    target_include_directories(ProgressionPadShot PRIVATE Source)
    target_compile_definitions(ProgressionPadShot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Progression Pad" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=1 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(ProgressionPadShot PRIVATE juce::juce_audio_utils juce::juce_gui_extra juce::juce_recommended_config_flags)
endif()
