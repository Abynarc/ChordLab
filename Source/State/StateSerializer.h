#pragma once
#include "Core/Progression.h"
#include <optional>

namespace chordlab
{
constexpr std::size_t maxStateBytes = 65536;
struct StateDecodeResult
{
    std::optional<ProgressionDocument> document;
    std::string error;
    bool legacyReset = false;
};
std::vector<std::uint8_t> encodeState (const ProgressionDocument&);
StateDecodeResult decodeState (const void*, std::size_t);
}
