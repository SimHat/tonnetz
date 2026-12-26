cmake_minimum_required(VERSION 3.22)

project(TonnetzChords VERSION 0.1.0 LANGUAGES CXX)

option(TONNETZ_BUILD_TESTS "Build native tests and the UI snapshot tool" ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --- Pure logic (no JUCE): geometry, pitch mapping, trajectory, chord naming ----------------
add_library(tonnetz_core INTERFACE)
target_include_directories(tonnetz_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)

if(TONNETZ_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
    enable_testing()
    add_executable(tonnetz_core_tests tests/core_tests.cpp)
    target_link_libraries(tonnetz_core_tests PRIVATE tonnetz_core)
    add_test(NAME core_tests COMMAND tonnetz_core_tests)
endif()

# --- Plugin ------------------------------------------------------------------------------------
add_subdirectory(third_party/JUCE)

juce_add_plugin(TonnetzChords
    COMPANY_NAME "Tonnetz Tools"
    BUNDLE_ID "com.tonnetztools.tonnetzchords"
    PLUGIN_MANUFACTURER_CODE TnTl
    PLUGIN_CODE Tnzc
    FORMATS VST3
    VST3_AUTO_MANIFEST FALSE
    PRODUCT_NAME "Tonnetz Chords"
    DESCRIPTION "Tonnetz chord progression MIDI generator"
    # Instrument-type plugin so every DAW lets us route its MIDI output to other tracks.
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

set(TONNETZ_PLUGIN_SOURCES
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/TonnetzView.cpp
    src/InfoPanel.cpp
    src/KeyboardView.cpp)

target_sources(TonnetzChords PRIVATE ${TONNETZ_PLUGIN_SOURCES})

target_compile_definitions(TonnetzChords PUBLIC
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(TonnetzChords
    PRIVATE
        tonnetz_core
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# --- Linux-only helpers: processor smoke test + headless UI snapshot ----------------------------
if(TONNETZ_BUILD_TESTS)
    juce_add_console_app(tonnetz_ui_snapshot PRODUCT_NAME "Tonnetz UI Snapshot")
    target_sources(tonnetz_ui_snapshot PRIVATE tests/ui_snapshot.cpp ${TONNETZ_PLUGIN_SOURCES})
    target_compile_definitions(tonnetz_ui_snapshot PRIVATE
        JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_MODULE_AVAILABLE_juce_audio_utils=1
        JUCE_PLUGINHOST_VST3=1
        JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_include_directories(tonnetz_ui_snapshot PRIVATE src)
    target_link_libraries(tonnetz_ui_snapshot PRIVATE
        tonnetz_core juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
