#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Midi/MidiExporter.h"
#include "State/StateSerializer.h"
#include <algorithm>
#include <cstring>

ChordLabAudioProcessor::ChordLabAudioProcessor() : AudioProcessor (BusesProperties())
{
    generatedMidi.ensureSize (131072);
}
void ChordLabAudioProcessor::prepareToPlay (double, int)
{
    generatedMidi.ensureSize (131072);
    reset();
}
void ChordLabAudioProcessor::changedByUser()
{
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}
chordlab::GenerationFeedback ChordLabAudioProcessor::generateProgression (const chordlab::GenerationSettings& settings, bool avoidRepeat)
{
    auto result = store.generate (settings, avoidRepeat);
    if (result.success) setNotice ({});
    changedByUser(); // Invalid rhythm can still change the persisted draft.
    return result;
}
bool ChordLabAudioProcessor::editChord (std::uint64_t revision, std::size_t index,
                                       std::optional<chordlab::ChordEvent> replacement)
{
    if (!store.editChord (revision, index, std::move (replacement))) return false;
    changedByUser();
    return true;
}
bool ChordLabAudioProcessor::moveHistory (bool redo)
{
    if (!store.moveHistory (redo)) return false;
    changedByUser();
    return true;
}
bool ChordLabAudioProcessor::setDraftSettings (const chordlab::GenerationSettings& settings)
{
    if (!store.setDraftSettings (settings)) return false;
    changedByUser(); return true;
}
bool ChordLabAudioProcessor::setVelocity (int velocity)
{
    if (!store.setVelocity (velocity)) return false;
    changedByUser();
    return true;
}
bool ChordLabAudioProcessor::setPreviewEnabled (bool enabled)
{
    const bool result = store.setPreviewEnabled (enabled);
    if (result) changedByUser();
    return result;
}
juce::String ChordLabAudioProcessor::getProgressionSummary() const
{
    return juce::String::fromUTF8 (chordlab::progressionSummary (store.documentCopy()).c_str());
}
void ChordLabAudioProcessor::setNotice (juce::String value)
{
    const std::lock_guard<std::mutex> lock (noticeMutex); notice = std::move (value);
}
juce::String ChordLabAudioProcessor::stateNotice() const
{
    const std::lock_guard<std::mutex> lock (noticeMutex); return notice;
}
void ChordLabAudioProcessor::rememberInput (const juce::MidiBuffer& midi) noexcept
{
    for (const auto data : midi)
    {
        if (data.numBytes < 1 || data.data[0] >= 0xf0 || data.numBytes > 3) continue;
        const auto m = data.getMessage();
        const int channel = m.getChannel() - 1;
        if (channel < 0 || channel >= 16) continue;
        auto& owned = forwarded[static_cast<std::size_t> (channel)];
        if (m.isNoteOn())
        {
            auto& count = owned[static_cast<std::size_t> (m.getNoteNumber())];
            if (count != 65535) ++count;
        }
        else if (m.isNoteOff())
        {
            auto& count = owned[static_cast<std::size_t> (m.getNoteNumber())];
            if (count) --count;
        }
        else if (m.isController())
        {
            const auto number = m.getControllerNumber();
            if (number == 64) sustain[channel] = m.getControllerValue() >= 64;
            if (number == 120 || number == 123) owned.fill (0);
            if (number == 121) { sustain[channel] = false; pitchBent[channel] = false; }
        }
        else if (m.isPitchWheel()) pitchBent[channel] = m.getPitchWheelValue() != 8192;
    }
}
void ChordLabAudioProcessor::flushInput() noexcept
{
    for (std::size_t channel = 0; channel < forwarded.size(); ++channel)
    {
        const int ch = static_cast<int> (channel) + 1;
        bool any = false;
        for (std::size_t pitch = 0; pitch < forwarded[channel].size(); ++pitch)
            if (forwarded[channel][pitch])
            {
                generatedMidi.addEvent (juce::MidiMessage::noteOff (ch, static_cast<int> (pitch)), 0);
                forwarded[channel][pitch] = 0; any = true;
            }
        if (any) generatedMidi.addEvent (juce::MidiMessage::allNotesOff (ch), 0);
        if (sustain[channel]) generatedMidi.addEvent (juce::MidiMessage::controllerEvent (ch, 64, 0), 0);
        if (pitchBent[channel]) generatedMidi.addEvent (juce::MidiMessage::pitchWheel (ch, 8192), 0);
        sustain[channel] = pitchBent[channel] = false;
    }
}
void ChordLabAudioProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int samples = audio.getNumSamples();
    if (samples <= 0) return; // Do not consume pending state or lose deferred cleanup.
    store.acquireLatestPlayback();
    const auto& snapshot = store.playback();
    generatedMidi.clear();
    if (routingReset || snapshot.previewEnabled != previousPreview)
    {
        flushInput();
        scheduler.requestReset();
        routingReset = false;
    }
    chordlab::TransportPosition transport;
    transport.sampleRate = getSampleRate();
    if (auto* playhead = getPlayHead())
        if (const auto p = playhead->getPosition())
        {
            const auto ppq = p->getPpqPosition(), bpm = p->getBpm();
            transport.valid = ppq && bpm;
            transport.playing = p->getIsPlaying();
            if (ppq) transport.ppq = *ppq;
            if (bpm) transport.bpm = *bpm;
            if (const auto bar = p->getPpqPositionOfLastBarStart()) transport.barStart = *bar;
            transport.looping = p->getIsLooping();
            if (const auto loop = p->getLoopPoints())
            { transport.loopStart = loop->ppqStart; transport.loopEnd = loop->ppqEnd; }
            if (const auto signature = p->getTimeSignature())
                otherMeter.store (signature->numerator != 4 || signature->denominator != 4);
        }
    scheduler.process (snapshot, transport, samples, notes);
    // Share position and document revision in a single lock-free observation.
    static_assert (std::atomic<std::uint64_t>::is_always_lock_free);
    static_assert (8 * chordlab::ticksPerBar < 65535);
    const auto position = notes.previewTick >= 0 && snapshot.revision <= (UINT64_MAX >> 16)
        ? (snapshot.revision << 16) | static_cast<std::uint64_t> (notes.previewTick + 1) : 0;
    previewPosition.store (position, std::memory_order_relaxed);
    overflow.store (notes.overflow);
    for (std::size_t i = 0; i < notes.count; ++i)
    {
        const auto& e = notes.notes[i];
        generatedMidi.addEvent (e.velocity ? juce::MidiMessage::noteOn (e.channel, e.note, e.velocity)
                                         : juce::MidiMessage::noteOff (e.channel, e.note), e.sample);
    }
    if (!snapshot.previewEnabled)
    {
        rememberInput (midi);
        // Normal passthrough is zero-copy, including arbitrarily long SysEx.
        // On a cleanup transition rebuild in cleanup-before-input order.
        if (!generatedMidi.isEmpty())
        {
            generatedMidi.addEvents (midi, 0, samples, 0);
            midi.clear(); midi.addEvents (generatedMidi, 0, samples, 0);
        }
    }
    else
    {
        midi.clear(); midi.addEvents (generatedMidi, 0, samples, 0);
    }
    previousPreview = snapshot.previewEnabled;
}
bool ChordLabAudioProcessor::exportMidi (const juce::File& file) const
{
    return chordlab::exportMidi (store.documentCopy(), file).wasOk();
}
void ChordLabAudioProcessor::getStateInformation (juce::MemoryBlock& data)
{
    const auto bytes = chordlab::encodeState (store.documentCopy());
    data.setSize (bytes.size());
    if (!bytes.empty()) std::memcpy (data.getData(), bytes.data(), bytes.size());
}
void ChordLabAudioProcessor::setStateInformation (const void* data, int size)
{
    auto decoded = chordlab::decodeState (data, size > 0 ? static_cast<std::size_t> (size) : 0);
    if (!decoded.document) { setNotice (juce::String::fromUTF8 (decoded.error.c_str())); return; }
    auto restored = store.restore (std::move (*decoded.document));
    setNotice (juce::String::fromUTF8 ((restored.success ? decoded.error : restored.message).c_str()));
    // UI polls the document. No component access or re-generation from the host's thread.
}
juce::AudioProcessorEditor* ChordLabAudioProcessor::createEditor() { return new ChordLabAudioProcessorEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChordLabAudioProcessor(); }
