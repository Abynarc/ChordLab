#include "ChordTimeline.h"

void ChordTimeline::layout (const chordlab::ProgressionDocument& document, int availableWidth,
                            const std::vector<std::unique_ptr<juce::TextButton>>& cards)
{
    int left = 0;
    beats.clear();
    auto beatTick = chordlab::Tick {0};
    const double pixelsPerTick = static_cast<double> (availableWidth) / static_cast<double> (document.totalTicks);
    for (std::size_t i = 0; i < document.chords.size(); ++i)
    {
        const auto& event = document.chords[i];
        // Keep short rhythmic slots wide enough for the name and lock marker.
        const int width = std::max (58, juce::roundToInt (event.slotTicks * pixelsPerTick));
        while (beatTick < event.startTick + event.slotTicks)
        {
            const double fraction = static_cast<double> (beatTick - event.startTick) / static_cast<double> (event.slotTicks);
            beats.push_back (left + juce::roundToInt (fraction * width));
            beatTick += chordlab::ticksPerQuarter;
        }
        cards[i]->setBounds (left + 2, 24, width - 4, 36);
        left += width;
    }
    setSize (std::max (availableWidth, left), 64);
    repaint();
}

void ChordTimeline::paint (juce::Graphics& graphics)
{
    graphics.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    for (std::size_t i = 0; i < beats.size(); ++i)
    {
        const bool bar = i % 4 == 0;
        const auto x = beats[i];
        graphics.setColour (juce::Colour (bar ? 0xff8599b7 : 0xff465571));
        graphics.drawVerticalLine (x, bar ? 0.0f : 16.0f, 24.0f);
        if (bar)
        {
            graphics.setColour (juce::Colour (0xffc2d1e4));
            graphics.drawText (juce::String (static_cast<int> (i / 4 + 1)), x + 5, 0, 25, 16,
                               juce::Justification::centredLeft);
        }
    }
}
