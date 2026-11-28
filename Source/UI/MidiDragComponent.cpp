#include "MidiDragComponent.h"

MidiDragComponent::MidiDragComponent (chordlab::MidiDragFileCache& c,
                                     std::function<chordlab::ProgressionDocument()> d)
    : TextButton ("PREPARING MIDI..."), cache (c), document (std::move (d))
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff32464c));
}
void MidiDragComponent::refresh (const chordlab::ProgressionDocument& d)
{
    cache.request (d);
    if (active) { setButtonText ("DRAG IN PROGRESS"); return; }
    setButtonText (cache.isReady (d.revision) ? "DRAG MIDI TO LOGIC"
                  : (cache.error (d.revision).isEmpty() ? "PREPARING MIDI..." : "MIDI PREPARATION FAILED"));
}
void MidiDragComponent::mouseDown (const juce::MouseEvent& event)
{
    TextButton::mouseDown (event);
    if (!active) started = false;
    refresh (document());
}
void MidiDragComponent::mouseDrag (const juce::MouseEvent& event)
{
    if (active || started || event.getDistanceFromDragStart() < 6) return;
    const auto d = document();
    auto file = cache.lease (d.revision);
    if (!file) { refresh (d); return; }
    const auto safe = juce::Component::SafePointer<MidiDragComponent> (this);
    active = true; started = true; setButtonText ("DRAG IN PROGRESS");
    const bool accepted = juce::DragAndDropContainer::performExternalDragDropOfFiles (
        {file->file.getFullPathName()}, false, this, [safe, file]
        {
            // The lease outlives the editor if it is closed during the native drag.
            // Completion is not proof of an accepted drop or a created Logic region.
            if (safe != nullptr) { safe->active = false; safe->refresh (safe->document()); }
        });
    if (!accepted) { active = false; setButtonText ("DRAG COULD NOT START - TRY AGAIN"); }
}
