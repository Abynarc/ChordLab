#pragma once
#include <JuceHeader.h>
#include "Core/ProgressionStore.h"
#include "Playback/TransportScheduler.h"
#include <atomic>
#include <mutex>

class ChordLabAudioProcessor : public juce::AudioProcessor
{
public:
    ChordLabAudioProcessor();
    ~ChordLabAudioProcessor() override = default;
    void prepareToPlay (double, int) override;
    void releaseResources() override { reset(); }
    void reset() override { routingReset = true; scheduler.requestReset(); previewPosition.store (0, std::memory_order_relaxed); }
    bool isBusesLayoutSupported (const BusesLayout& layout) const override
    {
        return layout.getMainInputChannelSet().isDisabled() && layout.getMainOutputChannelSet().isDisabled();
    }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ChordLab"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    chordlab::GenerationFeedback generateProgression (const chordlab::GenerationSettings&, bool avoidRepeat = false);
    bool editChord (std::uint64_t revision, std::size_t index, std::optional<chordlab::ChordEvent> replacement);
    bool moveHistory (bool redo);
    bool canMoveHistory (bool redo) const { return store.canMoveHistory (redo); }
    bool setDraftSettings (const chordlab::GenerationSettings&);
    bool setVelocity (int);
    bool setPreviewEnabled (bool);
    chordlab::GenerationSettings getDraftSettings() const { return store.draftSettings(); }
    chordlab::ProgressionDocument getDocument() const { return store.documentCopy(); }
    std::uint64_t appliedRevision() const noexcept { return store.appliedRevision(); }
    bool exportMidi (const juce::File&) const;
    juce::String getProgressionSummary() const;
    juce::String stateNotice() const;
    bool midiOverflowed() const noexcept { return overflow.load(); }
    chordlab::Tick previewTick (std::uint64_t revision) const noexcept
    {
        const auto position = previewPosition.load (std::memory_order_relaxed);
        return position != 0 && position >> 16 == revision
            ? static_cast<chordlab::Tick> (position & 0xffff) - 1 : -1;
    }
    bool meterDiffers() const noexcept { return otherMeter.load(); }

private:
    chordlab::ProgressionStore store;
    chordlab::TransportScheduler scheduler;
    chordlab::MidiBlock notes;
    juce::MidiBuffer generatedMidi;
    std::array<std::array<std::uint16_t, 128>, 16> forwarded {};
    std::array<bool, 16> sustain {}, pitchBent {};
    bool previousPreview = false, routingReset = true;
    std::atomic<std::uint64_t> previewPosition {0};
    std::atomic<bool> overflow {false}, otherMeter {false};
    mutable std::mutex noticeMutex;
    juce::String notice;

    void rememberInput (const juce::MidiBuffer&) noexcept;
    void flushInput() noexcept;
    void changedByUser();
    void setNotice (juce::String);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordLabAudioProcessor)
};
