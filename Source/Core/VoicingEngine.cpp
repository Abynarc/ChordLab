#include "VoicingEngine.h"
#include <algorithm>
#include <cstdlib>
#include <limits>

namespace chordlab
{
std::vector<Triad> chordVoicings (const Triad& root, int registerShift)
{
    const int low = 36 + 12 * registerShift;
    const int high = low + 35;
    std::vector<Triad> result;
    for (int inversion = 0; inversion < 3; ++inversion)
    {
        auto shape = root.notes;
        for (int i = 0; i < inversion; ++i) shape[i] += 12;
        std::sort (shape.begin(), shape.end());
        for (int octave = -3; octave <= 5; ++octave)
        {
            auto notes = shape;
            for (auto& note : notes) note += 12 * octave;
            if (notes.front() < low || notes.back() > high) continue;
            auto spec = root.chord;
            spec.inversion = inversion;
            result.push_back ({spec, notes});
        }
    }
    return result;
}

namespace
{
int movement (const Triad& a, const Triad& b)
{
    int cost = 0;
    for (std::size_t i = 0; i < notesPerChord; ++i)
    {
        const int jump = std::abs (a.notes[i] - b.notes[i]);
        cost += jump + 3 * std::max (0, jump - 7);
    }
    return cost;
}
}

void voiceProgression (ProgressionDocument& document)
{
    const auto count = document.chords.size();
    if (count == 0) return;
    const int reg = document.generatedSettings.registerShift;
    std::vector<std::vector<Triad>> choices;
    for (const auto& event : document.chords)
        choices.push_back (event.locked ? std::vector<Triad> {{event.chord, event.notes}}
                                       : chordVoicings ({event.chord, event.notes}, reg));

    constexpr int infinity = std::numeric_limits<int>::max() / 2;
    int bestCost = infinity;
    std::vector<std::size_t> bestPath (count);
    for (std::size_t first = 0; first < choices.front().size(); ++first)
    {
        std::vector<int> previous (choices.front().size(), infinity);
        previous[first] = std::abs (choices.front()[first].notes[1] - (53 + 12 * reg));
        std::vector<std::vector<std::size_t>> parents (count);
        for (std::size_t i = 1; i < count; ++i)
        {
            std::vector<int> current (choices[i].size(), infinity);
            parents[i].resize (current.size());
            for (std::size_t next = 0; next < current.size(); ++next)
                for (std::size_t prev = 0; prev < previous.size(); ++prev)
                {
                    const auto cost = previous[prev] + movement (choices[i - 1][prev], choices[i][next]);
                    if (cost < current[next])
                    {
                        current[next] = cost;
                        parents[i][next] = prev;
                    }
                }
            previous = std::move (current);
        }
        for (std::size_t last = 0; last < previous.size(); ++last)
        {
            const auto cost = previous[last] + movement (choices.back()[last], choices.front()[first]);
            if (cost >= bestCost) continue;
            bestCost = cost;
            bestPath.back() = last;
            for (std::size_t i = count - 1; i > 0; --i)
                bestPath[i - 1] = parents[i][bestPath[i]];
        }
    }
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto& voiced = choices[i][bestPath[i]];
        document.chords[i].chord = voiced.chord;
        document.chords[i].notes = voiced.notes;
    }
}
}
