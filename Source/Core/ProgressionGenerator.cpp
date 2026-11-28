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
    constexpr int major[][8] = {{0,4,5,3,0,3,1,4}, {0,5,3,4,0,2,3,3}, {0,3,1,4,0,5,3,4}};
    constexpr int minor[][8] = {{0,5,2,6,0,3,5,6}, {0,3,5,4,0,5,3,4}, {0,2,6,5,0,6,3,5}};
    const bool standard = settings.scale == Scale::major || settings.scale == Scale::naturalMinor;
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
    const auto family = choose (3);
    const auto& degrees = settings.scale == Scale::major ? major[family] : minor[family];
    std::size_t last = choices.size();
    std::size_t repetitions = 0;
    Tick cursor = 0;
    std::size_t step = 0;
    while (cursor < document.totalTicks)
    {
        if (step == maxChordEvents) { result.error = "The rhythm exceeds the event limit."; return result; }
        const auto slot = std::min (rhythm.durations[step % rhythm.durations.size()], document.totalTicks - cursor);
        const bool end = cursor + slot == document.totalTicks || step % 8 == 7;
        const bool beginning = step % 8 == 0;
        std::size_t index = static_cast<std::size_t> (choose (choices.size()));
        if (settings.mode != GenerationMode::random)
        {
            if (beginning) index = 0;
            else if (standard) index = static_cast<std::size_t> (degrees[end ? 7 : step % 8]);
            else if (end)
            {
                const auto dominant = std::find_if (choices.begin(), choices.end(), [&settings] (const Triad& triad)
                {
                    return triad.chord.rootPitchClass == (settings.key + 7) % 12;
                });
                index = dominant == choices.end() ? 0 : static_cast<std::size_t> (dominant - choices.begin());
            }
            if (settings.mode == GenerationMode::hybrid && !beginning && !end && choose (4) == 0)
                index = static_cast<std::size_t> (choose (choices.size()));
            if (!beginning && index == last && repetitions >= 2 && choices.size() > 1)
                index = (index + 1 + static_cast<std::size_t> (choose (choices.size() - 1))) % choices.size();
        }
        repetitions = index == last ? repetitions + 1 : 1;
        last = index;

        ChordEvent event;
        event.startTick = cursor;
        event.slotTicks = slot;
        event.soundingTicks = std::max<Tick> (1, (slot * settings.gatePermille + 500) / 1000);
        event.chord = choices[index].chord;
        event.notes = choices[index].notes;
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
