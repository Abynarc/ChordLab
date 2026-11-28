#include "MidiExporter.h"
#include "Playback/PlaybackSnapshot.h"
#include <cstdio>

namespace chordlab
{
juce::Result serialiseMidi (const ProgressionDocument& document, juce::MemoryBlock& bytes)
{
    const auto snapshot = makePlaybackSnapshot (document);
    if (!snapshot) return juce::Result::fail ("The sequence is invalid.");
    juce::MidiMessageSequence sequence;
    sequence.addEvent (juce::MidiMessage::textMetaEvent (3, "ChordLab"), 0);
    sequence.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
    for (std::size_t i = 0; i < snapshot->eventCount; ++i)
    {
        const auto& e = snapshot->events[i];
        sequence.addEvent (e.velocity ? juce::MidiMessage::noteOn (e.channel, e.note, e.velocity)
                                     : juce::MidiMessage::noteOff (e.channel, e.note),
                           static_cast<double> (e.tick));
    }
    sequence.addEvent (juce::MidiMessage::endOfTrack(), static_cast<double> (document.totalTicks));
    juce::MidiFile midi;
    midi.setTicksPerQuarterNote (static_cast<int> (ticksPerQuarter));
    midi.addTrack (sequence);
    bytes.reset();
    juce::MemoryOutputStream stream (bytes, false);
    if (!midi.writeTo (stream, 0)) return juce::Result::fail ("Could not encode MIDI.");
    return juce::Result::ok();
}
juce::Result exportMidi (const ProgressionDocument& document, const juce::File& destination, FileCommit commit)
{
    juce::MemoryBlock bytes;
    if (auto result = serialiseMidi (document, bytes); result.failed()) return result;
    if (destination == juce::File {} || destination.isDirectory() || !destination.getParentDirectory().isDirectory())
        return juce::Result::fail ("Choose an existing folder and a MIDI filename.");
    const auto path = destination.getSiblingFile ("." + destination.getFileName()
                                                  + "-" + juce::Uuid().toString() + ".tmp");
    juce::TemporaryFile temporary (destination, path);
    {
        juce::FileOutputStream output (path);
        if (!output.openedOk() || !output.write (bytes.getData(), bytes.getSize()))
            return juce::Result::fail ("Could not write the temporary MIDI file. The original was kept.");
        output.flush();
        if (output.getStatus().failed())
            return juce::Result::fail ("Could not finish writing MIDI. The original was kept.");
    } // Close before rename.
    if (path.getSize() != static_cast<juce::int64> (bytes.getSize()))
        return juce::Result::fail ("Incomplete MIDI write. The original was kept.");
    const bool replaced = commit ? commit (path, destination)
        : std::rename (path.getFullPathName().toRawUTF8(), destination.getFullPathName().toRawUTF8()) == 0;
    if (!replaced) return juce::Result::fail ("Could not replace the MIDI file. The original was kept.");
    return juce::Result::ok();
}
}
