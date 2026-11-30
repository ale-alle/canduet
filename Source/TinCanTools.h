// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#pragma once

#include "TinCanDock.h"
#include "JuceHeader.h"
#include "TinCanIcons.h"
#include "TinCanInstruments.h"
#include "TinCanNotes.h"
#include "TinCanNoteShare.h"
#include "TinCanSummaries.h"

#include <functional>

class SonobusAudioProcessor;

// Tin Can teaching tools window (T-034 onwards): on-screen instrument showing the notes played
// on the MIDI input or with the mouse. A window of its own so the lesson controls stay visible.
// Nothing here runs on the audio thread: the processor copies MIDI into a lock-free queue and
// the instrument panel drains it on the message thread while the window is open.
namespace TinCan {

// colours shared by every instrument view
struct NoteColours
{
    static Colour midi()  { return Colour(0xff47b0f8); }  // from the MIDI input
    static Colour local() { return Colour(0xfff0a030); }  // played with the mouse
    static Colour remote() { return Colour(0xffff6b70); } // the other person's keys (T-074), the light string red
    static Colour score()  { return Colour(0xffb38cff); } // the score playing back (T-093), purple (owner 2026-11-28)

    // fill for a sounding note, or transparent if silent; sustained-only notes are paler
    static Colour forNote(const NoteState & state, int note);
};

// how notes are named in every view; transpose > 0 names notes at written pitch
struct NoteNaming
{
    bool allNames = false;
    bool useFlats = false;
    int middleCOctave = 4;
    int transpose = 0;

    String name(int concertNote) const { return String(noteName(concertNote + transpose, useFlats)); }
    String label(int concertNote) const { return String(noteLabel(concertNote + transpose, useFlats, middleCOctave)); }
};

// piano keyboard drawn from a NoteState; mouse clicks play into the given MidiKeyboardState
class KeyboardView : public MidiKeyboardComponent
{
public:
    KeyboardView(MidiKeyboardState & mouseState, const NoteState & notes);

    void setNaming(const NoteNaming & naming);
    // fit the range into the current width without scrolling
    void setRangeToFit(int lowNote, int highNote);
    void resized() override;

protected:
    void drawWhiteNote(int note, Graphics & g, juce::Rectangle<float> area, bool isDown, bool isOver,
                       Colour lineColour, Colour textColour) override;
    void drawBlackNote(int note, Graphics & g, juce::Rectangle<float> area, bool isDown, bool isOver,
                       Colour noteFillColour) override;
    String getWhiteNoteText(int note) override;

private:
    const NoteState & notes;
    NoteNaming naming;
    int fitLow = 48, fitHigh = 84;
};

// guitar/bass neck seen from the player, highest string at the top; any tuning or string count
class FretboardView : public Component
{
public:
    explicit FretboardView(const NoteState & notes);

    void setInstrument(const std::vector<int> & strings, int frets);
    void setNaming(const NoteNaming & naming);

    std::function<void(int note, bool on)> onMousePlay;  // concert pitch

    void paint(Graphics & g) override;
    void mouseDown(const MouseEvent & e) override;
    void mouseUp(const MouseEvent & e) override;

private:
    juce::Rectangle<float> neckArea() const;
    float fretX(int fret) const;           // x of the fret wire (0 = nut)
    float noteX(int fret) const;           // where a note on this fret is drawn
    float stringY(int string) const;
    int stringAt(float y) const;
    int fretAt(float x) const;

    const NoteState & notes;
    NoteNaming naming;
    std::vector<int> strings { 40, 45, 50, 55, 59, 64 };
    int frets = 22;
    int mouseNote = -1;
};

// how wide a piano's white key is for its height (a real key is about 23.5 by 150 mm)
constexpr float whiteKeyHeightPerWidth = 5.6f;

class InstrumentPanel : public Component, private MidiKeyboardState::Listener,
                        private ChangeListener, private NoteShare::Listener
{
public:
    InstrumentPanel(SonobusAudioProcessor & processor, std::function<AudioDeviceManager*()> getDeviceManager,
                    NoteShare & noteShare);
    ~InstrumentPanel() override;

    void resized() override;
    void paint(Graphics & g) override;

private:
    void notesArrived(const std::vector<NoteEvent> & events) override;
    void noteShareChanged() override;
    void updateShareControls();
    void handleNoteOn(MidiKeyboardState *, int channel, int note, float velocity) override;
    void handleNoteOff(MidiKeyboardState *, int channel, int note, float velocity) override;
    void changeListenerCallback(ChangeBroadcaster *) override;  // MIDI inputs turned on/off

    void playLocal(int note, bool on, int channel, float velocity);
    void notesChanged();
    void selectInstrument(int index);
    void selectRange(int presetIndex);
    void selectTuning(int index);
    void showTuningMenu();
    void showTransposeMenu();
    void applyCustomTuning();
    bool showTuningValidity();
    void updateRange();
    void updateNaming();
    void updateMidiStatus();
    void updateTuningCircle();
    bool isFretted() const;
    // the choices are kept for next time the window opens (instrument.json in the data folder)
    void loadSettings();
    void saveSettings() const;

    SonobusAudioProcessor & processor;
    std::function<AudioDeviceManager*()> getDeviceManager;
    NoteShare & noteShare;

    NoteState notes;
    MidiKeyboardState mouseState;
    KeyboardView keyboard;
    FretboardView fretboard;
    NoteNaming naming;

    // round icon menus, like the rest of the app (T-080 follow-up, owner 2026-11-17)
    IconPicker instrumentPicker;          // piano, guitar, 4- and 5-string bass
    IconPicker rangePicker;               // 25 .. 88 keys
    IconCircle octaveDown, octaveUp;
    IconCircle tuningCircle;              // a menu of tunings, and Custom
    TextEditor tuningEditor;              // only while the tuning is Custom
    IconCircle namesCircle, flatsCircle, middleCCircle, transposeCircle;
    IconCircle shareCircle, showCircle, midiCircle;
    Label midiStatus;
    Label lastNoteLabel;
    Label chordLabel;   // the chord of the held keys, and the other person's when they share
    juce::Rectangle<int> legendArea;

    int instrumentIndex = 0;
    int rangeIndex = 3;                   // 61 keys
    int tuningIndex = 0;                  // -1: custom
    int transposeIndex = 0;
    int lowNote = 36;                     // C2
    int numKeys = 61;
    int lastNote = -1;  // most recent note-on, concert pitch
    bool loading = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InstrumentPanel)
};

// The teaching tools as one component: tabs for the tuner, metronome, instrument and summaries.
// It lives in its own window (ToolsWindow) outside a lesson, and docks under the people in a lesson
// (T-070, the lesson page leaves a gap for it). openWorkspace empty: no Workspace tab (the lesson bar
// has its own Board button).
class ToolsPanel : public Component, public ComfortableSize
{
public:
    // which tools it holds: all of them (outside a lesson), or in a lesson (owner 2026-11-25) the
    // instruments (keyboard, fretboards, and Summaries for now), the metronome alone, or the tuner alone
    enum class Set { all, instruments, metronome, tuner };

    ToolsPanel(SonobusAudioProcessor & processor, std::function<AudioDeviceManager*()> getDeviceManager,
               NoteShare & noteShare, std::function<void()> openWorkspace, SummaryHooks summaryHooks, Set set = Set::all);
    ~ToolsPanel() override;

    void resized() override;
    void paint(Graphics & g) override;

    // T-099: the size its tools fit at without anything overlapping; less room scales it down
    juce::Point<int> getComfortableSize() const override;

    void showSummary(const File & summaryFile);
    void refreshSummaries();

private:
    // the panels share one icon bar (T-089): the picker at its left chooses which one shows
    void showTool(int index);

    IconPicker toolPicker;
    OwnedArray<Component> panels;
    SummariesPanel * summaries = nullptr;
    int summariesIndex = 0;
    bool single = false;   // one tool: no picker
    Set which = Set::all;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToolsPanel)
};

class ToolsWindow : public DocumentWindow
{
public:
    ToolsWindow(SonobusAudioProcessor & processor, std::function<AudioDeviceManager*()> getDeviceManager,
                NoteShare & noteShare, std::function<void()> openWorkspace, SummaryHooks summaryHooks,
                std::function<void()> onClose);
    ~ToolsWindow() override;

    void closeButtonPressed() override;

    // bring the Summaries tab forward with this lesson summary selected (T-046)
    void showSummary(const File & summaryFile);
    // reload the Summaries tab, e.g. after a recording finished
    void refreshSummaries();

private:
    std::function<void()> onClose;
    ToolsPanel * panel = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToolsWindow)
};

}
