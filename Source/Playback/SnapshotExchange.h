#pragma once
#include "PlaybackSnapshot.h"
#include <atomic>

namespace chordlab
{
// Three static slots: producer back, consumer front, atomic middle.
// One consumer; producers MUST be serialised by ProgressionStore's mutex.
// Additional publishes replace unconsumed intermediate revisions ("latest wins").
// current() remains valid until the consumer next calls acquireLatest().
// Slots are never deleted or dynamically allocated.
class SnapshotExchange
{
public:
    void publish (const PlaybackSnapshot& snapshot) noexcept
    {
        slots[producerIndex] = snapshot;
        const auto previous = middle.exchange (producerIndex | dirtyBit, std::memory_order_acq_rel);
        producerIndex = previous & indexMask;
    }
    bool acquireLatest() noexcept
    {
        if ((middle.load (std::memory_order_acquire) & dirtyBit) == 0) return false;
        const auto previous = middle.exchange (consumerIndex, std::memory_order_acq_rel);
        consumerIndex = previous & indexMask;
        applied.store (slots[consumerIndex].revision, std::memory_order_release);
        return true;
    }
    const PlaybackSnapshot& current() const noexcept { return slots[consumerIndex]; }
    std::uint64_t appliedRevision() const noexcept { return applied.load (std::memory_order_acquire); }

private:
    static constexpr unsigned dirtyBit = 4, indexMask = 3;
    static_assert (std::atomic<unsigned>::is_always_lock_free);
    static_assert (std::atomic<std::uint64_t>::is_always_lock_free);
    std::array<PlaybackSnapshot, 3> slots {};
    unsigned producerIndex = 0, consumerIndex = 1;
    std::atomic<unsigned> middle { 2 };
    std::atomic<std::uint64_t> applied { 0 };
};
}
