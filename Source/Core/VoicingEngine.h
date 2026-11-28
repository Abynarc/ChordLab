#pragma once
#include "Harmony.h"

namespace chordlab
{
std::vector<Triad> chordVoicings (const Triad&, int registerShift);
void voiceProgression (ProgressionDocument&);
}
