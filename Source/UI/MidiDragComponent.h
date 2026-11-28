#pragma once
#include "Midi/MidiDragFileCache.h"
#include <functional>

class MidiDragComponent : public juce::TextButton
{
public:
    MidiDragComponent (chordlab::MidiDragFileCache&, std::function<chordlab::ProgressionDocument()>);
    void refresh (const chordlab::ProgressionDocument&);
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
private:
    chordlab::MidiDragFileCache& cache;
    std::function<chordlab::ProgressionDocument()> document;
    bool started = false, active = false;
};
