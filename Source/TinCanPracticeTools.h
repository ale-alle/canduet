// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#pragma once

#include "JuceHeader.h"
#include "TinCanPitch.h"
#include "TinCanIcons.h"
#include "TinCanTuning.h"

class SonobusAudioProcessor;

// Tuner and metronome tabs of the teaching tools window (T-036).
// The metronome is SonoBus's own (same on/off, tempo, volume and "send" settings as the toolbar
// metronome), with beats per bar, subdivisions, count-in and a beat indicator added.
// The tuner listens to every local input (mixed) on its own thread while it is showing; it makes no
// sound and nothing it hears is sent anywhere.
namespace TinCan {

class BeatIndicator : public Component
{
public:
    // position and the count-in in quarter notes; a bar of beatsPerBar notes of 1/noteValue (T-103);
    // clicksPerQuarter: the click grid (1 quarters ... 4 sixteenths)
    void update(double quarterPosition, int beatsPerBar, int noteValue, int clicksPerQuarter, double countInRemaining, bool running);
    void paint(Graphics & g) override;

private:
    double position = 0.0;
    int beatsPerBar = 1, noteValue = 4, clicksPerQuarter = 1;
    bool countIn = false;
    bool running = false;
    int lastBeat = -1, lastSub = -1;   // repaint only when the lit beat or click changes
};

// T-103 (owner 2026-12-05): the tempo as a number you drag up or down (fine control: 1 bpm every
// 4 pixels, every 12 with Shift), the wheel or arrow keys, double-click to type it
class TempoBox : public Component, public SettableTooltipClient
{
public:
    std::function<int()> getTempo;
    std::function<void(int)> setTempo;

    void paint(Graphics & g) override;
    void mouseDown(const MouseEvent & e) override;
    void mouseDrag(const MouseEvent & e) override;
    void mouseUp(const MouseEvent & e) override;
    void mouseDoubleClick(const MouseEvent & e) override;
    void mouseWheelMove(const MouseEvent & e, const MouseWheelDetails & w) override;
    bool keyPressed(const KeyPress & k) override;
    void refresh() { repaint(); }

private:
    int dragStartTempo = 0;
    bool dragging = false;
    std::unique_ptr<TextEditor> editor;
};

class MetronomePanel : public Component, private Timer
{
public:
    explicit MetronomePanel(SonobusAudioProcessor & processor);
    ~MetronomePanel() override;

    void resized() override;
    void paint(Graphics & g) override;

private:
    void timerCallback() override;
    void setIntParam(const String & id, int value);
    int getIntParam(const String & id) const;
    int getNoteValue() const;
    void setNoteValue(int noteValue);
    void updateSubdivisions(int noteValue);
    void showCountInMenu();
    void tapTempo();

    void setTempo(int bpm);

    SonobusAudioProcessor & processor;

    // one bar (T-103): start, count-in, tempo, tap, time signature, clicks, volume, send
    IconCircle playCircle, countInCircle, slowerCircle, fasterCircle, tapCircle, volumeIcon, sendCircle;
    Label countInLabel;
    TempoBox tempoBox;
    ComboBox beatsBox, noteBox;   // "6" "/8": any combination (owner 2026-12-05)
    IconPicker subdivisionPicker;
    int shownNoteValue = 0;
    Slider volumeSlider { Slider::LinearHorizontal, Slider::NoTextBox };
    BeatIndicator indicator;

    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> enableAttachment, sendAttachment;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> volumeAttachment;

    Array<double> taps;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MetronomePanel)
};

// T-103 (owner 2026-12-05): a tuner that guides. The note, with coloured arrows to the instrument's
// nearest strings; a fine meter (cents) in the string's colour once you're within its semitone; and
// below, an analog scale that turns with the pitch, every string's note marked on it in its colour.
class TunerDisplay : public Component, public SettableTooltipClient
{
public:
    void setStrings(std::vector<int> strings, std::vector<int> numbers);
    void setResult(const PitchResult & result, double a4, bool useFlats);
    void animate();   // 30 times a second: the scale turns smoothly towards the pitch
    void paint(Graphics & g) override;

private:
    void paintArrow(Graphics & g, juce::Rectangle<float> r, int string, bool pointsLeft);
    String label(int note) const;

    PitchResult result;
    double target = 0.0;     // fractional MIDI note heard
    double shown = 0.0;      // where the scale is drawn (eases towards target)
    bool haveNote = false;
    uint32 lastPitchedMs = 0;
    bool useFlats = false;
    std::vector<int> strings, numbers;
};

// the strings and their notes, beside the tuner (a reminder, nothing to pick)
class StringChart : public Component
{
public:
    void setStrings(std::vector<int> strings, std::vector<int> numbers, bool useFlats);
    void setZone(int zone) { if (zone != current) { current = zone; repaint(); } }
    void paint(Graphics & g) override;

private:
    std::vector<int> strings, numbers;
    bool useFlats = false;
    int current = -1;
};

class TunerPanel : public Component, private Timer, private Thread
{
public:
    explicit TunerPanel(SonobusAudioProcessor & processor);
    ~TunerPanel() override;

    void resized() override;
    void paint(Graphics & g) override;
    void mouseDoubleClick(const MouseEvent & e) override;   // on the reference A: back to 440

private:
    void timerCallback() override;
    void run() override;  // analysis thread
    void startListening();
    void stopListening();
    void setInstrument(const String & id);
    void loadSettings();
    void saveSettings() const;

    void setReference(double hz);

    SonobusAudioProcessor & processor;

    // one bar of controls: the instrument, the reference A, sharps or flats. No input to choose: the
    // tuner hears every input at once (owner 2026-12-05)
    ComboBox instrumentBox;
    IconCircle refDown, refUp, flatsCircle;
    Label refLabel;
    double reference = 440.0;
    String instrumentId { "guitar" };
    TunerDisplay display;
    StringChart chart;

    // result handed from the analysis thread to the UI
    SpinLock resultLock;
    PitchResult latest;
    bool hasNew = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TunerPanel)
};

}
