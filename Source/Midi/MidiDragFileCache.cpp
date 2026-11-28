#include "MidiDragFileCache.h"
#include <fcntl.h>
#include <filesystem>
#include <sys/file.h>
#include <unistd.h>

namespace chordlab
{
DragFile::DragFile (juce::File path, std::uint64_t rev) : file (std::move (path)), revision (rev)
{
    descriptor = ::open (file.getFullPathName().toRawUTF8(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (descriptor >= 0 && ::flock (descriptor, LOCK_SH | LOCK_NB) != 0)
    { ::close (descriptor); descriptor = -1; }
}
DragFile::~DragFile()
{
    if (descriptor >= 0) { ::flock (descriptor, LOCK_UN); ::close (descriptor); }
    // Logic can import after the native drag callback. Only files exposed to a drag
    // need the grace period; intermediate Generate revisions never leave the cache.
    if (!exposed.load (std::memory_order_relaxed)) file.deleteFile();
}
juce::File MidiDragFileCache::defaultRoot()
{
    return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ChordLab-MidiDrag-v1");
}
MidiDragFileCache::MidiDragFileCache (juce::File base)
    : root (std::move (base)), session (root.getChildFile (juce::Uuid().toString())), worker ([this] { run(); })
{}
MidiDragFileCache::~MidiDragFileCache()
{
    { const std::lock_guard<std::mutex> lock (mutex); stopping = true; }
    changed.notify_all();
    worker.join();
    ready.reset();
    session.deleteFile(); // rmdir removes only an empty session.
}
void MidiDragFileCache::request (const ProgressionDocument& document)
{
    { const std::lock_guard<std::mutex> lock (mutex);
      if (requested == document.revision) return;
      requested = document.revision; pending = document; failure.clear(); }
    changed.notify_all();
}
bool MidiDragFileCache::isReady (std::uint64_t revision) const
{
    const std::lock_guard<std::mutex> lock (mutex);
    return ready && requested == revision && ready->revision == revision;
}
DragFileLease MidiDragFileCache::lease (std::uint64_t revision) const
{
    const std::lock_guard<std::mutex> lock (mutex);
    if (!ready || requested != revision || ready->revision != revision) return nullptr;
    ready->retainForDrag();
    return ready;
}
juce::String MidiDragFileCache::error (std::uint64_t revision) const
{
    const std::lock_guard<std::mutex> lock (mutex);
    return requested == revision ? failure : juce::String {};
}
bool MidiDragFileCache::waitUntilReady (std::uint64_t revision, std::chrono::milliseconds timeout)
{
    std::unique_lock<std::mutex> lock (mutex);
    changed.wait_for (lock, timeout, [&] { return stopping || (requested == revision && ((ready && ready->revision == revision) || failure.isNotEmpty())); });
    return ready && requested == revision && ready->revision == revision;
}
void MidiDragFileCache::cleanStaleFiles (const juce::File& base)
{
    const auto cutoff = juce::Time::getCurrentTime() - juce::RelativeTime::hours (48);
    for (const auto& folder : base.findChildFiles (juce::File::findDirectories, false))
    {
        if (folder.isSymbolicLink()) continue;
        for (const auto& file : folder.findChildFiles (juce::File::findFiles, false, "ChordLab-*.mid"))
        {
            if (file.isSymbolicLink() || file.getLastModificationTime() >= cutoff) continue;
            const int fd = ::open (file.getFullPathName().toRawUTF8(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
            if (fd < 0) continue;
            if (::flock (fd, LOCK_EX | LOCK_NB) == 0) { file.deleteFile(); ::flock (fd, LOCK_UN); }
            ::close (fd);
        }
        if (folder.getLastModificationTime() < cutoff && folder.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0)
            folder.deleteFile();
    }
}
void MidiDragFileCache::run()
{
    cleanStaleFiles (root);
    auto lastSweep = std::chrono::steady_clock::now();
    for (;;)
    {
        ProgressionDocument document;
        { std::unique_lock<std::mutex> lock (mutex);
          changed.wait (lock, [&] { return stopping || pending.has_value(); });
          if (stopping) return;
          document = std::move (*pending); pending.reset(); }
        const auto now = std::chrono::steady_clock::now();
        if (now - lastSweep >= std::chrono::hours (1))
        {
            cleanStaleFiles (root);
            lastSweep = now;
        }
        std::error_code directoryError;
        std::filesystem::create_directories (session.getFullPathName().toRawUTF8(), directoryError);
        auto result = directoryError ? juce::Result::fail (juce::String::fromUTF8 (directoryError.message().c_str()))
                                     : juce::Result::ok();
        const auto path = session.getChildFile ("ChordLab-" + juce::Uuid().toString()
            + "-r" + juce::String (static_cast<juce::int64> (document.revision)) + ".mid");
        if (result.wasOk()) result = exportMidi (document, path);
        DragFileLease file;
        if (result.wasOk())
        {
            file = std::make_shared<DragFile> (path, document.revision);
            if (!file->locked()) { file.reset(); result = juce::Result::fail ("Could not retain the MIDI file."); }
        }
        { const std::lock_guard<std::mutex> lock (mutex);
          if (requested == document.revision && !stopping)
          { ready = std::move (file); failure = result.getErrorMessage(); } }
        changed.notify_all();
    }
}
}
