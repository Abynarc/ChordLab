#pragma once
#include <JuceHeader.h>
#include "Core/Progression.h"

class ChordTimeline final : public juce::Component
{
public:
    void layout (const chordlab::ProgressionDocument&, int availableWidth,
                 const std::vector<std::unique_ptr<juce::TextButton>>&);
    void paint (juce::Graphics&) override;

private:
    std::vector<int> beats;
};

class TimelineChordButton final : public juce::TextButton
{
public:
    explicit TimelineChordButton (juce::Viewport& parent) : viewport (parent) {}
    void focusGained (FocusChangeType cause) override
    {
        juce::TextButton::focusGained (cause);
        const int left = viewport.getViewPositionX();
        const int right = left + viewport.getViewWidth();
        if (getX() < left) viewport.setViewPosition (getX(), 0);
        else if (getRight() > right) viewport.setViewPosition (getRight() - viewport.getViewWidth(), 0);
    }

private:
    juce::Viewport& viewport;
};
