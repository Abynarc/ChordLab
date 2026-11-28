#pragma once
#include "ProgressionGenerator.h"
#include "Playback/SnapshotExchange.h"
#include <mutex>

namespace chordlab
{
struct GenerationFeedback
{
    bool success = false;
    std::string message;
    bool rhythmNormalised = false;
    std::uint64_t revision = 0;
};
class ProgressionStore
{
public:
    ProgressionStore();
    GenerationFeedback generate (const GenerationSettings&, bool avoidRepeat = false);
    bool editChord (std::uint64_t revision, std::size_t index, std::optional<ChordEvent> replacement);
    bool moveHistory (bool redo);
    bool canMoveHistory (bool redo) const;
    bool setDraftSettings (const GenerationSettings&);
    bool setVelocity (int);
    bool setPreviewEnabled (bool);
    GenerationFeedback restore (ProgressionDocument);
    ProgressionDocument documentCopy() const;
    GenerationSettings draftSettings() const;
    std::uint64_t appliedRevision() const noexcept { return exchange.appliedRevision(); }

    // Audio consumer only. No document mutex, allocations or reference counting.
    bool acquireLatestPlayback() noexcept { return exchange.acquireLatest(); }
    const PlaybackSnapshot& playback() const noexcept { return exchange.current(); }

private:
    mutable std::mutex documentMutex; // Never acquired by processBlock.
    ProgressionDocument document;
    SnapshotExchange exchange;
    std::vector<ProgressionDocument> undoHistory, redoHistory;
    bool publish (ProgressionDocument);
    bool commitEdit (ProgressionDocument);
};
}
