#pragma once
#include "Core/Progression.h"
#include <array>
#include <optional>
#include <type_traits>

namespace chordlab
{
constexpr std::size_t maxPlaybackEvents = maxChordEvents * notesPerChord * 2;
struct PlaybackEvent
{
    Tick tick = 0;
    std::uint8_t note = 0;
    std::uint8_t velocity = 0; // zero denotes Note Off
    std::uint8_t channel = 1;
};
struct PlaybackSnapshot
{
    std::uint64_t revision = 0;
    bool previewEnabled = false;
    Tick totalTicks = 0;
    std::size_t eventCount = 0;
    std::array<PlaybackEvent, maxPlaybackEvents> events {};
};
static_assert (std::is_trivially_copyable_v<PlaybackSnapshot>);
static_assert (std::is_trivially_destructible_v<PlaybackSnapshot>);
// Called by a non-audio producer; validates and sorts.
std::optional<PlaybackSnapshot> makePlaybackSnapshot (const ProgressionDocument&);
}
