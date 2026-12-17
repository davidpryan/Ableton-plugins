cmake_minimum_required(VERSION 3.22)
project(GlassKeys VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Engine unit tests need no JUCE:  cmake -DGK_TESTS_ONLY=ON -DGK_BUILD_TESTS=ON
option(GK_BUILD_TESTS "Build the DSP engine tests" OFF)
option(GK_TESTS_ONLY "Skip JUCE and the plug-in (tests only)" OFF)

if (GK_BUILD_TESTS)
    enable_testing()
    add_executable(gk_engine_test Tests/engine_test.cpp Source/Presets.cpp)
    if (MSVC)
        target_compile_options(gk_engine_test PRIVATE /O2 /W3)
    else()
        target_compile_options(gk_engine_test PRIVATE -O2 -Wall -Wextra)
    endif()
    add_test(NAME engine COMMAND gk_engine_test)
endif()

if (NOT GK_TESTS_ONLY)
    # JUCE: use a local checkout if JUCE_DIR is given, otherwise fetch a pinned release.
    include(FetchContent)
    if (JUCE_DIR)
        add_subdirectory(${JUCE_DIR} juce EXCLUDE_FROM_ALL)
    else()
        FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW ON)
        FetchContent_MakeAvailable(juce)
    endif()

    juce_add_plugin(GlassKeys
        COMPANY_NAME "GlassKeysAudio"
        PLUGIN_MANUFACTURER_CODE Gkau
        PLUGIN_CODE Gkey
        FORMATS AU VST3 Standalone
        PRODUCT_NAME "Glass Keys"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_CATEGORIES Instrument Synth
        BUNDLE_ID com.glasskeysaudio.glasskeys)

    target_sources(GlassKeys PRIVATE
        Source/PluginProcessor.cpp Source/UI/PluginEditor.cpp Source/Presets.cpp)

    target_compile_definitions(GlassKeys PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

    target_link_libraries(GlassKeys PRIVATE
        juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

    if (MSVC)
        target_compile_options(GlassKeys PRIVATE /O2)
    else()
        target_compile_options(GlassKeys PRIVATE -O2)
    endif()
endif()

# Renders the editor to PNG (run under xvfb-run on Linux): GlassKeysScreenshot <output dir>
option(GK_BUILD_SCREENSHOT "Build the editor screenshot tool" OFF)
if(GK_BUILD_SCREENSHOT AND NOT GK_TESTS_ONLY)
    juce_add_console_app(GlassKeysScreenshot PRODUCT_NAME "GlassKeysScreenshot")
    target_sources(GlassKeysScreenshot PRIVATE
        Source/PluginProcessor.cpp Source/UI/PluginEditor.cpp Source/Presets.cpp Tests/Screenshot.cpp)
    target_include_directories(GlassKeysScreenshot PRIVATE Source)
    target_compile_definitions(GlassKeysScreenshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1
        JucePlugin_Name="Glass Keys" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1
        JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0 JucePlugin_VersionString="${PROJECT_VERSION}")
    target_link_libraries(GlassKeysScreenshot PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
