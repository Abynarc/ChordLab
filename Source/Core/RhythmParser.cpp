#include "RhythmParser.h"
#include <cmath>

namespace chordlab
{
namespace
{
bool whitespace (char c) noexcept { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
bool punctuation (char c) noexcept { return c == ',' || c == ';'; }
bool separator (char c) noexcept { return whitespace (c) || punctuation (c); }
}

RhythmParseResult parseRhythm (std::string_view pattern)
{
    RhythmParseResult result;
    const auto fail = [&result] (std::string message)
    {
        result.durations.clear();
        result.error = std::move (message);
        return result;
    };
    if (pattern.size() > maxRhythmCharacters)
        return fail ("Rhythm is too long (maximum 256 characters).");
    std::size_t cursor = 0;
    while (cursor < pattern.size() && whitespace (pattern[cursor])) ++cursor;
    if (cursor == pattern.size())
        return fail ("Enter a rhythm, for example 4 or 1,1,2.");

    while (cursor < pattern.size())
    {
        const auto start = cursor;
        while (cursor < pattern.size() && !separator (pattern[cursor])) ++cursor;
        const auto token = pattern.substr (start, cursor - start);
        if (token.empty())
            return fail ("A rhythm value is missing between separators.");
        long double value = 0.0L;
        long double factor = 0.1L;
        bool decimal = false;
        std::size_t digitsBefore = 0, digitsAfter = 0;
        for (char c : token)
        {
            if (c == '.' && !decimal && digitsBefore != 0) { decimal = true; continue; }
            if (c < '0' || c > '9')
                return fail ("Use positive numbers with a decimal point, separated by commas.");
            if (decimal)
            {
                value += static_cast<int> (c - '0') * factor;
                factor *= 0.1L;
                ++digitsAfter;
            }
            else { value = value * 10.0L + static_cast<int> (c - '0'); ++digitsBefore; }
        }
        if (digitsBefore == 0 || (decimal && digitsAfter == 0))
            return fail ("Use complete decimals, for example 0.5 or 1.0.");
        if (!std::isfinite (value) || value < 0.25L || value > 16.0L)
            return fail ("Each duration must be between 0.25 and 16 beats.");
        const auto ticks = static_cast<Tick> (std::llround (value * ticksPerQuarter));
        result.normalised = result.normalised
            || std::abs (value - static_cast<long double> (ticks) / ticksPerQuarter) > 1.0e-12L;
        result.durations.push_back (ticks);
        if (result.durations.size() > maxChordEvents)
            return fail ("Too many rhythm values (maximum 128).");
        while (cursor < pattern.size() && whitespace (pattern[cursor])) ++cursor;
        if (cursor < pattern.size() && punctuation (pattern[cursor]))
        {
            ++cursor;
            while (cursor < pattern.size() && whitespace (pattern[cursor])) ++cursor;
            if (cursor == pattern.size() || punctuation (pattern[cursor]))
                return fail ("A rhythm value is missing between separators.");
        }
    }
    return result;
}
}
