#include "TransportScheduler.h"
#include <algorithm>
#include <cmath>

namespace chordlab
{
namespace
{
constexpr double epsilon = 1.0e-7;
double positiveModulo (double value, double length) noexcept
{
    const auto remainder = std::fmod (value, length);
    return remainder < 0.0 ? remainder + length : remainder;
}
}
bool TransportScheduler::note (MidiBlock& out, int sample, std::uint8_t pitch, std::uint8_t velocity) noexcept
{
    if ((velocity == 0 && active[pitch] == 0) || (velocity != 0 && active[pitch] != 0)) return true;
    if (out.count >= MidiBlock::capacity - 128) { out.overflow = true; return false; }
    out.notes[out.count++] = { sample, pitch, velocity, 1 };
    active[pitch] = velocity;
    return true;
}
void TransportScheduler::flush (MidiBlock& out, int sample) noexcept
{
    for (std::size_t pitch = 0; pitch < active.size(); ++pitch)
        if (active[pitch] != 0)
        {
            if (out.count < out.notes.size())
                out.notes[out.count++] = { sample, static_cast<std::uint8_t> (pitch), 0, 1 };
            active[pitch] = 0;
        }
}
void TransportScheduler::chase (const PlaybackSnapshot& s, double tick, MidiBlock& out, int sample) noexcept
{
    const auto phase = positiveModulo (tick, static_cast<double> (s.totalTicks));
    std::array<std::uint8_t, 128> sounding {};
    for (std::size_t i = 0; i < s.eventCount; ++i)
    {
        const auto& e = s.events[i];
        if (static_cast<double> (e.tick) > phase + epsilon) break;
        sounding[e.note] = e.velocity;
    }
    for (std::size_t pitch = 0; pitch < sounding.size(); ++pitch)
        if (sounding[pitch] != 0 && !note (out, sample, static_cast<std::uint8_t> (pitch), sounding[pitch])) return;
}
bool TransportScheduler::render (const PlaybackSnapshot& s, double tick, double endTick,
                                 double ticksPerSample, int offset, int samples,
                                 bool skipStart, MidiBlock& out) noexcept
{
    const auto length = static_cast<double> (s.totalTicks);
    const auto firstCycle = std::floor (tick / length) - 1.0;
    const auto lastCycle = std::floor (endTick / length);
    // Extreme host blocks/tempos are bounded; reserve space to silence every active note.
    if (lastCycle - firstCycle > 256.0) { out.overflow = true; return false; }
    for (auto cycle = firstCycle; cycle <= lastCycle; cycle += 1.0)
        for (std::size_t i = 0; i < s.eventCount; ++i)
        {
            const auto& e = s.events[i];
            const double when = cycle * length + static_cast<double> (e.tick);
            if (when < tick - epsilon || when >= endTick - epsilon
                || (skipStart && when <= tick + epsilon)) continue;
            const auto sample = offset + static_cast<int> (std::clamp (
                std::floor ((when - tick) / ticksPerSample + 1.0e-7), 0.0, static_cast<double> (samples - 1)));
            if (!note (out, sample, e.note, e.velocity)) return false;
        }
    return true;
}
void TransportScheduler::process (const PlaybackSnapshot& s, const TransportPosition& p,
                                 int samples, MidiBlock& out) noexcept
{
    out.clear();
    if (samples <= 0) return;
    const bool sane = p.valid && p.playing && std::isfinite (p.ppq) && std::abs (p.ppq) < 1.0e12
        && std::isfinite (p.bpm) && p.bpm > 0.0 && p.bpm <= 10000.0
        && std::isfinite (p.sampleRate) && p.sampleRate >= 1.0
        && s.totalTicks > 0 && s.eventCount <= maxPlaybackEvents;
    if (!s.previewEnabled || !sane)
    {
        flush (out, 0);
        running = false;
        resetPending = false;
        revision = s.revision;
        return;
    }
    const double beatsPerSample = p.bpm / (60.0 * p.sampleRate);
    const double ticksPerSample = beatsPerSample * ticksPerQuarter;
    if (!std::isfinite (ticksPerSample) || ticksPerSample <= 0.0)
    {
        flush (out, 0); running = false; return;
    }
    const bool loop = p.looping && std::isfinite (p.loopStart) && std::isfinite (p.loopEnd)
        && std::abs (p.loopStart) < 1.0e12 && std::abs (p.loopEnd) < 1.0e12
        && p.loopEnd - p.loopStart >= 1.0e-6;
    const bool discontinuity = running && std::abs (p.ppq - expectedPpq) > std::max (1.0e-7, beatsPerSample * 2.0);
    const bool loopChanged = loop != previousLooping
        || (loop && (p.loopStart != previousLoopStart || p.loopEnd != previousLoopEnd));
    bool resync = !running || resetPending || discontinuity || loopChanged || revision != s.revision;
    if (resync)
    {
        flush (out, 0);
        if (!running || resetPending || discontinuity || loopChanged)
        {
            const bool hostBar = p.barStart && std::isfinite (*p.barStart)
                && *p.barStart <= p.ppq + 1.0e-7 && p.ppq - *p.barStart <= 64.0;
            anchor = loop ? p.loopStart : (hostBar ? *p.barStart : std::floor (p.ppq / 4.0) * 4.0);
        }
    }
    revision = s.revision;
    resetPending = false;
    previousLooping = loop;
    previousLoopStart = p.loopStart; previousLoopEnd = p.loopEnd;
    int offset = 0, segments = 0;
    bool wrappedAtEnd = false;
    double ppq = p.ppq;
    while (offset < samples)
    {
        if (++segments > 64) { out.overflow = true; break; }
        int length = samples - offset;
        bool wraps = false;
        if (loop && ppq >= p.loopStart - epsilon && ppq < p.loopEnd)
        {
            const auto untilWrap = std::ceil ((p.loopEnd - ppq) / beatsPerSample - 1.0e-7);
            if (untilWrap <= length)
            {
                length = std::max (1, static_cast<int> (std::min (untilWrap, static_cast<double> (length))));
                wraps = true;
            }
        }
        const double tick = (ppq - anchor) * ticksPerQuarter;
        const double endPpq = ppq + beatsPerSample * length;
        const double endTick = ((wraps ? std::min (endPpq, p.loopEnd) : endPpq) - anchor) * ticksPerQuarter;
        if (resync) chase (s, tick, out, offset);
        if (out.overflow || !render (s, tick, endTick, ticksPerSample, offset, length, resync, out)) break;
        // Sample the last rendered position before any host-cycle wrap.
        const auto lastTick = std::min (tick + ticksPerSample * (length - 1), endTick);
        out.previewTick = static_cast<Tick> (positiveModulo (lastTick, static_cast<double> (s.totalTicks)));
        offset += length;
        ppq = endPpq;
        resync = false;
        if (wraps)
        {
            ppq = p.loopStart + positiveModulo (ppq - p.loopEnd, p.loopEnd - p.loopStart);
            if (offset < samples) { flush (out, offset); resync = true; }
            else { wrappedAtEnd = true; }
        }
    }
    if (out.overflow) { flush (out, samples - 1); running = false; out.previewTick = -1; }
    else running = offset == samples && !resync;
    expectedPpq = ppq;
    if (wrappedAtEnd) resetPending = true;
}
}
