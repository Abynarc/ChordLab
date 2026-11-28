#include "PluginEditor.h"
#include "Core/RhythmParser.h"
#include "Core/VoicingEngine.h"
#include "Midi/MidiExporter.h"
#include <algorithm>
#include <iterator>

ChordLabAudioProcessorEditor::ChordLabAudioProcessorEditor (ChordLabAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), drag (dragCache, [&p] { return p.getDocument(); })
{
    setSize (680, 562);
    title.setText ("CHORDLAB", juce::dontSendNotification);
    title.setFont (juce::Font (juce::FontOptions (29.0f, juce::Font::bold)));
    title.setColour (juce::Label::textColourId, juce::Colour (0xfff2f4f8));
    subtitle.setText ("HARMONY GENERATOR  /  MIDI EFFECT", juce::dontSendNotification);
    subtitle.setFont (juce::Font (juce::FontOptions (11.0f)));
    subtitle.setColour (juce::Label::textColourId, juce::Colour (0xff8f9bad));
    addAndMakeVisible (title); addAndMakeVisible (subtitle);
    const auto label = [this] (juce::Label& l, const char* text)
    {
        l.setText (text, juce::dontSendNotification);
        l.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        l.setColour (juce::Label::textColourId, juce::Colour (0xff9eacc0));
        addAndMakeVisible (l);
    };
    label (keyLabel, "KEY"); label (scaleLabel, "SCALE");
    label (modeLabel, "GENERATION"); label (lengthLabel, "LENGTH");
    label (rhythmLabel, "RHYTHM (BEATS, 4/4)");
    const char* keys[] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
    for (int i = 0; i < 12; ++i) keyBox.addItem (keys[i], i + 1);
    for (int i = 0; i <= static_cast<int> (chordlab::Scale::custom); ++i)
        scaleBox.addItem (chordlab::scaleName (static_cast<chordlab::Scale> (i)), i + 1);
    label (registerLabel, "REGISTER"); label (gateLabel, "GATE"); label (velocityLabel, "VELOCITY");
    label (scaleIntervalsLabel, "SEMITONES");
    label (sequenceLabel, "CHORDS");
    registerBox.setTitle ("Register");
    gate.setTitle ("Gate percentage");
    velocity.setTitle ("MIDI velocity");
    registerBox.addItemList ({"Low", "Middle", "High"}, 1);
    registerBox.onChange = [this] { draftChanged(); };
    addAndMakeVisible (registerBox);
    gate.setRange (0.1, 100.0, 0.1);
    gate.setTextValueSuffix ("%");
    velocity.setRange (1, 127, 1);
    velocity.setComponentID ("velocity");
    for (auto* slider : {&gate, &velocity})
    {
        slider->setSliderStyle (juce::Slider::LinearHorizontal);
        slider->setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 24);
        addAndMakeVisible (*slider);
    }
    gate.onValueChange = [this] { draftChanged(); };
    velocity.onValueChange = [this]
    {
        if (processor.setVelocity (juce::roundToInt (velocity.getValue())))
            feedback ("Velocity applied to the current sequence.");
        syncEditor();
    };
    for (int i = 0; i < 12; ++i)
    {
        auto& interval = intervals[static_cast<std::size_t> (i)];
        interval.setButtonText (juce::String (i));
        interval.setTitle ("Semitone " + juce::String (i) + " above tonic");
        interval.setEnabled (i != 0);
        interval.onClick = [this] { draftChanged(); };
        addChildComponent (interval);
    }
    modeBox.addItem ("Intelligent", 1); modeBox.addItem ("Random", 2); modeBox.addItem ("Hybrid", 3);
    lengthBox.addItem ("2 BARS", 2); lengthBox.addItem ("4 BARS", 4); lengthBox.addItem ("8 BARS", 8);
    for (auto* box : {&keyBox, &scaleBox, &modeBox, &lengthBox})
    { addAndMakeVisible (*box); box->onChange = [this] { draftChanged(); }; }
    keyBox.setComponentID ("key"); scaleBox.setComponentID ("scale");
    modeBox.setComponentID ("mode"); lengthBox.setComponentID ("length");
    keyBox.setTitle ("Tonic"); scaleBox.setTitle ("Scale");
    modeBox.setTitle ("Generation mode"); lengthBox.setTitle ("Pattern length");
    rhythmPresetBox.setTitle ("Rhythm preset");
    rhythmEditor.setComponentID ("rhythm");
    rhythmEditor.setTitle ("Rhythm in quarter-note beats, 4/4");
    rhythmEditor.setInputRestrictions (256, "0123456789.,; ");
    rhythmEditor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff171e2a));
    rhythmEditor.setColour (juce::TextEditor::textColourId, juce::Colour (0xfff2f4f8));
    rhythmEditor.setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff35445a));
    rhythmEditor.setFont (juce::Font (juce::FontOptions (15.0f)));
    rhythmEditor.onTextChange = [this] { rhythmPresetBox.setSelectedId (1, juce::dontSendNotification); draftChanged(); };
    addAndMakeVisible (rhythmEditor);
    rhythmPresetBox.addItem ("Custom", 1); rhythmPresetBox.addItem ("4", 2); rhythmPresetBox.addItem ("2,2", 3);
    rhythmPresetBox.addItem ("1,1,2", 4); rhythmPresetBox.addItem ("0.5,0.5,1", 5);
    rhythmPresetBox.setSelectedId (1, juce::dontSendNotification);
    rhythmPresetBox.onChange = [this]
    {
        const char* patterns[] = {"", "", "4", "2,2", "1,1,2", "0.5,0.5,1"};
        const int id = rhythmPresetBox.getSelectedId();
        if (id >= 2 && id <= 5) { rhythmEditor.setText (patterns[id], false); draftChanged(); }
    };
    addAndMakeVisible (rhythmPresetBox);
    generateButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff7258e8));
    exportButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff26364b));
    previewButton.setClickingTogglesState (true);
    previewButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff26364b));
    previewButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff7258e8));
    generateButton.setComponentID ("generate"); exportButton.setComponentID ("save");
    previewButton.setComponentID ("preview"); drag.setComponentID ("drag");
    generateButton.onClick = [this] { generate(); };
    exportButton.onClick = [this] { exportFile(); };
    previewButton.onClick = [this] { processor.setPreviewEnabled (previewButton.getToggleState()); syncEditor(); };
    for (auto* button : {&generateButton, &exportButton, &previewButton})
    { button->setColour (juce::TextButton::textColourOffId, juce::Colours::white); addAndMakeVisible (*button); }
    addAndMakeVisible (drag);
    chordViewport.setComponentID ("sequence");
    chordViewport.setTitle ("Chord timeline");
    chordViewport.setViewedComponent (&chordList, false);
    chordViewport.setScrollBarsShown (false, true);
    addAndMakeVisible (chordViewport);
    for (auto* button : {&undoButton, &redoButton})
    {
        const bool redo = button == &redoButton;
        button->onClick = [this, redo]
        {
            if (processor.moveHistory (redo)) feedback (redo ? "Change redone." : "Change undone.");
            syncEditor();
        };
        addAndMakeVisible (*button);
    }
    for (auto* l : {&hintLabel, &rhythmFeedback, &playbackStatus})
    {
        l->setFont (juce::Font (juce::FontOptions (11.0f)));
        l->setColour (juce::Label::textColourId, juce::Colour (0xff9eacc0)); addAndMakeVisible (*l);
    }
    juce::Component* focusOrder[] = {&keyBox, &scaleBox, &modeBox, &lengthBox, &rhythmEditor,
        &rhythmPresetBox, &registerBox, &gate, &velocity, &generateButton, &previewButton, &exportButton,
        &undoButton, &redoButton, &chordViewport};
    int focusIndex = 1;
    for (auto* component : focusOrder) component->setExplicitFocusOrder (focusIndex++);
    drag.setWantsKeyboardFocus (false); // Native file drag needs a pointer; Save MIDI is keyboard-accessible.
    rhythmFeedback.setComponentID ("feedback");
    hintLabel.setJustificationType (juce::Justification::centred);
    feedback ("Separate durations with commas. Example 0.5, 0.5, 1.");
    syncEditor();
    startTimer (1, 200);
    startTimer (2, 40);
}
ChordLabAudioProcessorEditor::~ChordLabAudioProcessorEditor() { stopTimer (1); stopTimer (2); fileChooser.reset(); }
void ChordLabAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0d121b));
    for (const auto r : {juce::Rectangle<float> (18, 76, 644, 188), juce::Rectangle<float> (18, 274, 644, 235)})
    {
        g.setColour (juce::Colour (0xff151e2b)); g.fillRoundedRectangle (r, 13);
        g.setColour (juce::Colour (0xff27354a)); g.drawRoundedRectangle (r, 13, 1);
    }
}
void ChordLabAudioProcessorEditor::resized()
{
    title.setBounds (24, 10, 240, 36); subtitle.setBounds (26, 47, 340, 19);
    keyLabel.setBounds (28, 82, 75, 18); scaleLabel.setBounds (115, 82, 176, 18);
    modeLabel.setBounds (320, 82, 130, 18); lengthLabel.setBounds (472, 82, 100, 18);
    keyBox.setBounds (28, 103, 78, 32); scaleBox.setBounds (115, 103, 195, 32);
    modeBox.setBounds (320, 103, 142, 32); lengthBox.setBounds (472, 103, 165, 32);
    rhythmLabel.setBounds (28, 145, 210, 18);
    rhythmEditor.setBounds (245, 140, 262, 30); rhythmPresetBox.setBounds (515, 140, 122, 30);
    registerLabel.setBounds (28, 177, 60, 24); registerBox.setBounds (94, 177, 85, 26);
    gateLabel.setBounds (195, 177, 40, 24); gate.setBounds (240, 177, 165, 26);
    velocityLabel.setBounds (421, 177, 62, 24); velocity.setBounds (485, 177, 152, 26);
    scaleIntervalsLabel.setBounds (28, 205, 80, 26);
    for (std::size_t i = 0; i < intervals.size(); ++i)
        intervals[i].setBounds (112 + static_cast<int> (i) * 44, 205, 44, 26);
    rhythmFeedback.setBounds (28, 233, 609, 25);
    sequenceLabel.setBounds (28, 281, 609, 19);
    chordViewport.setBounds (28, 306, 609, 81);
    undoButton.setBounds (28, 394, 80, 30); redoButton.setBounds (115, 394, 80, 30);
    generateButton.setBounds (207, 391, 210, 35); exportButton.setBounds (429, 391, 208, 35);
    previewButton.setBounds (28, 436, 180, 40); drag.setBounds (224, 436, 413, 40);
    playbackStatus.setBounds (28, 480, 609, 25); hintLabel.setBounds (24, 516, 632, 38);
}
chordlab::GenerationSettings ChordLabAudioProcessorEditor::settingsFromControls() const
{
    auto s = processor.getDraftSettings();
    s.key = keyBox.getSelectedId() - 1;
    s.scale = static_cast<chordlab::Scale> (scaleBox.getSelectedId() - 1);
    s.registerShift = registerBox.getSelectedId() - 1;
    s.gatePermille = juce::roundToInt (gate.getValue() * 10.0);
    s.velocity = juce::roundToInt (velocity.getValue());
    s.customMask = 1;
    for (std::size_t i = 1; i < intervals.size(); ++i)
        if (intervals[i].getToggleState()) s.customMask |= 1 << i;
    s.bars = lengthBox.getSelectedId(); s.mode = static_cast<chordlab::GenerationMode> (modeBox.getSelectedId() - 1);
    s.rhythm = rhythmEditor.getText().toStdString();
    return s;
}
void ChordLabAudioProcessorEditor::feedback (const juce::String& text, bool error)
{
    rhythmFeedback.setColour (juce::Label::textColourId, juce::Colour (error ? 0xffff9696 : 0xff9eacc0));
    rhythmFeedback.setText (text, juce::dontSendNotification);
}
void ChordLabAudioProcessorEditor::draftChanged()
{
    const auto s = settingsFromControls();
    processor.setDraftSettings (s);
    const auto parsed = chordlab::parseRhythm (s.rhythm);
    feedback (!parsed ? juce::String::fromUTF8 (parsed.error.c_str())
                       : (parsed.normalised ? "Will round to the 1/960-beat MIDI grid." : "Press Generate to apply these settings."), !parsed);
    syncEditor();
}
void ChordLabAudioProcessorEditor::generate()
{
    auto s = settingsFromControls();
    s.seed = static_cast<std::uint64_t> (juce::Random::getSystemRandom().nextInt64());
    const auto result = processor.generateProgression (s, true);
    feedback (result.message.empty() ? "Sequence generated." : juce::String::fromUTF8 (result.message.c_str()), !result.success);
    syncEditor();
}
void ChordLabAudioProcessorEditor::syncEditor()
{
    const auto d = processor.getDocument();
    const auto& s = d.draftSettings;
    keyBox.setSelectedId (s.key + 1, juce::dontSendNotification);
    scaleBox.setSelectedId (static_cast<int> (s.scale) + 1, juce::dontSendNotification);
    registerBox.setSelectedId (s.registerShift + 1, juce::dontSendNotification);
    if (!gate.isMouseButtonDown()) gate.setValue (s.gatePermille / 10.0, juce::dontSendNotification);
    if (!velocity.isMouseButtonDown()) velocity.setValue (s.velocity, juce::dontSendNotification);
    const bool custom = s.scale == chordlab::Scale::custom;
    scaleIntervalsLabel.setVisible (custom);
    for (std::size_t i = 0; i < intervals.size(); ++i)
    {
        intervals[i].setToggleState ((s.customMask & (1 << i)) != 0, juce::dontSendNotification);
        intervals[i].setVisible (custom);
    }
    undoButton.setEnabled (processor.canMoveHistory (false));
    redoButton.setEnabled (processor.canMoveHistory (true));
    modeBox.setSelectedId (static_cast<int> (s.mode) + 1, juce::dontSendNotification);
    lengthBox.setSelectedId (s.bars, juce::dontSendNotification);
    if (rhythmEditor.getText().toStdString() != s.rhythm) rhythmEditor.setText (juce::String::fromUTF8 (s.rhythm.c_str()), false);
    previewButton.setToggleState (d.previewEnabled, juce::dontSendNotification);
    previewButton.setButtonText (d.previewEnabled ? "PREVIEW ON" : "PREVIEW OFF");
    if (observedRevision != d.revision)
    {
        refreshChords (d);
        observedRevision = d.revision;
    }
    drag.refresh (d);
    const auto notice = processor.stateNotice();
    if (notice != observedNotice)
    { observedNotice = notice; if (notice.isNotEmpty()) feedback (notice, true); }
    auto draft = d.draftSettings;
    draft.seed = d.generatedSettings.seed;
    if (draft.scale != chordlab::Scale::custom) draft.customMask = d.generatedSettings.customMask;
    const bool modified = draft != d.generatedSettings;
    playbackStatus.setText (processor.midiOverflowed() ? "Preview paused. Stop and restart Logic playback."
        : (processor.meterDiffers() ? "The project meter differs; generated patterns remain in 4/4."
        : (modified ? "Settings changed. Press Generate to apply." : "")),
        juce::dontSendNotification);
    hintLabel.setText (d.previewEnabled ? "Play Logic to hear ChordLab. After dragging, turn Preview OFF to hear the MIDI region."
        : "Preview and play Logic to audition. Drag MIDI to an instrument track or use Save MIDI.",
        juce::dontSendNotification);
    updateHighlight();
}
void ChordLabAudioProcessorEditor::timerCallback (int timerId)
{
    if (timerId == 1) syncEditor();
    else updateHighlight();
}

void ChordLabAudioProcessorEditor::updateHighlight()
{
    const auto tick = processor.previewTick (observedRevision);
    int next = -1;
    if (tick >= 0)
    {
        const auto slot = std::upper_bound (chordRanges.begin(), chordRanges.end(), tick,
            [] (auto time, const auto& range) { return time < range.first; });
        if (slot != chordRanges.begin() && tick < std::prev (slot)->second)
            next = static_cast<int> (slot - chordRanges.begin()) - 1;
    }
    if (next == highlightedChord) return;
    if (highlightedChord >= 0)
        chordButtons[static_cast<std::size_t> (highlightedChord)]->setColour (
            juce::TextButton::buttonColourId, juce::Colour (0xff243247));
    if (next >= 0)
        chordButtons[static_cast<std::size_t> (next)]->setColour (
            juce::TextButton::buttonColourId, juce::Colour (0xff7258e8));
    highlightedChord = next;
}

namespace
{
juce::String noteNames (const std::array<int, chordlab::notesPerChord>& notes)
{
    juce::StringArray names;
    for (auto note : notes) names.add (juce::MidiMessage::getMidiNoteName (note, true, true, 3));
    return names.joinIntoString (" ");
}
}
void ChordLabAudioProcessorEditor::refreshChords (const chordlab::ProgressionDocument& d)
{
    const auto position = chordViewport.getViewPosition();
    highlightedChord = -1;
    chordRanges.clear();
    while (chordButtons.size() > d.chords.size()) chordButtons.pop_back();
    while (chordButtons.size() < d.chords.size())
    {
        const auto index = chordButtons.size();
        auto button = std::make_unique<TimelineChordButton> (chordViewport);
        button->onClick = [this, index] { showChordMenu (index, observedRevision); };
        chordList.addAndMakeVisible (*button);
        chordButtons.push_back (std::move (button));
    }
    const auto& settings = d.generatedSettings;
    const auto appliedTonic = keyBox.getItemText (settings.key);
    sequenceLabel.setText ("CHORDS   " + appliedTonic + " "
        + chordlab::scaleName (settings.scale) + "   •   " + juce::String (settings.bars) + " bars",
        juce::dontSendNotification);
    for (std::size_t i = 0; i < d.chords.size(); ++i)
    {
        const auto& event = d.chords[i];
        auto& button = *chordButtons[i];
        const auto name = juce::String (chordlab::chordName (event.chord));
        button.setButtonText (name + (event.locked ? " *" : ""));
        button.setTitle ("Chord " + juce::String (static_cast<int> (i + 1)) + ": " + name
            + (event.locked ? ", locked" : ""));
        button.setDescription (noteNames (event.notes) + ". Press to edit this chord.");
        button.setTooltip (noteNames (event.notes));
        button.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff243247));
        chordRanges.emplace_back (event.startTick, event.startTick + event.soundingTicks);
    }
    chordList.layout (d, chordViewport.getWidth(), chordButtons);
    chordViewport.setViewPosition (position);
}

void ChordLabAudioProcessorEditor::showChordMenu (std::size_t index, std::uint64_t revision)
{
    const auto d = processor.getDocument();
    if (d.revision != revision || index >= d.chords.size()) return;
    const auto& event = d.chords[index];
    juce::PopupMenu menu;
    menu.addSectionHeader (noteNames (event.notes) + " / "
        + juce::String (static_cast<double> (event.soundingTicks) / chordlab::ticksPerQuarter, 3) + " beats");
    menu.addItem (1, event.locked ? "Unlock chord" : "Lock chord");
    menu.addSeparator();
    std::vector<chordlab::ChordEvent> replacements;
    for (const auto& triad : chordlab::availableTriads (d.generatedSettings))
    {
        juce::PopupMenu voicings;
        for (const auto& voiced : chordlab::chordVoicings (triad, d.generatedSettings.registerShift))
        {
            auto replacement = event;
            replacement.chord = voiced.chord;
            replacement.notes = voiced.notes;
            replacements.push_back (replacement);
            const juce::String inversion = voiced.chord.inversion == 0 ? "Root" : juce::String (voiced.chord.inversion == 1 ? "1st inversion" : "2nd inversion");
            voicings.addItem (static_cast<int> (replacements.size()) + 1, noteNames (voiced.notes) + "  (" + inversion + ")",
                              true, voiced.notes == event.notes && voiced.chord.quality == event.chord.quality);
        }
        menu.addSubMenu (juce::String (chordlab::chordName (triad.chord)), voicings);
    }
    const auto safe = juce::Component::SafePointer<ChordLabAudioProcessorEditor> (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (chordButtons[index].get()),
        [safe, index, revision, replacements = std::move (replacements)] (int result)
        {
            if (safe == nullptr || result == 0) return;
            std::optional<chordlab::ChordEvent> replacement;
            if (result > 1) replacement = replacements[static_cast<std::size_t> (result - 2)];
            const bool changed = safe->processor.editChord (revision, index, replacement);
            safe->feedback (changed ? "Chord updated." : "The sequence changed. Reopen the chord menu.", !changed);
            safe->syncEditor();
        });
}

void ChordLabAudioProcessorEditor::exportFile()
{
    exportButton.setEnabled (false);
    const auto document = processor.getDocument();
    fileChooser = std::make_unique<juce::FileChooser> ("Save ChordLab MIDI",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("ChordLab.mid"), "*.mid");
    const auto safe = juce::Component::SafePointer<ChordLabAudioProcessorEditor> (this);
    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
        | juce::FileBrowserComponent::warnAboutOverwriting, [safe, document] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr) return;
        safe->exportButton.setEnabled (true);
        const auto chosen = chooser.getResult();
        if (chosen == juce::File {}) return;
        const auto destination = chosen.hasFileExtension ("mid") ? chosen : chosen.withFileExtension ("mid");
        if (destination != chosen && destination.exists())
        {
            safe->feedback ("That .mid file exists. Select its full filename to confirm replacement.", true);
            return;
        }
        const auto result = chordlab::exportMidi (document, destination);
        safe->feedback (result.wasOk() ? "MIDI saved." : result.getErrorMessage(), result.failed());
    });
}
