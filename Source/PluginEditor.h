#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/MidiDragComponent.h"
#include "UI/ChordTimeline.h"

class ChordLabAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::MultiTimer
{
public:
    explicit ChordLabAudioProcessorEditor (ChordLabAudioProcessor&);
    ~ChordLabAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    ChordLabAudioProcessor& processor;
    chordlab::MidiDragFileCache dragCache;
    MidiDragComponent drag;
    juce::Label title, subtitle;
    juce::ComboBox keyBox, scaleBox, modeBox, lengthBox, rhythmPresetBox, registerBox;
    juce::Label keyLabel, scaleLabel, modeLabel, lengthLabel, rhythmLabel;
    juce::TextEditor rhythmEditor;
    juce::TextButton generateButton {"GENERATE"}, exportButton {"SAVE MIDI"}, previewButton {"PREVIEW OFF"};
    juce::Label hintLabel, rhythmFeedback, playbackStatus, registerLabel, gateLabel, velocityLabel, scaleIntervalsLabel, sequenceLabel;
    juce::Slider gate, velocity;
    std::array<juce::ToggleButton, 12> intervals;
    ChordTimeline chordList;
    juce::Viewport chordViewport;
    std::vector<std::unique_ptr<juce::TextButton>> chordButtons;
    juce::TextButton undoButton {"UNDO"}, redoButton {"REDO"};
    void refreshChords (const chordlab::ProgressionDocument&);
    void showChordMenu (std::size_t, std::uint64_t);
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::uint64_t observedRevision = 0;
    juce::String observedNotice;
    chordlab::GenerationSettings settingsFromControls() const;
    void draftChanged();
    void generate();
    void exportFile();
    void feedback (const juce::String&, bool error = false);
    void syncEditor();
    void timerCallback (int timerId) override;
    void updateHighlight();
    std::vector<std::pair<chordlab::Tick, chordlab::Tick>> chordRanges;
    int highlightedChord = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordLabAudioProcessorEditor)
};
