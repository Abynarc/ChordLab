#pragma once
#include "PlaybackSnapshot.h"
#include <array>
#include <optional>

namespace chordlab
{
struct TransportPosition
{
    bool playing = false;
    bool valid = false;
    double ppq = 0.0, bpm = 120.0, sampleRate = 48000.0;
    std::optional<double> barStart;
    bool looping = false;
    double loopStart = 0.0, loopEnd = 0.0;
};
struct TimedNote
{
    int sample = 0;
    std::uint8_t note = 0, velocity = 0, channel = 1;
};
struct MidiBlock
{
    static constexpr std::size_t capacity = 4096;
    std::array<TimedNote, capacity> notes {};
    std::size_t count = 0;
    bool overflow = false;
    Tick previewTick = -1;
    void clear() noexcept { count = 0; overflow = false; previewTick = -1; }
};
// Audio-thread owned. All storage is fixed; no locks, heap objects or strings.
class TransportScheduler
{
public:
    void process (const PlaybackSnapshot&, const TransportPosition&, int samples, MidiBlock&) noexcept;
    void requestReset() noexcept { resetPending = true; }
private:
    std::array<std::uint8_t, 128> active {};
    std::uint64_t revision = 0;
    bool running = false, resetPending = true, previousLooping = false;
    double anchor = 0.0, expectedPpq = 0.0, previousLoopStart = 0.0, previousLoopEnd = 0.0;
    void flush (MidiBlock&, int sample) noexcept;
    bool note (MidiBlock&, int sample, std::uint8_t pitch, std::uint8_t velocity) noexcept;
    void chase (const PlaybackSnapshot&, double tick, MidiBlock&, int sample) noexcept;
    bool render (const PlaybackSnapshot&, double tick, double endTick, double ticksPerSample,
                 int offset, int samples, bool skipStart, MidiBlock&) noexcept;
};
}
