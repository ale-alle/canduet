// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#include "TinCanPracticeTools.h"
#include "TinCanTheme.h"
#include "TinCanNotes.h"
#include "SonobusPluginProcessor.h"
#include "TinCanPaths.h"
#include "TinCanBeatClock.h"

namespace TinCan {

static const Colour panelBackground(TinCanTheme::surface);
static const Colour accent(TinCanTheme::stringLight);
static const Colour accentBar(0xfff0a030);
static const Colour inTune(0xff5ccf72);

//==============================================================================

void BeatIndicator::update(double pos, int bpb, int note, int clicks, double countInRemaining, bool isRunning)
{
    position = pos;
    beatsPerBar = jmax(1, bpb);
    noteValue = (note == 8 || note == 16) ? note : 4;
    clicksPerQuarter = BeatClock::effectiveSubdivision(clicks, noteValue);
    const bool nowCountIn = countInRemaining > 0.0;
    // repaint when the lit beat or click moves, and a few times within a beat for the fade
    const double beatLen = 4.0 / noteValue, barLen = beatsPerBar * beatLen;
    const double inBar = std::fmod(jmax(0.0, position), barLen);
    const int beat = (int) std::floor(inBar / beatLen + 1e-9);
    const int sub = (int) std::floor(inBar * clicksPerQuarter + 1e-9);
    const bool changed = beat != lastBeat || sub != lastSub || nowCountIn != countIn || isRunning != running;
    lastBeat = beat; lastSub = sub;
    countIn = nowCountIn;
    running = isRunning;
    if (changed || running) repaint();
}

void BeatIndicator::paint(Graphics & g)
{
    auto r = getLocalBounds().toFloat();
    const double beatLen = 4.0 / noteValue, barLen = beatsPerBar * beatLen;
    const double inBar = std::fmod(jmax(0.0, position), barLen);
    const int inBarBeat = jlimit(0, beatsPerBar - 1, (int) std::floor(inBar / beatLen + 1e-9));
    const double frac = jlimit(0.0, 1.0, (inBar - inBarBeat * beatLen) / beatLen);

    const float gap = beatsPerBar > 12 ? 5.0f : 8.0f;
    float size = jmin(r.getHeight() * 0.62f, (r.getWidth() - gap * beatsPerBar) / beatsPerBar);
    size = jmax(8.0f, size);
    float total = beatsPerBar * size + (beatsPerBar - 1) * gap;
    float x = r.getCentreX() - total * 0.5f;
    float y = r.getY() + (r.getHeight() - size) * 0.5f - 10.0f;

    for (int b = 0; b < beatsPerBar; ++b) {
        auto circle = juce::Rectangle<float>(x + b * (size + gap), y, size, size);
        bool current = running && b == inBarBeat;
        Colour on = (b == 0 && beatsPerBar > 1) || countIn ? accentBar : accent;
        // the current beat lights up and fades over the beat
        float glow = current ? (float) jlimit(0.35, 1.0, 1.0 - frac * 0.65) : 0.0f;
        g.setColour(current ? on.withAlpha(glow) : TinCanTheme::line);
        g.fillEllipse(circle);
        g.setColour(current ? on : Colour(0x55ffffff));
        g.drawEllipse(circle, current ? 2.0f : 1.0f);
        g.setColour(current ? Colours::black : Colour(0x99ffffff));
        g.setFont(Font(jmin(22.0f, size * 0.45f), Font::bold));
        g.drawText(String(b + 1), circle, Justification::centred);
    }

    // the clicks inside the current beat, under it (only when a beat holds a whole number of them)
    const double perBeat = clicksPerQuarter * beatLen;
    const int clicksInBeat = (int) std::round(perBeat);
    if (clicksInBeat > 1 && std::abs(perBeat - clicksInBeat) < 1e-9) {
        const int subIndex = running ? jlimit(0, clicksInBeat - 1, (int) std::floor(frac * clicksInBeat + 1e-9)) : -1;
        const float w = jmin(14.0f, size / clicksInBeat);
        float sx = (running ? x + inBarBeat * (size + gap) + size * 0.5f : r.getCentreX()) - (clicksInBeat * w) * 0.5f;
        for (int s = 0; s < clicksInBeat; ++s) {
            g.setColour(s == subIndex ? (s == 0 ? accentBar : accent) : Colour(0xff3a4a75));
            g.fillRoundedRectangle(sx + s * w + 1.5f, y + size + 7.0f, w - 3.0f, 6.0f, 2.0f);
        }
    }

    if (countIn && running) {
        g.setColour(accentBar);
        g.setFont(Font(14.0f, Font::bold));
        g.drawText(TRANS("Count-in"), r.removeFromBottom(16.0f), Justification::centred);
    }
}

//==============================================================================

void TempoBox::paint(Graphics & g)
{
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(TinCanTheme::raised);
    g.fillRoundedRectangle(r, 8.0f);
    g.setColour(dragging || hasKeyboardFocus(false) ? TinCanTheme::stringLight : TinCanTheme::lineStrong);
    g.drawRoundedRectangle(r, 8.0f, 1.2f);
    // up and down marks: drag up or down
    g.setColour(TinCanTheme::subtle);
    auto marks = r.removeFromRight(14.0f);
    Path up, down;
    up.addTriangle(marks.getCentreX() - 4.0f, marks.getCentreY() - 3.0f, marks.getCentreX() + 4.0f, marks.getCentreY() - 3.0f, marks.getCentreX(), marks.getCentreY() - 8.0f);
    down.addTriangle(marks.getCentreX() - 4.0f, marks.getCentreY() + 3.0f, marks.getCentreX() + 4.0f, marks.getCentreY() + 3.0f, marks.getCentreX(), marks.getCentreY() + 8.0f);
    g.fillPath(up); g.fillPath(down);
    const int bpm = getTempo ? getTempo() : 0;
    g.setColour(TinCanTheme::text);
    g.setFont(Font(18.0f, Font::bold));
    auto num = r.withTrimmedLeft(4.0f);
    g.drawText(String(bpm), num.removeFromTop(num.getHeight() * 0.66f), Justification::centredBottom);
    g.setColour(TinCanTheme::subtle);
    g.setFont(Font(10.0f, Font::bold));
    g.drawText("BPM", num, Justification::centredTop);
}

void TempoBox::mouseDown(const MouseEvent &)
{
    dragStartTempo = getTempo ? getTempo() : 100;
    dragging = true;
    setMouseCursor(MouseCursor::UpDownResizeCursor);
    grabKeyboardFocus();
    repaint();
}

void TempoBox::mouseDrag(const MouseEvent & e)
{
    // up is faster; 4 px a beat per minute (12 with Shift for the finest steps)
    const int pxPerBpm = e.mods.isShiftDown() ? 12 : 4;
    const int bpm = dragStartTempo - e.getDistanceFromDragStartY() / pxPerBpm;
    if (setTempo && getTempo && bpm != getTempo()) setTempo(bpm);
    repaint();
}

void TempoBox::mouseUp(const MouseEvent &)
{
    dragging = false;
    setMouseCursor(MouseCursor::NormalCursor);
    repaint();
}

void TempoBox::mouseDoubleClick(const MouseEvent &)
{
    // type a tempo; Enter keeps it, Esc or clicking away forgets it
    editor = std::make_unique<TextEditor>();
    editor->setInputRestrictions(3, "0123456789");
    editor->setJustification(Justification::centred);
    editor->setFont(Font(18.0f, Font::bold));
    editor->setColour(TextEditor::backgroundColourId, TinCanTheme::field);
    editor->setColour(TextEditor::textColourId, TinCanTheme::text);
    editor->setText(String(getTempo ? getTempo() : 100), false);
    editor->setTitle(TRANS("Tempo"));
    addAndMakeVisible(*editor);
    editor->setBounds(getLocalBounds().reduced(2));
    editor->selectAll();
    editor->grabKeyboardFocus();
    Component::SafePointer<TempoBox> safe(this);
    auto finish = [safe](bool keep) {
        if (!safe || !safe->editor) return;
        const int v = safe->editor->getText().getIntValue();
        if (keep && v > 0 && safe->setTempo) safe->setTempo(v);
        MessageManager::callAsync([safe]() { if (safe) safe->editor.reset(); });
    };
    editor->onReturnKey = [finish]() { finish(true); };
    editor->onEscapeKey = [finish]() { finish(false); };
    editor->onFocusLost = [finish]() { finish(false); };
}

void TempoBox::mouseWheelMove(const MouseEvent &, const MouseWheelDetails & w)
{
    if (!setTempo || !getTempo) return;
    const float d = w.deltaY != 0.0f ? w.deltaY : w.deltaX;
    if (d != 0.0f) setTempo(getTempo() + (d > 0 ? 1 : -1));
}

bool TempoBox::keyPressed(const KeyPress & k)
{
    if (!setTempo || !getTempo) return false;
    const int step = k.getModifiers().isShiftDown() ? 10 : 1;
    if (k.getKeyCode() == KeyPress::upKey || k.getKeyCode() == KeyPress::rightKey) { setTempo(getTempo() + step); return true; }
    if (k.getKeyCode() == KeyPress::downKey || k.getKeyCode() == KeyPress::leftKey) { setTempo(getTempo() - step); return true; }
    return false;
}

//==============================================================================

static void setUpCircle(IconCircle & c, Icons::Icon icon, const String & tip)
{
    c.setIcon(std::move(icon));
    c.setTooltip(tip);
    c.setTitle(tip);
}

static void styleBox(ComboBox & b)
{
    b.setColour(ComboBox::backgroundColourId, TinCanTheme::raised);
    b.setColour(ComboBox::outlineColourId, TinCanTheme::lineStrong);
    b.setColour(ComboBox::textColourId, TinCanTheme::text);
    b.setColour(ComboBox::arrowColourId, TinCanTheme::stringLight);
    b.setJustificationType(Justification::centred);
}

static String countInTip(int bars)
{
    return bars == 0 ? TRANS("Count-in: none. Click to choose 0, 1 or 2 bars")
                     : TRANS("Count-in:") + " " + String(bars) + " " + (bars == 1 ? TRANS("bar") : TRANS("bars")) + ". " + TRANS("Click to choose 0, 1 or 2 bars");
}

MetronomePanel::MetronomePanel(SonobusAudioProcessor & proc) : processor(proc)
{
    auto & state = processor.getValueTreeState();

    // start and stop: bright red while it runs
    setUpCircle(playCircle, Icons::play(), TRANS("Start the metronome. The clicks follow the audio clock, so they stay steady"));
    playCircle.setClickingTogglesState(true);
    playCircle.onStateChange = [this]() {
        const bool on = playCircle.getToggleState();
        playCircle.setIcon(on ? Icons::stop() : Icons::play());
        playCircle.setTooltip(on ? TRANS("Stop the metronome") : TRANS("Start the metronome. The clicks follow the audio clock, so they stay steady"));
    };
    enableAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(state, SonobusAudioProcessor::paramMetEnabled, playCircle);

    // count-in, next to Play (owner 2026-12-05): a circle with the number of bars; click it for 0, 1 or 2
    countInLabel.setText(TRANS("Count-in"), dontSendNotification);
    countInLabel.setFont(Font(13.0f, Font::bold));
    countInLabel.setColour(Label::textColourId, TinCanTheme::muted);
    countInLabel.setJustificationType(Justification::centredRight);
    countInLabel.setInterceptsMouseClicks(false, false);
    countInCircle.onClick = [this]() { showCountInMenu(); };

    // tempo: slower, the number (drag it up or down), faster, TAP
    setUpCircle(slowerCircle, Icons::minus(), TRANS("Slower"));
    setUpCircle(fasterCircle, Icons::plus(), TRANS("Faster"));
    slowerCircle.onClick = [this]() { setTempo(getIntParam(SonobusAudioProcessor::paramMetTempo) - 1); };
    fasterCircle.onClick = [this]() { setTempo(getIntParam(SonobusAudioProcessor::paramMetTempo) + 1); };
    tempoBox.getTempo = [this]() { return getIntParam(SonobusAudioProcessor::paramMetTempo); };
    tempoBox.setTempo = [this](int bpm) { setTempo(bpm); };
    tempoBox.setTooltip(TRANS("Tempo in quarter notes a minute: drag up or down (Shift for fine steps), use the wheel or arrows, or double-click to type"));
    tempoBox.setTitle(TRANS("Tempo"));
    tempoBox.setWantsKeyboardFocus(true);
    tapCircle.setText("TAP");
    tapCircle.setTooltip(TRANS("Tap a few times in time to set the tempo"));
    tapCircle.setTitle(TRANS("Tap tempo"));
    tapCircle.onClick = [this]() { tapTempo(); };

    // time signature: beats in a bar over the note each beat is
    for (int i = 1; i <= 16; ++i) beatsBox.addItem(String(i), i);
    beatsBox.setTooltip(TRANS("Beats in a bar: the top number of the time signature"));
    beatsBox.setTitle(TRANS("Beats in a bar"));
    beatsBox.onChange = [this]() { if (const int n = beatsBox.getSelectedId(); n > 0) setIntParam(SonobusAudioProcessor::paramMetBeatsPerBar, n); };
    noteBox.addItem("/4", 4);
    noteBox.addItem("/8", 8);
    noteBox.addItem("/16", 16);
    noteBox.setTooltip(TRANS("The note each beat is: /4 quarter notes, /8 eighths (twice as many clicks at the same tempo), /16 sixteenths"));
    noteBox.setTitle(TRANS("Beat note"));
    noteBox.onChange = [this]() { if (const int n = noteBox.getSelectedId(); n > 0 && n != getNoteValue()) setNoteValue(n); };
    styleBox(beatsBox);
    styleBox(noteBox);

    // clicks per quarter note; only those at least as fine as the counted beat (T-103)
    subdivisionPicker.onChange = [this](int id) { setIntParam(SonobusAudioProcessor::paramMetSubdivision, id); };
    subdivisionPicker.setAlwaysOpen(true);
    updateSubdivisions(getNoteValue());

    // click volume, and whether the lesson hears it
    setUpCircle(volumeIcon, Icons::volume(), TRANS("Click volume"));
    volumeIcon.setInterceptsMouseClicks(false, false);
    volumeSlider.setTitle(TRANS("Click volume"));
    volumeSlider.setTooltip(TRANS("Click volume"));
    volumeSlider.setPopupDisplayEnabled(true, true, this);
    volumeAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(state, SonobusAudioProcessor::paramMetGain, volumeSlider);
    setUpCircle(sendCircle, Icons::cast(), TRANS("Let the other person hear the clicks (off: only you hear them)"));
    sendCircle.setClickingTogglesState(true);
    sendAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(state, SonobusAudioProcessor::paramSendMetAudio, sendCircle);

    for (Component * c : std::initializer_list<Component *> { &playCircle, &countInLabel, &countInCircle, &slowerCircle, &tempoBox, &fasterCircle, &tapCircle,
                                                              &beatsBox, &noteBox, &subdivisionPicker, &volumeIcon, &volumeSlider, &sendCircle, &indicator })
        addAndMakeVisible(c);
    playCircle.onStateChange();
    timerCallback();
    // T-103: always running while the panel exists. It used to start in visibilityChanged(), which
    // JUCE calls only when the panel's own flag changes, not when the dock or window it sits in
    // appears, so the lights never started. The callback does nothing while the panel isn't showing.
    startTimerHz(30);
}

void MetronomePanel::setTempo(int bpm)
{
    if (auto * p = processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMetTempo))
        p->setValueNotifyingHost(p->convertTo0to1((float) jlimit(10, 400, bpm)));
    tempoBox.refresh();
}

MetronomePanel::~MetronomePanel()
{
    stopTimer();
}

void MetronomePanel::setIntParam(const String & id, int value)
{
    if (auto * p = processor.getValueTreeState().getParameter(id)) {
        p->setValueNotifyingHost(p->convertTo0to1((float) value));
    }
}

int MetronomePanel::getIntParam(const String & id) const
{
    if (auto * v = processor.getValueTreeState().getRawParameterValue(id)) return roundToInt(v->load());
    return 0;
}

int MetronomePanel::getNoteValue() const
{
    const int index = getIntParam(SonobusAudioProcessor::paramMetNoteValue);
    return index == 1 ? 8 : index == 2 ? 16 : 4;
}

void MetronomePanel::setNoteValue(int noteValue)
{
    setIntParam(SonobusAudioProcessor::paramMetNoteValue, noteValue == 8 ? 1 : noteValue == 16 ? 2 : 0);
    // owner 2026-12-05: /8 starts on eighths (2 clicks a quarter), /16 on sixteenths; /4 keeps its choice
    const int least = noteValue / 4;
    if (noteValue != 4 || getIntParam(SonobusAudioProcessor::paramMetSubdivision) < least)
        setIntParam(SonobusAudioProcessor::paramMetSubdivision, jmax(1, least));
    updateSubdivisions(noteValue);
    timerCallback();
}

void MetronomePanel::updateSubdivisions(int noteValue)
{
    if (noteValue == shownNoteValue) return;
    shownNoteValue = noteValue;
    std::vector<IconPicker::Option> options;
    const int least = noteValue / 4;
    if (least <= 1) options.push_back({ 1, Icons::quarter(), {}, {}, TRANS("A click every quarter note") });
    if (least <= 2) options.push_back({ 2, Icons::eighths(), {}, {}, TRANS("A click every eighth note") });
    if (least <= 2) options.push_back({ 3, Icons::triplet(), {}, {}, least == 2 ? TRANS("Triplets: three clicks every eighth note") : TRANS("Triplets: three clicks every quarter note") });
    options.push_back({ 4, Icons::sixteenths(), {}, {}, TRANS("A click every sixteenth note") });
    subdivisionPicker.setOptions(std::move(options), jmax(least, getIntParam(SonobusAudioProcessor::paramMetSubdivision)));
    resized();
}

void MetronomePanel::showCountInMenu()
{
    const int now = getIntParam(SonobusAudioProcessor::paramMetCountIn);
    PopupMenu menu;
    menu.addSectionHeader(TRANS("Count-in when it starts"));
    menu.addItem(1, "0  " + TRANS("No count-in"), true, now == 0);
    menu.addItem(2, "1  " + TRANS("One bar"), true, now == 1);
    menu.addItem(3, "2  " + TRANS("Two bars"), true, now == 2);
    Component::SafePointer<MetronomePanel> safe(this);
    menu.showMenuAsync(PopupMenu::Options().withTargetComponent(&countInCircle), [safe](int result) {
        if (!safe || result <= 0) return;
        safe->setIntParam(SonobusAudioProcessor::paramMetCountIn, result - 1);
        safe->timerCallback();
    });
}

void MetronomePanel::tapTempo()
{
    double now = Time::getMillisecondCounterHiRes();
    if (!taps.isEmpty() && now - taps.getLast() > 2000.0) taps.clear();  // a new run of taps
    taps.add(now);
    if (taps.size() > 6) taps.remove(0);
    if (taps.size() < 3) return;
    double avg = (taps.getLast() - taps.getFirst()) / (taps.size() - 1);
    setTempo((int) std::round(jlimit(10.0, 400.0, 60000.0 / avg)));
}

void MetronomePanel::timerCallback()
{
    if (!isShowing()) return;
    const int bpb = getIntParam(SonobusAudioProcessor::paramMetBeatsPerBar);
    const int note = getNoteValue();
    const int sub = getIntParam(SonobusAudioProcessor::paramMetSubdivision);
    const int countIn = getIntParam(SonobusAudioProcessor::paramMetCountIn);
    if (beatsBox.getSelectedId() != bpb) beatsBox.setSelectedId(bpb, dontSendNotification);
    if (noteBox.getSelectedId() != note) noteBox.setSelectedId(note, dontSendNotification);
    updateSubdivisions(note);
    const int shownSub = jmax(note / 4, sub);
    if (subdivisionPicker.getSelected() != shownSub) subdivisionPicker.setSelected(shownSub);
    const String countText = String(countIn);
    if (countInCircle.getTitle() != countInTip(countIn)) {
        countInCircle.setText(countText);
        countInCircle.setTooltip(countInTip(countIn));
        countInCircle.setTitle(countInTip(countIn));
    }
    tempoBox.refresh();

    const bool running = playCircle.getToggleState();
    indicator.update(processor.getMetronomeBeatPosition(), bpb, note, sub, processor.getMetronomeCountInRemaining(), running);
}

void MetronomePanel::paint(Graphics & g)
{
    g.fillAll(panelBackground);
}

void MetronomePanel::resized()
{
    auto r = getLocalBounds().reduced(8);
    const int d = IconCircle::size;
    auto row = ToolRail::row(*this, r, 8);
    row = row.withSizeKeepingCentre(row.getWidth(), d + 4);
    auto place = [&](Component & c, int w, int h) { c.setBounds(row.removeFromLeft(w).withSizeKeepingCentre(w, h)); row.removeFromLeft(6); };
    place(playCircle, d, d);
    row.removeFromLeft(4);
    place(countInLabel, 62, 20);
    place(countInCircle, d, d);
    row.removeFromLeft(14);
    place(slowerCircle, d, d);
    place(tempoBox, 84, d + 2);
    place(fasterCircle, d, d);
    place(tapCircle, d, d);
    row.removeFromLeft(14);
    place(beatsBox, 58, 30);
    row.removeFromLeft(-2);
    place(noteBox, 64, 30);
    row.removeFromLeft(10);
    subdivisionPicker.setBounds(row.getX(), row.getY(), subdivisionPicker.getOpenWidth(), d + 4);
    row.removeFromLeft(subdivisionPicker.getClosedWidth() + 14);
    place(volumeIcon, d, d);
    place(volumeSlider, jlimit(70, 140, row.getWidth() - d - 12), 30);
    place(sendCircle, d, d);

    indicator.setBounds(r.reduced(0, 4));
}

//==============================================================================

static Colour colourOf(int stringIndex) { return Colour(StringGuide::stringColour(stringIndex)); }

void TunerDisplay::setStrings(std::vector<int> s, std::vector<int> n)
{
    strings = std::move(s);
    numbers = std::move(n);
    repaint();
}

String TunerDisplay::label(int note) const
{
    return String(noteName(note, useFlats)) + String(noteOctave(note));
}

void TunerDisplay::setResult(const PitchResult & newResult, double a4, bool flats)
{
    result = newResult;
    useFlats = flats;
    if (result.status == PitchResult::Pitched) {
        target = frequencyToNote(result.frequency, a4);
        if (!haveNote || std::abs(target - shown) > 6.0) shown = target;   // a new note far away: go there at once
        haveNote = true;
        lastPitchedMs = Time::getMillisecondCounter();
    }
}

void TunerDisplay::animate()
{
    if (!haveNote) return;
    // eases over ~100 ms: the scale turns like a dial instead of jumping
    const double d = target - shown;
    shown = std::abs(d) < 0.002 ? target : shown + d * 0.35;
    repaint();
}

void TunerDisplay::paintArrow(Graphics & g, juce::Rectangle<float> r, int s, bool left)
{
    const Colour c = colourOf(s);
    Path p;
    const float tip = r.getHeight() * 0.5f;
    if (left) {
        p.startNewSubPath(r.getX(), r.getCentreY());
        p.lineTo(r.getX() + tip, r.getY());
        p.lineTo(r.getRight(), r.getY());
        p.lineTo(r.getRight(), r.getBottom());
        p.lineTo(r.getX() + tip, r.getBottom());
    }
    else {
        p.startNewSubPath(r.getRight(), r.getCentreY());
        p.lineTo(r.getRight() - tip, r.getY());
        p.lineTo(r.getX(), r.getY());
        p.lineTo(r.getX(), r.getBottom());
        p.lineTo(r.getRight() - tip, r.getBottom());
    }
    p.closeSubPath();
    g.setColour(c.withAlpha(0.9f));
    g.fillPath(p);
    g.setColour(Colours::black.withAlpha(0.85f));
    g.setFont(Font(jmin(20.0f, r.getHeight() * 0.5f), Font::bold));
    auto text = left ? r.withTrimmedLeft(tip * 0.8f) : r.withTrimmedRight(tip * 0.8f);
    g.drawText(label(strings[(size_t) s]), text, Justification::centred);
}

void TunerDisplay::paint(Graphics & g)
{
    auto r = getLocalBounds().toFloat().reduced(6.0f, 2.0f);
    const bool fresh = haveNote && result.status == PitchResult::Pitched;
    // a note that has just stopped stays shown, dimmed, for a moment
    const bool recent = haveNote && Time::getMillisecondCounter() - lastPitchedMs < 1500;
    const bool showNote = fresh || recent;
    const double p = shown;
    const int nearest = (int) std::round(p);
    const double cents = (p - nearest) * 100.0;

    StringGuide::Guide guide;
    if (showNote) guide = StringGuide::guide(p, strings);
    const bool free = strings.empty();
    const bool inZone = guide.zone >= 0;
    const double zoneCents = inZone ? guide.cents : cents;
    const bool tuned = showNote && std::abs(zoneCents) <= 5.0 && (free || inZone);
    const Colour neutral(0xff8a95b2);
    Colour barColour = !showNote ? Colour(0xff4a5576) : inZone ? colourOf(guide.zone) : free ? (tuned ? inTune : neutral) : neutral;
    if (!fresh) barColour = barColour.withMultipliedAlpha(0.5f);

    // ---- top: the note, with an arrow to each string to head for ----
    auto top = r.removeFromTop(r.getHeight() * 0.38f);
    const float arrowW = jmin(130.0f, top.getWidth() * 0.22f), arrowH = jmin(42.0f, top.getHeight() * 0.8f);
    auto leftArrow = top.removeFromLeft(arrowW).withSizeKeepingCentre(arrowW, arrowH);
    auto rightArrow = top.removeFromRight(arrowW).withSizeKeepingCentre(arrowW, arrowH);
    if (showNote && guide.left >= 0) paintArrow(g, leftArrow, guide.left, true);
    if (showNote && guide.right >= 0) paintArrow(g, rightArrow, guide.right, false);
    g.setColour(showNote ? (inZone ? colourOf(guide.zone) : Colours::white).withMultipliedAlpha(fresh ? 1.0f : 0.5f) : Colour(0xff555e78));
    g.setFont(Font(jmin(46.0f, top.getHeight() * 0.95f), Font::bold));
    const String name = showNote ? String(noteName(inZone ? strings[(size_t) guide.zone] : nearest, useFlats)) : String("-");
    const int octave = inZone ? noteOctave(strings[(size_t) guide.zone]) : noteOctave(nearest);
    auto nameBox = top.withTrimmedRight(top.getWidth() * 0.5f - 4.0f);
    g.drawText(name, nameBox, Justification::centredRight);
    g.setFont(Font(jmin(24.0f, top.getHeight() * 0.5f), Font::bold));
    g.drawText(showNote ? String(octave) : String(), top.withTrimmedLeft(top.getWidth() * 0.5f).withTrimmedBottom(top.getHeight() * 0.15f), Justification::bottomLeft);

    // ---- the fine meter: +-50 cents from the note (the string's note in its zone) ----
    auto meter = r.removeFromTop(r.getHeight() * 0.34f).reduced(arrowW * 0.5f, 3.0f);
    g.setColour(TinCanTheme::raised);
    g.fillRoundedRectangle(meter, 6.0f);
    g.setColour(barColour.withAlpha(showNote ? 0.28f : 0.12f));
    g.fillRoundedRectangle(meter, 6.0f);
    const float cx = meter.getCentreX();
    g.setColour((tuned ? inTune : barColour).withAlpha(0.35f));
    g.fillRect(juce::Rectangle<float>(meter.getWidth() * 0.1f, meter.getHeight()).withCentre(meter.getCentre()));  // +-5 cents
    for (int c = -50; c <= 50; c += 10) {
        float x = cx + meter.getWidth() * 0.5f * c / 50.0f;
        g.setColour(Colour(0x66ffffff));
        g.fillRect(x - 0.5f, meter.getY(), 1.0f, c == 0 ? meter.getHeight() : meter.getHeight() * 0.3f);
    }
    g.setFont(Font(11.0f));
    g.setColour(Colour(0x99ffffff));
    g.drawText(TRANS("flat"), meter.withTrimmedLeft(6.0f), Justification::bottomLeft);
    g.drawText(TRANS("sharp"), meter.withTrimmedRight(6.0f), Justification::bottomRight);
    if (showNote && (free || inZone)) {
        float x = cx + meter.getWidth() * 0.5f * (float) jlimit(-50.0, 50.0, zoneCents) / 50.0f;
        g.setColour(tuned ? inTune : barColour);
        g.fillRoundedRectangle(x - 3.5f, meter.getY() - 4.0f, 7.0f, meter.getHeight() + 8.0f, 3.5f);
    }
    // the words over the meter
    String status;
    switch (result.status) {
        case PitchResult::NoSignal: status = recent ? String() : TRANS("Play a note: the tuner hears all your inputs"); break;
        case PitchResult::TooQuiet: status = recent ? String() : TRANS("Too quiet: play louder or move closer"); break;
        case PitchResult::Unclear:  status = recent ? String() : TRANS("Can't hear a clear note"); break;
        case PitchResult::Pitched: {
            const int cc = roundToInt(zoneCents);
            if (!free && !inZone) status = TRANS("Not one of the strings: follow the arrow");
            else status = (tuned ? TRANS("In tune") : cc > 0 ? TRANS("Sharp: tune down") : TRANS("Flat: tune up"))
                          + "   " + (cc > 0 ? "+" : "") + String(cc) + " " + TRANS("cents") + "   " + String(result.frequency, 1) + " Hz";
            break;
        }
    }
    g.setColour(Colours::white.withAlpha(0.9f));
    g.setFont(Font(13.0f, Font::bold));
    g.drawText(status, meter, Justification::centred);

    // ---- the turning scale: 5 semitones either side of the pitch, the strings marked ----
    auto scale = r.reduced(0.0f, 4.0f);
    g.setColour(TinCanTheme::field);
    g.fillRoundedRectangle(scale, 8.0f);
    const double span = 5.0;
    const double centre = haveNote ? p : (strings.empty() ? 57.0 : (strings.front() + strings.back()) * 0.5);
    const float pxPerSemi = (float) (scale.getWidth() / (2.0 * span));
    auto xOf = [&](double note) { return scale.getCentreX() + (float) ((note - centre) * pxPerSemi); };
    {
        Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(scale.toNearestInt());
        const int lo = (int) std::floor(centre - span) - 1, hi = (int) std::ceil(centre + span) + 1;
        for (int n = lo; n <= hi; ++n) {
            for (int c = 0; c < 10; ++c) {
                const float x = xOf(n + c / 10.0);
                const float h = c == 0 ? scale.getHeight() * 0.38f : c == 5 ? scale.getHeight() * 0.22f : scale.getHeight() * 0.13f;
                g.setColour(Colour(c == 0 ? 0x99ffffff : 0x40ffffff));
                g.fillRect(x - 0.5f, scale.getY(), 1.0f, h);
            }
            int si = -1;
            for (int k = 0; k < (int) strings.size(); ++k) if (strings[(size_t) k] == n) si = k;
            const float x = xOf(n);
            auto tag = juce::Rectangle<float>(46.0f, 20.0f).withCentre({ x, scale.getBottom() - 16.0f });
            if (si >= 0) {
                // a string's note: a coloured pill with its name, a marker down from the top
                g.setColour(colourOf(si));
                g.fillRoundedRectangle(tag, 10.0f);
                Path tri;
                tri.addTriangle(x - 6.0f, scale.getY(), x + 6.0f, scale.getY(), x, scale.getY() + 9.0f);
                g.fillPath(tri);
                g.setColour(Colours::black);
                g.setFont(Font(13.0f, Font::bold));
                g.drawText(label(n), tag, Justification::centred);
            }
            else {
                g.setColour(Colour(0x99ffffff));
                g.setFont(Font(12.0f));
                g.drawText(label(n), tag, Justification::centred);
            }
        }
        // the edges fade, like the sides of a turning drum
        const float fade = jmin(90.0f, scale.getWidth() * 0.15f);
        g.setGradientFill(ColourGradient(TinCanTheme::field, scale.getX(), 0.0f, TinCanTheme::field.withAlpha(0.0f), scale.getX() + fade, 0.0f, false));
        g.fillRect(scale.withWidth(fade));
        g.setGradientFill(ColourGradient(TinCanTheme::field.withAlpha(0.0f), scale.getRight() - fade, 0.0f, TinCanTheme::field, scale.getRight(), 0.0f, false));
        g.fillRect(scale.withTrimmedLeft(scale.getWidth() - fade));
    }
    // where you are: a line in the middle
    g.setColour(showNote ? (tuned ? inTune : barColour) : Colour(0xff555e78));
    g.fillRoundedRectangle(scale.getCentreX() - 1.5f, scale.getY() - 2.0f, 3.0f, scale.getHeight() + 4.0f, 1.5f);
}

//==============================================================================

void StringChart::setStrings(std::vector<int> s, std::vector<int> n, bool flats)
{
    strings = std::move(s);
    numbers = std::move(n);
    useFlats = flats;
    current = -1;
    repaint();
}

void StringChart::paint(Graphics & g)
{
    auto r = getLocalBounds().toFloat().reduced(4.0f);
    g.setColour(TinCanTheme::raised);
    g.fillRoundedRectangle(r, 8.0f);
    r.reduce(8.0f, 6.0f);
    g.setColour(TinCanTheme::subtle);
    g.setFont(Font(11.0f, Font::bold));
    g.drawText(strings.empty() ? TRANS("FREE TUNING") : TRANS("STRINGS"), r.removeFromTop(16.0f), Justification::centredLeft);
    if (strings.empty()) {
        g.setColour(TinCanTheme::muted);
        g.setFont(Font(12.5f));
        g.drawFittedText(TRANS("Any note: the tuner shows the nearest one. Choose an instrument above to see its strings."),
                         r.toNearestInt(), Justification::topLeft, 6);
        return;
    }
    const float rowH = jmin(22.0f, r.getHeight() / (float) strings.size());
    for (int k = 0; k < (int) strings.size(); ++k) {
        auto row = r.removeFromTop(rowH);
        if (k == current) {
            g.setColour(colourOf(k).withAlpha(0.22f));
            g.fillRoundedRectangle(row.expanded(3.0f, 0.0f), 5.0f);
        }
        g.setColour(TinCanTheme::subtle);
        g.setFont(Font(12.0f));
        g.drawText(String(numbers.size() > (size_t) k ? numbers[(size_t) k] : k + 1), row.removeFromLeft(16.0f), Justification::centred);
        g.setColour(colourOf(k));
        g.fillEllipse(row.removeFromLeft(14.0f).withSizeKeepingCentre(11.0f, 11.0f));
        row.removeFromLeft(6.0f);
        g.setColour(TinCanTheme::text);
        g.setFont(Font(14.0f, Font::bold));
        const int n = strings[(size_t) k];
        g.drawText(String(noteName(n, useFlats)) + String(noteOctave(n)), row, Justification::centredLeft);
    }
}

//==============================================================================

TunerPanel::TunerPanel(SonobusAudioProcessor & proc) : Thread("CanDuet tuner"), processor(proc)
{
    // the instrument: its strings are marked on the scale and listed in the chart (nothing to pick per string)
    const auto & list = StringGuide::instruments();
    for (int i = 0; i < (int) list.size(); ++i) instrumentBox.addItem(TRANS(String(list[(size_t) i].name)), i + 1);
    instrumentBox.setTooltip(TRANS("Your instrument: its strings are marked on the tuner in colour. Free tuning shows any note"));
    instrumentBox.setTitle(TRANS("Instrument"));
    instrumentBox.setColour(ComboBox::backgroundColourId, TinCanTheme::raised);
    instrumentBox.setColour(ComboBox::outlineColourId, TinCanTheme::lineStrong);
    instrumentBox.setColour(ComboBox::textColourId, TinCanTheme::text);
    instrumentBox.setColour(ComboBox::arrowColourId, TinCanTheme::stringLight);
    instrumentBox.onChange = [this]() {
        const int i = instrumentBox.getSelectedId() - 1;
        const auto & l = StringGuide::instruments();
        if (i >= 0 && i < (int) l.size()) { setInstrument(l[(size_t) i].id); saveSettings(); }
    };
    addAndMakeVisible(instrumentBox);

    // the reference A: lower, the number, higher
    setUpCircle(refDown, Icons::minus(), TRANS("Lower the reference A by 1 Hz"));
    setUpCircle(refUp, Icons::plus(), TRANS("Raise the reference A by 1 Hz"));
    refDown.onClick = [this]() { setReference(reference - 1.0); saveSettings(); };
    refUp.onClick = [this]() { setReference(reference + 1.0); saveSettings(); };
    refLabel.setJustificationType(Justification::centred);
    refLabel.setFont(Font(15.0f, Font::bold));
    refLabel.setColour(Label::textColourId, TinCanTheme::text);
    refLabel.setTooltip(TRANS("Reference pitch for A4 (usually 440 Hz). Double-click for 440"));
    refLabel.addMouseListener(this, false);
    for (auto * c : std::initializer_list<Component *> { &refDown, &refLabel, &refUp }) addAndMakeVisible(c);

    // note names with sharps or flats
    flatsCircle.setText(String::fromUTF8("\xe2\x99\xad"));
    flatsCircle.setTooltip(TRANS("Name notes with flats"));
    flatsCircle.setTitle(TRANS("Name notes with flats"));
    flatsCircle.setClickingTogglesState(true);
    flatsCircle.onClick = [this]() { setInstrument(instrumentId); saveSettings(); };
    addAndMakeVisible(flatsCircle);

    display.setTooltip(TRANS("Listens to all your inputs. The tuner makes no sound and sends nothing to the lesson."));
    addAndMakeVisible(display);
    addAndMakeVisible(chart);

    loadSettings();
    // T-103: the timer runs while the panel exists and starts or stops listening as it shows or
    // hides. visibilityChanged() isn't called when the dock or window around it appears, so the
    // tuner used to never start listening when it was opened docked.
    startTimerHz(30);
}

void TunerPanel::setInstrument(const String & id)
{
    const auto * inst = StringGuide::findInstrument(id.toStdString());
    if (inst == nullptr) inst = StringGuide::findInstrument("guitar");
    instrumentId = String(inst->id);
    const auto & list = StringGuide::instruments();
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].id == inst->id && instrumentBox.getSelectedId() != i + 1) instrumentBox.setSelectedId(i + 1, dontSendNotification);
    display.setStrings(inst->strings, inst->numbers);
    chart.setStrings(inst->strings, inst->numbers, flatsCircle.getToggleState());
}

void TunerPanel::loadSettings()
{
    String id = "guitar";
    double a4 = 440.0;
    bool flats = false;
    const var v = JSON::parse(TinCan::getDataFolder().getChildFile("tuner.json"));
    if (v.isObject()) {
        id = v.getProperty("instrument", id).toString().substring(0, 40);
        const var r = v.getProperty("a4", 440.0);
        if (r.isDouble() || r.isInt()) a4 = (double) r;
        flats = (bool) v.getProperty("flats", false);
    }
    flatsCircle.setToggleState(flats, dontSendNotification);
    setReference(a4);
    setInstrument(id);
}

void TunerPanel::saveSettings() const
{
    DynamicObject::Ptr o = new DynamicObject();
    o->setProperty("instrument", instrumentId);
    o->setProperty("a4", reference);
    o->setProperty("flats", flatsCircle.getToggleState());
    auto folder = TinCan::getDataFolder();
    folder.createDirectory();
    folder.getChildFile("tuner.json").replaceWithText(JSON::toString(var(o.get())));
}

void TunerPanel::setReference(double hz)
{
    reference = jlimit(415.0, 466.0, std::round(std::isfinite(hz) ? hz : 440.0));
    refLabel.setText("A " + String((int) reference), dontSendNotification);
}

void TunerPanel::mouseDoubleClick(const MouseEvent & e)
{
    if (e.eventComponent == &refLabel) { setReference(440.0); saveSettings(); }
}

TunerPanel::~TunerPanel()
{
    stopTimer();
    stopListening();
}

void TunerPanel::startListening()
{
    if (isThreadRunning()) return;
    processor.setTunerListening(true);
    startThread(Thread::Priority::low);  // the tuner never competes with audio or the UI
}

void TunerPanel::stopListening()
{
    processor.setTunerListening(false);
    stopThread(1000);
}

void TunerPanel::run()
{
    PitchDetector detector;
    std::vector<float> window;
    double preparedRate = 0.0;

    while (!threadShouldExit()) {
        wait(40);
        double rate = processor.getSampleRate();
        if (rate <= 0.0) continue;
        if (rate != preparedRate) {
            // first run or the audio device changed: size the window for ~85 ms
            int size = jmax(1024, roundToInt(4096 * rate / 48000.0));
            detector.prepare(rate, size);
            window.assign((size_t) size, 0.0f);
            preparedRate = rate;
        }
        PitchResult r;
        if (processor.readTunerSamples(window.data(), (int) window.size())) {
            r = detector.analyse(window.data());
        }
        const SpinLock::ScopedLockType sl(resultLock);
        latest = r;
        hasNew = true;
    }
}

void TunerPanel::timerCallback()
{
    // listening only while it's on screen
    if (!isShowing()) {
        if (isThreadRunning()) stopListening();
        return;
    }
    if (!isThreadRunning()) startListening();
    PitchResult r;
    bool got = false;
    {
        const SpinLock::ScopedLockType sl(resultLock);
        if (hasNew) { r = latest; hasNew = false; got = true; }
    }
    if (got) {
        display.setResult(r, reference, flatsCircle.getToggleState());
        const auto * inst = StringGuide::findInstrument(instrumentId.toStdString());
        if (r.status == PitchResult::Pitched && inst != nullptr)
            chart.setZone(StringGuide::guide(frequencyToNote(r.frequency, reference), inst->strings).zone);
    }
    display.animate();
}

void TunerPanel::paint(Graphics & g)
{
    g.fillAll(panelBackground);
}

void TunerPanel::resized()
{
    auto r = getLocalBounds().reduced(8);
    const int d = IconCircle::size;
    auto row = ToolRail::row(*this, r, 8);
    row = row.withSizeKeepingCentre(row.getWidth(), d + 4);
    auto place = [&](Component & c, int w, int h) { c.setBounds(row.removeFromLeft(w).withSizeKeepingCentre(w, h)); row.removeFromLeft(6); };
    place(instrumentBox, 220, 30);
    row.removeFromLeft(12);
    place(refDown, d, d);
    place(refLabel, 64, d);
    place(refUp, d, d);
    row.removeFromLeft(10);
    place(flatsCircle, d, d);

    auto body = r.reduced(0, 4);
    chart.setBounds(body.removeFromRight(jlimit(130, 170, body.getWidth() / 6)));
    body.removeFromRight(6);
    display.setBounds(body);
}

}
