#pragma once
#include "MidiExporter.h"
#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

namespace chordlab
{
struct DragFile
{
    const juce::File file;
    const std::uint64_t revision;
    DragFile (juce::File, std::uint64_t);
    ~DragFile();
    void retainForDrag() const noexcept { exposed.store (true, std::memory_order_relaxed); }
    bool locked() const noexcept { return descriptor >= 0; }
    DragFile (const DragFile&) = delete;
    DragFile& operator= (const DragFile&) = delete;
private:
    mutable std::atomic<bool> exposed {false};
    int descriptor = -1; // Cross-process shared advisory lock while a lease exists.
};
using DragFileLease = std::shared_ptr<const DragFile>;

class MidiDragFileCache
{
public:
    explicit MidiDragFileCache (juce::File root = defaultRoot());
    ~MidiDragFileCache();
    void request (const ProgressionDocument&);
    bool isReady (std::uint64_t) const;
    DragFileLease lease (std::uint64_t) const;
    juce::String error (std::uint64_t) const;
    bool waitUntilReady (std::uint64_t, std::chrono::milliseconds); // non-audio/tests only
    static juce::File defaultRoot();
    static void cleanStaleFiles (const juce::File&);
private:
    const juce::File root, session;
    mutable std::mutex mutex;
    std::condition_variable changed;
    std::optional<ProgressionDocument> pending;
    DragFileLease ready;
    std::uint64_t requested = 0;
    juce::String failure;
    bool stopping = false;
    std::thread worker;
    void run();
};
}
