#include "Progression.h"
#include "Harmony.h"
#include "RhythmParser.h"
#include <algorithm>

namespace chordlab
{
std::string validateSettings (const GenerationSettings& s)
{
    if (s.key < 0 || s.key > 11) return "Key must be between C and B.";
    if (!scaleMask (s) || s.customMask < 1 || s.customMask > 4095 || !(s.customMask & 1))
        return "Invalid scale intervals.";
    if (s.registerShift < 0 || s.registerShift > 2) return "Invalid register.";
    if (s.bars != 2 && s.bars != 4 && s.bars != 8) return "Length must be 2, 4 or 8 bars.";
    if (s.mode != GenerationMode::intelligent && s.mode != GenerationMode::random
        && s.mode != GenerationMode::hybrid) return "Unsupported generation mode.";
    if (s.gatePermille < 1 || s.gatePermille > 1000) return "Gate must be between 0.1% and 100%.";
    if (s.velocity < 1 || s.velocity > 127) return "Velocity must be between 1 and 127.";
    for (unsigned char c : s.rhythm)
        if ((c < 0x20 || c > 0x7e) && c != '\t' && c != '\r' && c != '\n')
            return "Rhythm contains unsupported characters.";
    if (s.rhythm.size() > maxRhythmCharacters) return "Rhythm is too long (maximum 256 characters).";
    return {};
}

std::string validateDocument (const ProgressionDocument& d)
{
    if (d.formatVersion != documentFormatVersion) return "Unsupported document version.";
    if (d.revision == 0) return "A published document needs a non-zero revision.";
    if (auto error = validateSettings (d.generatedSettings); !error.empty()) return error;
    if (auto error = validateSettings (d.draftSettings); !error.empty()) return error;
    if (!parseRhythm (d.generatedSettings.rhythm)) return "The generated rhythm is invalid.";
    if (d.totalTicks != d.generatedSettings.bars * ticksPerBar) return "Incorrect pattern length.";
    if (d.chords.empty() || d.chords.size() > maxChordEvents) return "Invalid chord count.";
    const auto choices = availableTriads (d.generatedSettings);
    Tick cursor = 0;
    for (const auto& e : d.chords)
    {
        if (e.startTick != cursor || e.slotTicks <= 0 || e.slotTicks > 16 * ticksPerQuarter)
            return "Chord slots must form a contiguous, ordered pattern.";
        if (cursor > d.totalTicks || e.slotTicks > d.totalTicks - cursor)
            return "A chord extends past the pattern.";
        if (e.soundingTicks <= 0 || e.soundingTicks > e.slotTicks) return "Invalid sounding duration.";
        if (e.velocity < 1 || e.velocity > 127) return "Invalid chord velocity.";
        if (e.chord.inversion < 0 || e.chord.inversion > 2) return "Invalid inversion.";
        const auto expected = std::find_if (choices.begin(), choices.end(), [&e] (const Triad& triad)
        {
            return triad.chord.degree == e.chord.degree && triad.chord.rootPitchClass == e.chord.rootPitchClass
                && triad.chord.quality == e.chord.quality;
        });
        if (expected == choices.end())
            return "A chord does not match its diatonic specification.";
        std::array<int, notesPerChord> actualPitches {}, expectedPitches {};
        for (std::size_t i = 0; i < notesPerChord; ++i)
        {
            if (e.notes[i] < 0 || e.notes[i] > 127 || (i != 0 && e.notes[i] <= e.notes[i - 1]))
                return "Chord notes must be ordered, unique MIDI pitches.";
            actualPitches[i] = e.notes[i] % 12;
            expectedPitches[i] = expected->notes[i] % 12;
        }
        std::sort (actualPitches.begin(), actualPitches.end());
        std::sort (expectedPitches.begin(), expectedPitches.end());
        if (actualPitches != expectedPitches) return "Chord notes do not match the chord quality.";
        if (e.notes[0] % 12 != expected->notes[static_cast<std::size_t> (e.chord.inversion)] % 12)
            return "Chord bass does not match its inversion.";
        cursor += e.slotTicks;
    }
    return cursor == d.totalTicks ? std::string {} : "The pattern has an incomplete final bar.";
}

std::string progressionSummary (const ProgressionDocument& document)
{
    std::string summary;
    for (const auto& event : document.chords)
    {
        if (!summary.empty()) summary += "   |   ";
        summary += chordName (event.chord);
    }
    return summary;
}
}
