#pragma once
#include "GenerationSettings.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace chordlab
{
using Tick = std::int64_t;
constexpr Tick ticksPerQuarter = 960;
constexpr Tick ticksPerBar = 4 * ticksPerQuarter;
constexpr std::size_t maxChordEvents = 128;
constexpr std::size_t notesPerChord = 3;
constexpr std::size_t maxRhythmCharacters = 256;
constexpr int documentFormatVersion = 2;

struct ChordSpec
{
    int degree = 0; // zero-based diatonic degree
    int rootPitchClass = 0;
    ChordQuality quality = ChordQuality::major;
    int inversion = 0;
};

struct ChordEvent
{
    Tick startTick = 0;
    Tick slotTicks = ticksPerBar;
    Tick soundingTicks = ticksPerBar * 920 / 1000;
    ChordSpec chord;
    std::array<int, notesPerChord> notes { 48, 52, 55 };
    int velocity = GenerationSettings{}.velocity;
    bool locked = false;
};

struct ProgressionDocument
{
    int formatVersion = documentFormatVersion;
    std::uint64_t revision = 0;
    bool previewEnabled = false;
    Tick totalTicks = 4 * ticksPerBar;
    GenerationSettings generatedSettings;
    GenerationSettings draftSettings; // May contain an invalid, un-applied rhythm.
    std::vector<ChordEvent> chords;
};

// Untrusted documents are checked off the audio thread before publication.
std::string validateDocument (const ProgressionDocument&);
std::string progressionSummary (const ProgressionDocument&);
}
