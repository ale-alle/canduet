// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#pragma once

#include "JuceHeader.h"
#include "TinCanNoteShare.h"
#include "TinCanDock.h"
#include "TinCanScoreCore.h"

class SonobusAudioProcessor;

// The shared score (T-080): one staff that everyone in the lesson writes in together, played on each
// computer at the metronome's tempo. The page (score-page/, built into the app) does the music; this
// window carries its messages to the others in the lesson, plays it through ScorePlayer and hands it
// this computer's MIDI notes. See doc/TINCAN-SCORE.md.
namespace TinCan {

// Tag of the score's peer messages; the page keeps each one under 3000 bytes
constexpr const char * kScoreTag = "canduet-score-1";
constexpr int kScoreMaxPayload = 3000;

class ScoreWindow : public DockableWindow, private Timer, private NoteShare::Listener
{
public:
    struct Hooks
    {
        std::function<void(const String & payload)> sendToPeers;   // to everyone in the lesson
        std::function<StringArray()> peerNames;                    // who's in the lesson now
        std::function<String()> myName;
        std::function<void()> openLibrary;                         // the page's Library button (T-095)
        bool practice = false;
    };

    ScoreWindow(SonobusAudioProcessor & processor, NoteShare & noteShare, Hooks hooks);
    ~ScoreWindow() override;

    // closing only hides it: the score (and the sharing) carry on until the lesson ends; in a lesson
    // it can dock inside the lesson window (T-085)

    // a score message from someone in the lesson (message thread)
    void receive(const String & from, const String & payload);

    // T-095: open a school library piece (checked by isLibraryPiece): {url, name, from?, to?, bpm?}.
    // Kept until the page is ready if it isn't yet.
    void openPiece(const var & piece);

    // false when WebView2 can't run here (the window then just says so)
    bool hasPage() const { return browser != nullptr; }

private:
    class Browser;

    // what the score can play with (T-098): the built-in piano and the mixer's Instrument strips,
    // for the Playback tab's list; sent again when the strips change (onlyIfChanged)
    void postSound(bool onlyIfChanged = false);
    String lastSoundList;
    void postDock(bool docked, bool canDock);

    void timerCallback() override;
    void notesArrived(const std::vector<NoteEvent> & events) override;
    void handleMessage(const var & message);
    void post(const var & message);
    void play(const var & message);
    void record(const var & message);
    void stopPlaying(bool byClick);   // byClick: the Click option was on (the metronome stops too)
    void setIntParam(const String & id, int value);
    void setMetronomeOn(bool on);
    bool isMetronomeOn() const;
    double getTempo() const;

    SonobusAudioProcessor & processor;
    NoteShare & noteShare;
    Hooks hooks;
    Browser * browser = nullptr;   // owned by the window
    bool ready = false;
    bool turnedMetronomeOn = false;   // switch it off again when playback stops
    // Owner 2026-11-30: the metronome works on its own (the lesson bar's button), and the Score's Click
    // option ties it to playback: Play starts it, Stop and the end stop it. With Click off the Score
    // leaves it alone. This is the Click setting of what's playing now.
    bool clickMode = false;
    int savedCountIn = -1;            // the metronome's count-in before recording changed it
    bool wasPlaying = false;
    double lastTempo = -1.0;
    StringArray lastPeers;
    int ticks = 0;
    std::vector<std::pair<String, String>> early;   // peer messages that came before the page was ready
    var pendingPiece;                                // T-095: a piece to open once the page is ready

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScoreWindow)
};

// T-095: a message from the site asking to open a school library piece in the Score:
// {t:"piece", url, name, from?, to?, bpm?}. The url must be a short-lived signed link to the library bucket
// in Supabase Storage (D-012); returns the cleaned-up message for ScoreWindow::openPiece, or a void var.
var checkLibraryPiece(const var & message);

// Shared tempo (T-080): when anyone changes the metronome's tempo in a lesson, everyone's follows.
// Watches the tempo parameter; the newest change wins (TempoWire in TinCanScoreCore.h).
class TempoShare : private Timer
{
public:
    TempoShare(SonobusAudioProcessor & processor, std::function<void(const String & payload)> sendToPeers,
               std::function<bool()> inLesson, std::function<String()> myName);
    ~TempoShare() override;

    void receive(const String & from, const String & payload);
    void lessonEnded();

private:
    void timerCallback() override;
    double getTempo() const;

    SonobusAudioProcessor & processor;
    std::function<void(const String &)> sendToPeers;
    std::function<bool()> inLesson;
    std::function<String()> myName;
    double lastSeen = -1.0;
    int64 seq = 0;          // counter of the tempo we have now (0: never changed in this lesson)
    String seqBy;           // who made it
    int ticks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TempoShare)
};

}
