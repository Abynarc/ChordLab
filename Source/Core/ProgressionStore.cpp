#include "ProgressionStore.h"
#include <limits>
#include <algorithm>
#include <stdexcept>

namespace chordlab
{
ProgressionStore::ProgressionStore()
{
    const auto feedback = generate (GenerationSettings {});
    if (!feedback.success) throw std::logic_error (feedback.message);
    undoHistory.clear();
}
GenerationFeedback ProgressionStore::generate (const GenerationSettings& settings, bool avoidRepeat)
{
    // Serialises ALL publishers, including future state-restore calls from the host.
    const std::lock_guard<std::mutex> lock (documentMutex);
    if (document.revision == std::numeric_limits<std::uint64_t>::max())
        return { false, "Document revision limit reached.", false, document.revision };
    auto generated = generateProgression (settings, document.revision + 1, &document);
    if (avoidRepeat && generated && document.revision != 0)
    {
        auto adjusted = settings;
        const auto sameHarmony = [this] (const ProgressionDocument& next)
        {
            return next.chords.size() == document.chords.size()
                && std::equal (next.chords.begin(), next.chords.end(), document.chords.begin(),
                    [] (const ChordEvent& a, const ChordEvent& b)
                    { return a.chord.rootPitchClass == b.chord.rootPitchClass && a.chord.quality == b.chord.quality; });
        };
        for (int attempt = 0; attempt < 8 && sameHarmony (*generated.document); ++attempt)
        {
            ++adjusted.seed;
            generated = generateProgression (adjusted, document.revision + 1, &document);
            if (!generated) break;
        }
    }
    if (!generated)
    {
        if (validateSettings (settings).empty()) document.draftSettings = settings;
        return { false, generated.error, false, document.revision };
    }
    if (!commitEdit (std::move (*generated.document)))
        return { false, "Cannot prepare the MIDI snapshot.", false, document.revision };
    return { true, generated.rhythmNormalised ? "Rhythm rounded to the 1/960-beat MIDI grid." : "",
             generated.rhythmNormalised, document.revision };
}
bool ProgressionStore::setVelocity (int velocity)
{
    if (velocity < 1 || velocity > 127) return false;
    const std::lock_guard<std::mutex> lock (documentMutex);
    auto candidate = document;
    candidate.draftSettings.velocity = velocity;
    candidate.generatedSettings.velocity = velocity;
    for (auto& chord : candidate.chords)
        chord.velocity = velocity;
    return publish (std::move (candidate));
}
bool ProgressionStore::setDraftSettings (const GenerationSettings& settings)
{
    if (!validateSettings (settings).empty()) return false;
    const std::lock_guard<std::mutex> lock (documentMutex);
    document.draftSettings = settings;
    return true;
}
ProgressionDocument ProgressionStore::documentCopy() const
{
    const std::lock_guard<std::mutex> lock (documentMutex);
    return document;
}
GenerationSettings ProgressionStore::draftSettings() const
{
    const std::lock_guard<std::mutex> lock (documentMutex);
    return document.draftSettings;
}
}

namespace chordlab
{
bool ProgressionStore::setPreviewEnabled (bool enabled)
{
    const std::lock_guard<std::mutex> lock (documentMutex);
    if (document.previewEnabled == enabled) return true;
    if (document.revision == std::numeric_limits<std::uint64_t>::max()) return false;
    auto candidate = document;
    candidate.previewEnabled = enabled; candidate.revision += 1;
    const auto snapshot = makePlaybackSnapshot (candidate);
    if (!snapshot) return false;
    document = std::move (candidate); exchange.publish (*snapshot); return true;
}
GenerationFeedback ProgressionStore::restore (ProgressionDocument candidate)
{
    if (auto error = validateDocument (candidate); !error.empty()) return {false, error, false, 0};
    const std::lock_guard<std::mutex> lock (documentMutex);
    if (document.revision == std::numeric_limits<std::uint64_t>::max())
        return {false, "Document revision limit reached.", false, document.revision};
    candidate.revision = document.revision + 1;
    const auto snapshot = makePlaybackSnapshot (candidate);
    if (!snapshot) return {false, "Invalid playback data.", false, document.revision};
    document = std::move (candidate); exchange.publish (*snapshot);
    undoHistory.clear(); redoHistory.clear();
    return {true, {}, false, document.revision};
}
}

namespace chordlab
{
namespace
{
void pushHistory (std::vector<ProgressionDocument>& history, ProgressionDocument previous)
{
    if (history.size() == 32) history.erase (history.begin());
    history.push_back (std::move (previous));
}
}
bool ProgressionStore::publish (ProgressionDocument candidate)
{
    if (document.revision == std::numeric_limits<std::uint64_t>::max()) return false;
    candidate.revision = document.revision + 1;
    candidate.previewEnabled = document.previewEnabled;
    const auto snapshot = makePlaybackSnapshot (candidate);
    if (!snapshot) return false;
    document = std::move (candidate);
    exchange.publish (*snapshot);
    return true;
}
bool ProgressionStore::commitEdit (ProgressionDocument candidate)
{
    auto previous = document;
    if (!publish (std::move (candidate))) return false;
    if (previous.revision != 0) pushHistory (undoHistory, std::move (previous));
    redoHistory.clear();
    return true;
}
bool ProgressionStore::editChord (std::uint64_t revision, std::size_t index, std::optional<ChordEvent> replacement)
{
    const std::lock_guard<std::mutex> lock (documentMutex);
    if (revision != document.revision || index >= document.chords.size()) return false;
    auto candidate = document;
    auto& event = candidate.chords[index];
    if (replacement)
    {
        const int low = 36 + 12 * candidate.generatedSettings.registerShift;
        if (replacement->notes.front() < low || replacement->notes.back() > low + 35) return false;
        event.chord = replacement->chord;
        event.notes = replacement->notes;
    }
    else event.locked = !event.locked;
    return commitEdit (std::move (candidate));
}
bool ProgressionStore::moveHistory (bool redo)
{
    const std::lock_guard<std::mutex> lock (documentMutex);
    auto& source = redo ? redoHistory : undoHistory;
    auto& target = redo ? undoHistory : redoHistory;
    if (source.empty()) return false;
    auto previous = document;
    if (!publish (source.back())) return false;
    source.pop_back();
    pushHistory (target, std::move (previous));
    return true;
}
bool ProgressionStore::canMoveHistory (bool redo) const
{
    const std::lock_guard<std::mutex> lock (documentMutex);
    return !(redo ? redoHistory : undoHistory).empty();
}
}
