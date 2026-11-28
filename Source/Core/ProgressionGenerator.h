#pragma once
#include "Progression.h"
#include <optional>

namespace chordlab
{
struct GenerationResult
{
    std::optional<ProgressionDocument> document;
    std::string error;
    bool rhythmNormalised = false;
    explicit operator bool() const noexcept { return document.has_value(); }
};
GenerationResult generateProgression (const GenerationSettings&, std::uint64_t revision,
                                      const ProgressionDocument* previous = nullptr);
}
