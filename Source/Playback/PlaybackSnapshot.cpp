#include "PlaybackSnapshot.h"
#include <algorithm>

namespace chordlab
{
std::optional<PlaybackSnapshot> makePlaybackSnapshot (const ProgressionDocument& document)
{
    if (!validateDocument (document).empty()) return std::nullopt;
    PlaybackSnapshot snapshot;
    snapshot.revision = document.revision;
    snapshot.previewEnabled = document.previewEnabled;
    snapshot.totalTicks = document.totalTicks;
    for (const auto& chord : document.chords)
        for (int note : chord.notes)
        {
            snapshot.events[snapshot.eventCount++] = { chord.startTick, static_cast<std::uint8_t> (note),
                                                       static_cast<std::uint8_t> (chord.velocity), 1 };
            snapshot.events[snapshot.eventCount++] = { chord.startTick + chord.soundingTicks,
                                                       static_cast<std::uint8_t> (note), 0, 1 };
        }
    std::sort (snapshot.events.begin(), snapshot.events.begin() + static_cast<std::ptrdiff_t> (snapshot.eventCount),
               [] (const auto& a, const auto& b)
               {
                   if (a.tick != b.tick) return a.tick < b.tick;
                   if ((a.velocity == 0) != (b.velocity == 0)) return a.velocity == 0;
                   return a.note < b.note;
               });
    return snapshot;
}
}
