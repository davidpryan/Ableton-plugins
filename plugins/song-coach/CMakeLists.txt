cmake_minimum_required(VERSION 3.22)
project(SongCoach VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(SONG_BUILD_TESTS "Build the JUCE-free engine test executable (Tests/engine_test.cpp)" OFF)
option(SONG_TESTS_ONLY  "With SONG_BUILD_TESTS: skip fetching JUCE and the plug-in" OFF)

if(SONG_BUILD_TESTS)
    add_executable(song_engine_test Tests/engine_test.cpp Source/Engine/Theory.cpp Source/Engine/Coach.cpp Source/Engine/Song.cpp Source/Engine/Topline.cpp)
    target_include_directories(song_engine_test PRIVATE Source)
    enable_testing()
    add_test(NAME song_engine_test COMMAND song_engine_test)
    if(SONG_TESTS_ONLY)
        return()
    endif()
endif()

include(FetchContent)
if(DEFINED ENV{SONG_JUCE_DIR} AND EXISTS "$ENV{SONG_JUCE_DIR}/CMakeLists.txt")
    add_subdirectory($ENV{SONG_JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(WIN32)
    set(SONG_COPY TRUE)
else()
    set(SONG_COPY FALSE)
endif()

juce_add_plugin(SongCoach
    COMPANY_NAME "SongCoach"
    PRODUCT_NAME "Song Coach"
    FORMATS AU VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${SONG_COPY}
    PLUGIN_MANUFACTURER_CODE Olau
    PLUGIN_CODE Sgcc
    VST3_CATEGORIES Instrument Synth
    VERSION ${PROJECT_VERSION})

file(GLOB SONG_SOURCES CONFIGURE_DEPENDS
    Source/*.cpp Source/Engine/*.cpp Source/UI/*.cpp)
target_sources(SongCoach PRIVATE ${SONG_SOURCES})
target_include_directories(SongCoach PRIVATE Source)

target_compile_definitions(SongCoach PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(SongCoach
    PRIVATE
        juce::juce_audio_utils
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline processor test: runs the real processor (transport, MIDI out, perform mode, state) without a host.
option(SONG_BUILD_PROC_TEST "Build Tests/processor_test.cpp" OFF)
if(SONG_BUILD_PROC_TEST)
    juce_add_console_app(SongProcTest PRODUCT_NAME "SongProcTest")
    target_sources(SongProcTest PRIVATE Tests/processor_test.cpp ${SONG_SOURCES})
    target_include_directories(SongProcTest PRIVATE Source)
    target_compile_definitions(SongProcTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(SongProcTest PRIVATE juce::juce_audio_utils juce::juce_gui_extra juce::juce_recommended_config_flags)
    enable_testing()
    add_test(NAME song_processor_test COMMAND SongProcTest)
endif()
