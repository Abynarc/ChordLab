#pragma once
#include <cstdint>
#include <string>

namespace chordlab
{
enum class Scale { major, naturalMinor, dorian, phrygian, lydian, mixolydian, locrian,
    majorPentatonic, minorPentatonic, harmonicMinor, melodicMinor,
    blues, majorBlues, wholeTone, diminished, halfWhole, chromatic,
    harmonicMode2, harmonicMode3, harmonicMode4, harmonicMode5, harmonicMode6, harmonicMode7,
    melodicMode2, melodicMode3, melodicMode4, melodicMode5, melodicMode6, melodicMode7, custom };
enum class GenerationMode { intelligent, random, hybrid };
enum class ChordQuality { major, minor, diminished, augmented };

struct GenerationSettings
{
    int key = 0;
    Scale scale = Scale::major;
    int bars = 4;
    GenerationMode mode = GenerationMode::intelligent;
    std::string rhythm = "4";
    std::uint64_t seed = 1;
    int gatePermille = 920;
    int velocity = 120;
    int customMask = 2741; // C major intervals relative to the tonic.
    int registerShift = 0; // 0..2: low, middle, high.
};

inline bool operator== (const GenerationSettings& a, const GenerationSettings& b)
{
    return a.key == b.key && a.scale == b.scale && a.bars == b.bars
        && a.mode == b.mode && a.rhythm == b.rhythm && a.seed == b.seed
        && a.gatePermille == b.gatePermille && a.velocity == b.velocity
        && a.customMask == b.customMask && a.registerShift == b.registerShift;
}
inline bool operator!= (const GenerationSettings& a, const GenerationSettings& b) { return !(a == b); }

// Empty means valid. Checks structure; RhythmParser checks the complete rhythm.
std::string validateSettings (const GenerationSettings&);
}
