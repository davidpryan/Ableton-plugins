cmake_minimum_required(VERSION 3.22)
project(ChordEngine VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(CE_BUILD_TESTS "Build the JUCE-free engine test executable (Tests/engine_test.cpp)" OFF)
option(CE_TESTS_ONLY  "With CE_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(CE_BUILD_TESTS)
    add_executable(engine_test Tests/engine_test.cpp Source/Engine/Theory.cpp Source/Engine/Harmony.cpp Source/Engine/ChordEngine.cpp)
    target_include_directories(engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME engine_test COMMAND engine_test)
    if(CE_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
if(DEFINED ENV{CE_JUCE_DIR} AND EXISTS "$ENV{CE_JUCE_DIR}/CMakeLists.txt")
    add_subdirectory($ENV{CE_JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(WIN32)
    set(CE_COPY TRUE)
else()
    set(CE_COPY FALSE)
endif()

juce_add_plugin(ChordEngine
    COMPANY_NAME "ChordEngine"
    PRODUCT_NAME "Chord Engine"
    FORMATS AU VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${CE_COPY}
    PLUGIN_MANUFACTURER_CODE Cnen
    PLUGIN_CODE Cheg
    VST3_CATEGORIES Instrument Synth
    VERSION ${PROJECT_VERSION})

file(GLOB CE_SOURCES CONFIGURE_DEPENDS
    Source/*.cpp Source/Engine/*.cpp Source/UI/*.cpp)
target_sources(ChordEngine PRIVATE ${CE_SOURCES})
target_include_directories(ChordEngine PRIVATE Source)

target_compile_definitions(ChordEngine PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(ChordEngine
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

option(CE_BUILD_SCREENSHOT "Build the editor screenshot tool (Tests/Screenshot.cpp)" OFF)
if(CE_BUILD_SCREENSHOT)
    juce_add_console_app(ChordEngineScreenshot PRODUCT_NAME "ChordEngineScreenshot")
    target_sources(ChordEngineScreenshot PRIVATE Tests/Screenshot.cpp ${CE_SOURCES})
    target_include_directories(ChordEngineScreenshot PRIVATE Source)
    target_compile_definitions(ChordEngineScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Chord Engine" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=1 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(ChordEngineScreenshot PRIVATE juce::juce_audio_utils juce::juce_gui_extra juce::juce_recommended_config_flags)
endif()
