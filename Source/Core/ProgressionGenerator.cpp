#include "ProgressionGenerator.h"
#include "Harmony.h"
#include "RhythmParser.h"
#include "VoicingEngine.h"
#include <algorithm>
#include <random>

namespace chordlab
{
GenerationResult generateProgression (const GenerationSettings& settings, std::uint64_t revision,
                                      const ProgressionDocument* previous)
{
    GenerationResult result;
    result.error = validateSettings (settings);
    if (!result.error.empty()) return result;
    if (revision == 0) { result.error = "Document revision must not be zero."; return result; }
    auto rhythm = parseRhythm (settings.rhythm);
    if (!rhythm) { result.error = rhythm.error; return result; }
    result.rhythmNormalised = rhythm.normalised;
    ProgressionDocument document;
    document.revision = revision;
    document.generatedSettings = document.draftSettings = settings;
    document.totalTicks = settings.bars * ticksPerBar;
    document.chords.reserve (maxChordEvents);
    const auto choices = availableTriads (settings);
    if (choices.empty()) { result.error = "This scale has no supported triads."; return result; }
    const bool preserveLocks = previous && previous->generatedSettings.key == settings.key
        && previous->generatedSettings.scale == settings.scale
        && scaleMask (previous->generatedSettings) == scaleMask (settings);
    std::mt19937_64 random (settings.seed);
    const auto choose = [&random] (std::uint64_t bound)
    {
        const auto threshold = (std::uint64_t { 0 } - bound) % bound;
        auto value = random();
        while (value < threshold) value = random();
        return static_cast<int> (value % bound);
    };
    auto last = choices.end();
    Tick cursor = 0;
    std::size_t step = 0;
    while (cursor < document.totalTicks)
    {
        if (step == maxChordEvents) { result.error = "The rhythm exceeds the event limit."; return result; }
        const auto slot = std::min (rhythm.durations[step % rhythm.durations.size()], document.totalTicks - cursor);
        const bool beginning = step == 0;
        const bool ending = cursor + slot == document.totalTicks;
        auto selected = choices.begin() + choose (choices.size());
        if (settings.mode != GenerationMode::random)
        {
            // Give each possible chord a chance, with harmonic preferences
            // for the opening, interior and closing positions of the loop.
            const auto weight = [&] (auto choice)
            {
                if (choice == last && choices.size() > 1) return 0;
                const int degree = (choice->chord.rootPitchClass - settings.key + 12) % 12;
                const int tonic = beginning ? 12 : (ending ? 4 : 1);
                const int dominant = ending ? 8 : 2;
                const int colour = degree == 2 || degree == 3 || degree == 5
                                || degree == 8 || degree == 9 || degree == 10 ? 2 : 0;
                const int preference = degree == 0 ? tonic : (degree == 7 ? dominant : colour);
                const int stable = choice->chord.quality == ChordQuality::major
                                || choice->chord.quality == ChordQuality::minor ? 2 : 0;
                const int base = settings.mode == GenerationMode::hybrid ? 5 : 1;
                return base + preference + stable;
            };
            int total = 0;
            for (auto choice = choices.begin(); choice != choices.end(); ++choice) total += weight (choice);
            int roll = choose (static_cast<std::uint64_t> (total));
            for (auto choice = choices.begin(); choice != choices.end(); ++choice)
            {
                roll -= weight (choice);
                if (roll < 0) { selected = choice; break; }
            }
        }

        ChordEvent event;
        event.startTick = cursor;
        event.slotTicks = slot;
        event.soundingTicks = std::max<Tick> (1, (slot * settings.gatePermille + 500) / 1000);
        event.chord = selected->chord;
        event.notes = selected->notes;
        event.velocity = settings.velocity;
        if (preserveLocks)
        {
            const auto locked = std::find_if (previous->chords.begin(), previous->chords.end(), [&event, &settings] (const ChordEvent& old)
            {
                const int low = 36 + 12 * settings.registerShift;
                return old.locked && old.startTick == event.startTick && old.slotTicks == event.slotTicks
                    && old.notes.front() >= low && old.notes.back() <= low + 35;
            });
            if (locked != previous->chords.end()) event = *locked;
        }
        last = std::find_if (choices.begin(), choices.end(), [&event] (const Triad& triad)
        {
            return triad.chord.rootPitchClass == event.chord.rootPitchClass
                && triad.chord.quality == event.chord.quality;
        });
        document.chords.push_back (event);
        cursor += slot;
        ++step;
    }
    if (previous)
    {
        const auto locked = [] (const ChordEvent& event) { return event.locked; };
        if (std::count_if (previous->chords.begin(), previous->chords.end(), locked)
            != std::count_if (document.chords.begin(), document.chords.end(), locked))
        {
            result.error = "Unlock chords before changing their scale, slots or register.";
            return result;
        }
    }
    voiceProgression (document);
    if (auto error = validateDocument (document); !error.empty()) { result.error = error; return result; }
    result.document = std::move (document);
    return result;
}
}
