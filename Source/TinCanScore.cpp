// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#include "TinCanScore.h"
#include "TinCanTips.h"
#include "TinCanPaths.h"
#include "TinCanScoreCore.h"
#include "TinCanScorePlayer.h"
#include "TinCanTheme.h"
#include "TinCanVideo.h"
#include "SonobusPluginProcessor.h"
#include "BinaryData.h"

namespace TinCan {

namespace {

// file:// address of the score page: written from the app's resources to %APPDATA%\CanDuet\score\
// each time (so it always matches this build); TINCAN_SCORE_PAGE=<folder> loads it from a folder.
String getScorePageURL()
{
    auto dev = SystemStats::getEnvironmentVariable("TINCAN_SCORE_PAGE", {}).trim();
    if (dev.isNotEmpty() && File::isAbsolutePath(dev) && File(dev).getChildFile("score.html").existsAsFile())
        return URL(File(dev).getChildFile("score.html")).toString(false);

    auto folder = TinCan::getDataFolder().getChildFile("score");
    folder.createDirectory();
    const struct { const char * name; const char * data; int size; } files[] = {
        { "score.html", BinaryData::score_html, BinaryData::score_htmlSize },
        { "score-model.js", BinaryData::scoremodel_js, BinaryData::scoremodel_jsSize },
        { "score-import.js", BinaryData::scoreimport_js, BinaryData::scoreimport_jsSize },   // T-094
        { "score-ui.js", BinaryData::scoreui_js, BinaryData::scoreui_jsSize },
        { "vexflow-bravura.js", BinaryData::vexflowbravura_js, BinaryData::vexflowbravura_jsSize },
    };
    for (auto & f : files) {
        auto file = folder.getChildFile(f.name);
        MemoryBlock existing;
        if (file.getSize() != f.size || !file.loadFileAsData(existing) || !existing.matches(f.data, (size_t) f.size))
            file.replaceWithData(f.data, (size_t) f.size);
    }
    return URL(folder.getChildFile("score.html")).toString(false);
}

}

var checkLibraryPiece(const var & m)
{
    const auto url = m.getProperty("url", var()).toString();
    if (!isLibraryPieceLink(url.toStdString())) return {};
    DynamicObject::Ptr out = new DynamicObject();
    out->setProperty("t", "piece");
    out->setProperty("url", url);
    out->setProperty("name", m.getProperty("name", var()).toString().substring(0, 200));
    const var from = m.getProperty("from", var()), to = m.getProperty("to", var()), bpm = m.getProperty("bpm", var());
    if ((from.isInt() || from.isInt64()) && (to.isInt() || to.isInt64()) && (int) from >= 1 && (int) from <= (int) to && (int) to <= 400) {
        out->setProperty("from", (int) from);
        out->setProperty("to", (int) to);
    }
    if ((bpm.isInt() || bpm.isInt64() || bpm.isDouble()) && (double) bpm >= 20.0 && (double) bpm <= 300.0)
        out->setProperty("bpm", (double) bpm);
    return var(out.get());
}

#if JUCE_WEB_BROWSER && JUCE_USE_WIN_WEBVIEW2

// Stays on the score page; links and new windows never open. Messages go to the window.
class ScoreWindow::Browser : public WebBrowserComponent
{
public:
    Browser(const Options & options, const String & page_, ScoreWindow & owner_)
        : WebBrowserComponent(options), page(page_), owner(owner_) {}

    bool pageAboutToLoad(const String & newURL) override
    {
        return newURL.upToFirstOccurrenceOf("#", false, false) == page || newURL == "about:blank";
    }

    void newWindowAttemptingToLoad(const String &) override {}

    void webMessageReceived(const String & sourceURL, const String & message) override
    {
        if (sourceURL.upToFirstOccurrenceOf("#", false, false) != page) return;
        if (message.length() > 1024 * 1024) return;   // a play message with a long score is the biggest
        var m;
        if (JSON::parse(message, m).failed() || !m.isObject()) return;
        if (TinCan::handleTipMessage(*this, m)) return;   // T-099
        owner.handleMessage(m);
    }

private:
    String page;
    ScoreWindow & owner;
};

ScoreWindow::ScoreWindow(SonobusAudioProcessor & p, NoteShare & ns, Hooks h)
    : DockableWindow(TRANS("Score"), 1200, 720),
      processor(p), noteShare(ns), hooks(std::move(h))
{
    setResizeLimits(560, 320, 10000, 10000);

    auto options = makeWebViewOptions();
    if (WebBrowserComponent::areOptionsSupported(options)) {
        auto url = getScorePageURL();
        auto b = std::make_unique<Browser>(options, url, *this);
        b->setFitSize(760, 440);   // T-098: a small window zooms out instead of crowding
        String name = hooks.myName ? hooks.myName().substring(0, 80) : String();
        b->goToURL(url + "#name=" + URL::addEscapeChars(name, true) + (hooks.practice ? "&practice=1" : ""));
        browser = b.get();
        setBody(std::move(b));
    }
    else {
        auto label = std::make_unique<Label>(String(), TRANS("The score needs Microsoft Edge WebView2, which isn't installed on this computer."));
        label->setJustificationType(Justification::centred);
        setBody(std::move(label));
    }

    // the page draws its dock icons at the end of its own bar
    if (browser != nullptr)
        getHolder().setControlsInBody([this](bool docked, bool canDock) { postDock(docked, canDock); });

    noteShare.addListener(this);
    startTimerHz(30);
}

void ScoreWindow::postSound(bool onlyIfChanged)
{
    Array<var> list;
    auto add = [&](int id, const String & name, bool empty) {
        DynamicObject::Ptr o = new DynamicObject();
        o->setProperty("id", id);
        o->setProperty("name", name.substring(0, 120));
        o->setProperty("empty", empty);
        list.add(var(o.get()));
    };
    add(-1, TRANS("Built-in piano"), false);
    for (int k = 0; k < processor.getNumLiveInstruments(); ++k) {
        const String name = processor.getLiveInstrumentName(k);
        add(k, TRANS("Instrument") + " " + String(k + 1) + ": " + (name.isNotEmpty() ? name : TRANS("empty")), name.isEmpty());
    }
    DynamicObject::Ptr m = new DynamicObject();
    m->setProperty("t", "sound");
    m->setProperty("list", list);
    m->setProperty("current", processor.getScoreSound());
    const String json = JSON::toString(var(m.get()), true);
    if (onlyIfChanged && json == lastSoundList) return;
    lastSoundList = json;
    post(var(m.get()));
}

void ScoreWindow::postDock(bool docked, bool canDock)
{
    DynamicObject::Ptr m = new DynamicObject();
    m->setProperty("t", "dock");
    m->setProperty("docked", docked);
    m->setProperty("canDock", canDock);
    post(var(m.get()));
}

#if 0   // the T-086 Sound menu, replaced by the Playback tab's list (T-098)
void ScoreWindow::showSoundMenu()
{
    auto & host = processor.getPluginHost();
    const auto instruments = host.getInstruments();
    const bool usingPlugin = processor.getScoreInstrumentName().isNotEmpty();
    const auto currentId = usingPlugin ? processor.getScorePlayer().getInstrument()->getPluginDescription().createIdentifierString() : String();

    PopupMenu menu;
    menu.addItem(1, TRANS("Built-in sounds"), true, !usingPlugin);
    menu.addSectionHeader(TRANS("VST3 instruments"));
    if (instruments.isEmpty()) menu.addItem(4, TRANS("None found yet: use Find plugins"), false, false);
    for (int i = 0; i < instruments.size(); ++i)
        menu.addItem(100 + i, instruments[i].name + (instruments[i].manufacturerName.isNotEmpty() ? "  (" + instruments[i].manufacturerName + ")" : String()),
                     true, instruments[i].createIdentifierString() == currentId);
    menu.addSeparator();
    if (usingPlugin) menu.addItem(2, TRANS("Show the instrument's window..."));
    menu.addItem(3, TRANS("Find plugins..."));

    Component::SafePointer<ScoreWindow> safeThis(this);
    menu.showMenuAsync(PopupMenu::Options().withMousePosition(), [safeThis, instruments](int result) {
        if (!safeThis || result == 0) return;
        auto & proc = safeThis->processor;
        if (result == 2) { proc.showScoreInstrumentWindow(); return; }
        if (result == 3) { proc.getPluginHost().showPluginList(); return; }
        String id;
        if (result >= 100 && result - 100 < instruments.size()) id = instruments[result - 100].createIdentifierString();
        else if (result != 1) return;
        String error;
        if (!proc.setScoreInstrument(id, error)) {
            AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, TRANS("Couldn't load the instrument"), error);
            return;
        }
        safeThis->postSound();
        if (id.isNotEmpty()) proc.showScoreInstrumentWindow();   // to pick its sound
    });
}
#endif

ScoreWindow::~ScoreWindow()
{
    noteShare.removeListener(this);
    stopTimer();
    if (processor.getScorePlayer().isPlaying()) stopPlaying(clickMode);
}

void ScoreWindow::openPiece(const var & piece)
{
    auto m = checkLibraryPiece(piece);
    if (!m.isObject()) return;
    if (!ready) { pendingPiece = m; return; }
    post(m);
}

void ScoreWindow::post(const var & message)
{
    if (browser && ready) browser->postWebMessage(JSON::toString(message, true));
}

void ScoreWindow::receive(const String & from, const String & payload)
{
    if (payload.getNumBytesAsUTF8() > (size_t) kScoreMaxPayload + 64) return;
    if (!ready) {
        if (early.size() < 400) early.emplace_back(from, payload);
        return;
    }
    DynamicObject::Ptr m = new DynamicObject();
    m->setProperty("t", "peer");
    m->setProperty("from", from.substring(0, 80));
    m->setProperty("data", payload);
    post(var(m.get()));
}

void ScoreWindow::handleMessage(const var & m)
{
    auto type = m.getProperty("t", var()).toString();
    if (type == "ready") {
        ready = true;
        DynamicObject::Ptr init = new DynamicObject();
        init->setProperty("t", "init");
        init->setProperty("name", hooks.myName ? hooks.myName().substring(0, 80) : String());
        init->setProperty("practice", hooks.practice);
        init->setProperty("bpm", getTempo());
        post(var(init.get()));
        lastTempo = getTempo();
        lastPeers.clear();
        ticks = 0;
        auto pending = std::move(early);
        early.clear();
        for (auto & e : pending) receive(e.first, e.second);
        postSound();
        postDock(getHolder().isDocked(), getHolder().canDockIn());
        if (pendingPiece.isObject()) { post(pendingPiece); pendingPiece = var(); }
    }
    else if (type == "library") {
        if (hooks.openLibrary) hooks.openLibrary();
    }
    // the icons the page draws for the app (T-089)
    else if (type == "dockToggle") {
        getHolder().requestToggleDock();
    }
    else if (type == "dockClose") {
        // in its own window the page has no close icon (the title bar does), but just in case
        if (getHolder().isDocked()) getHolder().requestClose();
        else closeButtonPressed();
    }
    else if (type == "sound") {
        // the Playback tab's "Plays with" list (T-098)
        const int strip = jlimit(-1, 3, (int) m.getProperty("strip", var(-1)));
        String error;
        if (!processor.setScoreSound(strip, error))
            AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, TRANS("Score"), error);
        postSound();
    }
    else if (type == "send") {
        auto data = m.getProperty("data", var()).toString();
        if (!hooks.practice && hooks.sendToPeers && data.isNotEmpty() && data.getNumBytesAsUTF8() <= (size_t) kScoreMaxPayload)
            hooks.sendToPeers(data);
    }
    else if (type == "play") {
        play(m);
    }
    else if (type == "record") {
        record(m);
    }
    else if (type == "stop") {
        stopPlaying((bool) m.getProperty("click", var(clickMode)));
    }
    else if (type == "tempo") {
        double bpm = m.getProperty("bpm", var(0.0));
        if (bpm >= 20.0 && bpm <= 300.0) {
            if (auto * p = processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMetTempo))
                p->setValueNotifyingHost(p->convertTo0to1((float) std::round(bpm)));
        }
    }
}

void ScoreWindow::play(const var & m)
{
    auto & player = processor.getScorePlayer();
    if (!player.load()) {
        DynamicObject::Ptr pos = new DynamicObject();
        pos->setProperty("t", "pos");
        pos->setProperty("beat", 0.0);
        pos->setProperty("playing", false);
        post(var(pos.get()));
        AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, TRANS("Score"), player.getError());
        return;
    }

    // the strip's VST may have changed since (T-098); not when following someone else's Play, which
    // must start at once (QA M1)
    const bool join = (bool) m.getProperty("join", var(false));
    if (!join && !processor.refreshScoreSound()) {
        DynamicObject::Ptr n = new DynamicObject();
        n->setProperty("t", "notice");
        n->setProperty("text", TRANS("That Instrument strip is empty now, so the built-in piano plays."));
        post(var(n.get()));
        postSound();
    }

    std::vector<ScoreNote> notes;
    if (auto * list = m.getProperty("events", var()).getArray()) {
        notes.reserve((size_t) jmin(list->size(), 20000));
        for (int i = 0; i < list->size() && i < 20000; ++i) {
            auto * e = list->getReference(i).getArray();
            if (!e || e->size() != 3) continue;
            ScoreNote n;
            n.beat = (*e)[0];
            n.len = (*e)[1];
            n.midi = (int) (*e)[2];
            notes.push_back(n);
        }
    }
    double end = m.getProperty("end", var(0.0));
    int program = jlimit(0, 127, (int) m.getProperty("program", var(0)));
    bool click = m.getProperty("click", var(true));
    // following someone else's Play with Click on: the metronome comes in on the next bar (no count-in)
    const bool metWanted = join && (bool) m.getProperty("metronome", var(false));
    clickMode = click || metWanted;
    int bpb = (int) m.getProperty("bpb", var(0));
    // T-093: the chosen bars on repeat, this many beats of break between passes: one bar, from 1/16
    // (0.25 beats) to 16/1 (64 beats), the score's own limits (score-model.js validTime)
    double loopGap = m.getProperty("loop", var(0.0));
    if (!std::isfinite(loopGap) || loopGap < 0.25 || loopGap > 64.0) loopGap = 0.0;

    // the score's bar length (whole quarter notes only, else 0) for a metronome that joins later (T-098);
    // the metronome's own setting changes only when Play starts it (QA L3)
    processor.setScoreBeatsPerBar(bpb >= 1 && bpb <= 16 ? bpb : 0);
    if (click) {
        if (bpb >= 1 && bpb <= 12) {
            if (auto * p = processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMetBeatsPerBar))
                p->setValueNotifyingHost(p->convertTo0to1((float) bpb));
            // the score's bars are whole quarter notes: the metronome counts quarters too (T-103)
            if (auto * p = processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMetNoteValue))
                p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        }
        if (!isMetronomeOn()) {
            setMetronomeOn(true);
            turnedMetronomeOn = true;
        }
    }
    if (metWanted && !isMetronomeOn()) {
        setMetronomeOn(true);   // quiet until the play is going, then in on the next bar line (processor)
        turnedMetronomeOn = true;
    }
    // the music keeps in step with a metronome that's running: with Click, after its count-in; with a
    // metronome you started yourself, from its next bar (owner 2026-11-30). A follower starts at once.
    const bool followMet = !join && (click || isMetronomeOn());
    // following someone else's Play (owner 2026-12-07): in at the beat their music had reached
    double start = join ? (double) m.getProperty("start", var(0.0)) : 0.0;
    const double span = loopGap > 0.0 ? end + loopGap : end;
    if (!std::isfinite(start) || start < 0.0 || start >= span) start = 0.0;
    player.play(std::move(notes), end, program, followMet, loopGap, start);
    // T-098: started by someone else's Play: a running metronome lines up with it (after the play is
    // handed over, so the processor never lines it up with the old one, QA L1)
    if (join) processor.requestMetronomeResync();
    wasPlaying = true;
}

// Recording (T-080): the metronome starts again with a count-in of 1 or 2 bars, and the player runs
// on its clock playing nothing, so each MIDI note gets its score beat on the audio thread
// (beatAt). The page turns those into notes when recording stops.
void ScoreWindow::record(const var & m)
{
    auto & player = processor.getScorePlayer();
    if (!player.load()) {
        AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, TRANS("Score"), player.getError());
        return;
    }
    const int bars = jlimit(1, 2, (int) m.getProperty("countIn", var(1)));
    const int bpb = (int) m.getProperty("bpb", var(0));
    if (auto * v = processor.getValueTreeState().getRawParameterValue(SonobusAudioProcessor::paramMetCountIn))
        if (savedCountIn < 0) savedCountIn = roundToInt(v->load());
    setIntParam(SonobusAudioProcessor::paramMetCountIn, bars);
    if (bpb >= 1 && bpb <= 12) {
        setIntParam(SonobusAudioProcessor::paramMetBeatsPerBar, bpb);
        setIntParam(SonobusAudioProcessor::paramMetNoteValue, 0);   // quarter notes (T-103)
    }

    // the count-in only plays when the metronome starts, so a running one is stopped first
    const bool wasOn = isMetronomeOn();
    if (wasOn) setMetronomeOn(false);
    else turnedMetronomeOn = true;
    Component::SafePointer<ScoreWindow> safe(this);
    Timer::callAfterDelay(wasOn ? 120 : 1, [safe]() {
        if (!safe) return;
        safe->setMetronomeOn(true);
        safe->processor.getScorePlayer().play({}, 1.0e7, 0, true);
    });
    wasPlaying = true;
}

void ScoreWindow::setIntParam(const String & id, int value)
{
    if (auto * p = processor.getValueTreeState().getParameter(id))
        p->setValueNotifyingHost(p->convertTo0to1((float) value));
}

void ScoreWindow::stopPlaying(bool byClick)
{
    processor.getScorePlayer().stop();
    // With the Click option on, Stop stops the metronome too, whoever started it (owner 2026-11-29/30,
    // T-098); with it off, a metronome you started yourself keeps going. A count-in Record started goes off.
    if (byClick || turnedMetronomeOn) setMetronomeOn(false);
    turnedMetronomeOn = false;
    clickMode = false;
    if (savedCountIn >= 0) setIntParam(SonobusAudioProcessor::paramMetCountIn, savedCountIn);
    savedCountIn = -1;
}

void ScoreWindow::setMetronomeOn(bool on)
{
    if (auto * p = processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMetEnabled))
        p->setValueNotifyingHost(on ? 1.0f : 0.0f);
}

bool ScoreWindow::isMetronomeOn() const
{
    if (auto * v = processor.getValueTreeState().getRawParameterValue(SonobusAudioProcessor::paramMetEnabled)) return v->load() > 0.5f;
    return false;
}

double ScoreWindow::getTempo() const
{
    if (auto * v = processor.getValueTreeState().getRawParameterValue(SonobusAudioProcessor::paramMetTempo)) return v->load();
    return 100.0;
}

void ScoreWindow::timerCallback()
{
    if (!ready) return;
    auto & player = processor.getScorePlayer();
    const bool playingNow = player.isPlaying();

    if (playingNow || wasPlaying) {
        double beat = player.getPosition();
        DynamicObject::Ptr pos = new DynamicObject();
        pos->setProperty("t", "pos");
        pos->setProperty("beat", beat < -1.0e8 ? -1.0 : beat);
        pos->setProperty("playing", playingNow);
        pos->setProperty("countIn", playingNow ? processor.getMetronomeCountInRemaining() : 0.0);
        post(var(pos.get()));
        if (!playingNow) {
            // finished by itself: with Click on, the metronome stops with it (owner 2026-11-30)
            if (clickMode || turnedMetronomeOn) setMetronomeOn(false);
            turnedMetronomeOn = false;
            clickMode = false;
            if (savedCountIn >= 0) setIntParam(SonobusAudioProcessor::paramMetCountIn, savedCountIn);
            savedCountIn = -1;
            wasPlaying = false;
        }
    }

    if (++ticks % 6 == 0) {
        double t = getTempo();
        if (std::abs(t - lastTempo) > 0.001) {
            lastTempo = t;
            DynamicObject::Ptr msg = new DynamicObject();
            msg->setProperty("t", "tempo");
            msg->setProperty("bpm", t);
            post(var(msg.get()));
        }
    }
    if (ticks % 30 == 2) postSound(true);   // the mixer's strips changed: the Playback list follows (T-098)
    if (ticks % 30 == 1) {
        StringArray names = (hooks.peerNames && !hooks.practice) ? hooks.peerNames() : StringArray();
        if (names != lastPeers) {
            lastPeers = names;
            Array<var> list;
            for (auto & n : names) list.add(n.substring(0, 80));
            DynamicObject::Ptr msg = new DynamicObject();
            msg->setProperty("t", "peers");
            msg->setProperty("names", list);
            post(var(msg.get()));
        }
    }
}

void ScoreWindow::notesArrived(const std::vector<NoteEvent> & events)
{
    // only this computer's MIDI keyboard writes notes into the score
    Array<var> list;
    for (const auto & ev : events) {
        if (ev.source != NoteSource::Midi) continue;
        Array<var> e;
        e.add((int) ev.type); e.add((int) ev.channel); e.add((int) ev.note); e.add((int) ev.value); e.add((int) ev.source);
        if (ev.beat > -1.0e8) e.add(ev.beat);   // score beat, while playing or recording
        list.add(var(e));
        if (list.size() >= 256) break;
    }
    if (list.isEmpty()) return;
    DynamicObject::Ptr msg = new DynamicObject();
    msg->setProperty("t", "notes");
    msg->setProperty("e", list);
    post(var(msg.get()));
}

#else

class ScoreWindow::Browser : public Component {};

ScoreWindow::ScoreWindow(SonobusAudioProcessor & p, NoteShare & ns, Hooks h)
    : DockableWindow(TRANS("Score"), 480, 240),
      processor(p), noteShare(ns), hooks(std::move(h))
{
    auto label = std::make_unique<Label>(String(), TRANS("The score isn't available in this build."));
    label->setJustificationType(Justification::centred);
    setBody(std::move(label));
}

ScoreWindow::~ScoreWindow() = default;
void ScoreWindow::openPiece(const var &) {}
void ScoreWindow::receive(const String &, const String &) {}
void ScoreWindow::handleMessage(const var &) {}
void ScoreWindow::post(const var &) {}
void ScoreWindow::play(const var &) {}
void ScoreWindow::record(const var &) {}
void ScoreWindow::setIntParam(const String &, int) {}
void ScoreWindow::stopPlaying(bool) {}
void ScoreWindow::setMetronomeOn(bool) {}
bool ScoreWindow::isMetronomeOn() const { return false; }
double ScoreWindow::getTempo() const { return 100.0; }
void ScoreWindow::timerCallback() {}
void ScoreWindow::notesArrived(const std::vector<NoteEvent> &) {}

#endif

//==============================================================================

TempoShare::TempoShare(SonobusAudioProcessor & p, std::function<void(const String &)> send,
                       std::function<bool()> lesson, std::function<String()> name)
    : processor(p), sendToPeers(std::move(send)), inLesson(std::move(lesson)), myName(std::move(name))
{
    lastSeen = getTempo();
    startTimer(200);
}

TempoShare::~TempoShare() { stopTimer(); }

double TempoShare::getTempo() const
{
    if (auto * v = processor.getValueTreeState().getRawParameterValue(SonobusAudioProcessor::paramMetTempo)) return v->load();
    return 100.0;
}

void TempoShare::timerCallback()
{
    const bool lesson = inLesson && inLesson();
    double t = getTempo();
    if (std::abs(t - lastSeen) > 0.001) {
        // changed here (the slider, the score page, tap tempo): a new counter, told to everyone
        lastSeen = t;
        if (lesson) {
            ++seq;
            seqBy = myName ? myName() : String();
            if (sendToPeers) sendToPeers(String(TempoWire::encode(t, seq)));
        }
        return;
    }
    // say it again every 5 s, so someone who missed it (or joined later) gets it
    if (lesson && seq > 0 && ++ticks % 25 == 0 && seqBy == (myName ? myName() : String())) {
        if (sendToPeers) sendToPeers(String(TempoWire::encode(t, seq)));
    }
}

void TempoShare::receive(const String & from, const String & payload)
{
    double bpm = 0;
    int64_t s = 0;
    if (!TempoWire::decode(payload.toStdString(), bpm, s)) return;
    if (!TempoWire::newer(s, from.toStdString(), seq, seqBy.toStdString())) return;
    seq = s;
    seqBy = from;
    lastSeen = std::round(bpm);   // not a change of ours, so it isn't sent back
    if (auto * p = processor.getValueTreeState().getParameter(SonobusAudioProcessor::paramMetTempo))
        p->setValueNotifyingHost(p->convertTo0to1((float) std::round(bpm)));
}

void TempoShare::lessonEnded()
{
    seq = 0;
    seqBy.clear();
    lastSeen = getTempo();
}

}
