#pragma once
#include "Progression.h"
#include <optional>

namespace chordlab
{
struct Triad
{
    ChordSpec chord;
    std::array<int, notesPerChord> notes {};
};
std::optional<Triad> makeDiatonicTriad (int key, Scale, int degree, int octaveBase = 48);
const char* scaleName (Scale);
int scaleMask (const GenerationSettings&);
std::vector<Triad> availableTriads (const GenerationSettings&);
std::string chordName (const ChordSpec&);
}
