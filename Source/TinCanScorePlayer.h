// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#pragma once

#include "JuceHeader.h"
#include "TinCanScoreCore.h"
#include "TinCanNotes.h"

#include <atomic>

struct tsf;

// Plays the shared score (T-080) on this computer only: the notes go to this computer's output,
// never to the others in the lesson (owner decision 2026-11-17, each computer plays its own sound).
// The sound is a SoundFont (GeneralUser GS, sounds\ next to CanDuet.exe) played by TinySoundFont, or
// a copy of the VST on one of the mixer's Instrument strips, chosen in the Score's Playback tab (T-098;
// the processor makes the copy, see setScoreSound), which then plays every part instead.
// Playback follows the metronome: it starts after the count-in, or at the next bar if the metronome
// is already going, and keeps the metronome's tempo, so the clicks and the notes stay together.
namespace TinCan {

class ScorePlayer
{
public:
    ScorePlayer();
    ~ScorePlayer();

    // message thread ---------------------------------------------------------

    // loads the SoundFont the first time; false (with getError()) if it's missing or broken
    bool load();
    String getError() const { return error; }

    // program: General MIDI number (0 piano, 25 steel guitar, 33 bass). followMetronome: start with
    // the metronome (it must be switched on by the caller); otherwise start straight away.
    // loopGap > 0 (T-093): repeat until stopped, with that many beats of silence between passes.
    // startBeat (owner 2026-12-07): without the metronome, start this far in, so following someone
    // else's Play starts where their music has got to (notes already sounding there start at once)
    void play(std::vector<ScoreNote> notes, double endBeat, int program, bool followMetronome, double loopGap = 0.0,
              double startBeat = 0.0);
    void stop();

    // score position in beats (negative during the count-in), and whether it's still going. When
    // looping, the position in the current pass (it goes past the end during the break)
    double getPosition() const { return position.load(); }
    bool isPlaying() const { return playing.load(); }

    // audio thread -----------------------------------------------------------

    void prepare(double sampleRate, int maxBlock);

    // Adds the score's sound to the first two channels of out. Metronome state at the start of
    // this block: whether it's running on its own clock, its beat count and count-in left.
    void process(AudioBuffer<float> & out, int numChannels, int numSamples, double tempo,
                 bool metronomeRunning, double metronomeBeat, double countInRemaining, double barLength);

    // audio thread, straight after process() (T-093): the notes that block started and stopped, as
    // NoteSource::Score events for the instrument views, with a Reset first when playback stopped,
    // started again or changed sound. At most MaxLit; the next block starts afresh.
    static constexpr int MaxLit = 256;
    int takeLitNotes(NoteEvent * out, int max);

    // audio thread (T-098): playing on its own clock (the metronome was off when it started), the
    // score beat where the coming block starts, and from now on following the metronome, whose beat
    // count is `anchor` ahead of the score's
    bool isOnOwnClock() const { return active && !follow; }
    // a play or stop handed over but not applied yet (it's applied in process()): the join waits (QA T-098 L1)
    // (audio thread: only tries the lock; if the message thread holds it, a request is on its way)
    bool hasPendingRequest() { const SpinLock::ScopedTryLockType sl(lock); return !sl.isLocked() || request.pending; }
    double getOwnBeat() const { return ownBeat; }
    void followMetronome(double anchorBeat) { follow = true; anchored = true; anchor = anchorBeat; }

    // the score beat at a sample of the coming block (for stamping MIDI notes while recording);
    // -1e9 when nothing is playing or the start isn't known yet
    double beatAt(int sampleOffset, double metronomeBeat, double tempo, bool metronomeRunning) const;

    // message thread (T-086): a VST3 instrument instead of the SoundFont (nullptr: back to the
    // SoundFont). The previous one is handed back to be deleted on the message thread.
    std::unique_ptr<AudioPluginInstance> setInstrument(std::unique_ptr<AudioPluginInstance> instrument);
    AudioPluginInstance * getInstrument() const { return instrument.get(); }

private:
    void renderTo(float * L, float * R, int from, int count);
    void noteOn(int midi, int offset);
    void noteOff(int midi, int offset);
    void renderPlugin(AudioBuffer<float> & out, int numChannels, int numSamples);

    tsf * synth = nullptr;
    String error;
    bool loaded = false;

    // handed from the message thread to the audio thread under the lock (the audio thread only tries it)
    SpinLock lock;
    struct Request
    {
        bool pending = false;
        bool stop = false;
        ScoreSchedule schedule;
        int preset = 0;
        bool follow = false;
        double startBeat = 0.0;
    } request;

    // audio thread state
    ScoreSchedule schedule;
    int preset = 0;
    bool active = false;
    bool follow = false;
    bool anchored = false;
    double anchor = 0.0;      // metronome beat where score beat 0 falls
    double ownBeat = 0.0;     // score beat when not following the metronome
    int waitBlocks = 0;       // blocks waited for the metronome to start
    double sampleRate = 48000.0;
    int maxBlockSize = 512;
    std::vector<float> interleaved;

    // the VST3 instrument (T-086): swapped under the lock; played while notes sound and a while after
    std::unique_ptr<AudioPluginInstance> instrument;
    MidiBuffer midi;
    AudioBuffer<float> pluginBuffer;
    int64 tailSamples = 0;

    // notes played in the last block, for takeLitNotes (audio thread only). swapReleased is set
    // under the lock by setInstrument and turned into the block's first event by process(), so the
    // Reset always comes before that block's notes (QA T-093).
    NoteEvent lit[MaxLit];
    int litCount = 0;
    bool swapReleased = false;
    void light(int note, bool on);
    void lightReset();

    std::atomic<double> position { 0.0 };
    std::atomic<bool> playing { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScorePlayer)
};

// where the SoundFont is: TINCAN_SOUNDFONT, else sounds\GeneralUser-GS.sf2 next to the exe
File getScoreSoundFontFile();

}
