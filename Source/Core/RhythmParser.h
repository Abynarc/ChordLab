#pragma once
#include "Progression.h"
#include <string_view>

namespace chordlab
{
struct RhythmParseResult
{
    std::vector<Tick> durations;
    std::string error;
    bool normalised = false;
    explicit operator bool() const noexcept { return error.empty() && !durations.empty(); }
};
// ASCII decimal point. Comma, semicolon or whitespace separate durations.
RhythmParseResult parseRhythm (std::string_view);
}
