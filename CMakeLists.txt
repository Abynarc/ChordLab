cmake_minimum_required(VERSION 3.22)
if(CMAKE_HOST_APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Target architecture (M1 and later)")
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS for the arm64 AU")
endif()
project(ChordLab VERSION 1.0.1 LANGUAGES C CXX)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(Threads REQUIRED)
add_library(ChordLabCore STATIC
    Source/Core/Progression.cpp Source/Core/Harmony.cpp Source/Core/RhythmParser.cpp
    Source/Core/VoicingEngine.cpp Source/Core/ProgressionGenerator.cpp Source/Core/ProgressionStore.cpp
    Source/Playback/PlaybackSnapshot.cpp Source/Playback/TransportScheduler.cpp
    Source/State/StateSerializer.cpp)
target_include_directories(ChordLabCore PUBLIC Source)
target_compile_features(ChordLabCore PUBLIC cxx_std_17)
target_link_libraries(ChordLabCore PUBLIC Threads::Threads)
target_compile_options(ChordLabCore PRIVATE -Wall -Wextra -Wpedantic)
if(NOT APPLE)
    message(FATAL_ERROR "The ChordLab Audio Unit requires macOS.")
endif()
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    message(FATAL_ERROR "JUCE is missing. Run: git submodule update --init --recursive")
endif()
# Gitlink pins JUCE 8.0.12: 29396c22c93392d6738e021b83196283d6e4d850.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt" juce_project)
if(NOT juce_project MATCHES "project\\(JUCE VERSION 8\\.0\\.12 ")
    message(FATAL_ERROR "ChordLab requires JUCE 8.0.12. Restore the pinned submodule.")
endif()
add_subdirectory(JUCE EXCLUDE_FROM_ALL)
juce_add_plugin(ChordLab
    COMPANY_NAME "ChordLab" BUNDLE_ID "com.chordlab.midi"
    PLUGIN_MANUFACTURER_CODE ChLb PLUGIN_CODE Chd1
    FORMATS AU AU_MAIN_TYPE kAudioUnitType_MIDIProcessor PRODUCT_NAME "ChordLab"
    IS_MIDI_EFFECT TRUE NEEDS_MIDI_INPUT TRUE NEEDS_MIDI_OUTPUT TRUE IS_SYNTH FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE COPY_PLUGIN_AFTER_BUILD FALSE)
juce_generate_juce_header(ChordLab)
target_sources(ChordLab PRIVATE
    Source/PluginProcessor.cpp Source/PluginProcessor.h
    Source/PluginEditor.cpp Source/PluginEditor.h
    Source/Midi/MidiExporter.cpp Source/Midi/MidiDragFileCache.cpp
    Source/UI/MidiDragComponent.cpp Source/UI/ChordTimeline.cpp)
target_compile_features(ChordLab PRIVATE cxx_std_17)
target_compile_definitions(ChordLab PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(ChordLab PRIVATE ChordLabCore
    juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_extra)
