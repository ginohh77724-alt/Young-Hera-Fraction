cmake_minimum_required(VERSION 3.22)
project(YHDrillFraction VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE se descarga solo la primera vez (necesita Git e internet).
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(YHDrillFraction
    COMPANY_NAME "RHL"
    PRODUCT_NAME "YH - Drill Fraction"
    PLUGIN_MANUFACTURER_CODE Rhlz
    PLUGIN_CODE Ydrf
    FORMATS VST3 Standalone
    VST3_CATEGORIES Instrument
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

target_sources(YHDrillFraction PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/DeepHouseNeverRepeatEngine.cpp
    Source/MusicTheoryEngine.cpp
    Source/MelodyGenerator.cpp
    Source/DrumGenerator.cpp
    Source/MidiStyleTrainer.cpp
    Source/ThreeFolderSoundLoader.cpp
    Source/IndependentStemExporter.cpp)

target_compile_definitions(YHDrillFraction PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)

target_link_libraries(YHDrillFraction
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
