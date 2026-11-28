#pragma once
#include <JuceHeader.h>
#include "Core/Progression.h"

namespace chordlab
{
using FileCommit = bool (*) (const juce::File&, const juce::File&);
juce::Result serialiseMidi (const ProgressionDocument&, juce::MemoryBlock&);
juce::Result exportMidi (const ProgressionDocument&, const juce::File&, FileCommit commit = nullptr);
}
