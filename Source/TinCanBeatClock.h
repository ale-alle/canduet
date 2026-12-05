// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#pragma once

#include <cstdint>

// Sample-accurate click schedule for the metronome (T-036). Runs on the audio thread: no
// allocation, no locks. The position is kept in beats as a double and each click lands on the
// sample nearest its exact time, so the tempo doesn't drift over a long lesson (the old
// schedule cut every beat to a whole number of samples). No JUCE, so it is unit tested in
// tests/TinCanBeatClockTest.cpp.
//
// T-103 (owner 2026-12-05): time signatures. Positions stay in quarter notes whatever the time
// signature (the tempo is quarter notes a minute, and the Score follows the same clock). A bar is
// beatsPerBar notes of 1/noteValue (6/8: six eighths, three quarters long; 7/8: 3.5 quarters). The
// subdivision is clicks per quarter note (1 quarters, 2 eighths, 3 triplets, 4 sixteenths), never
// fewer than the counted beats need (6/8 clicks at least every eighth). The click grid starts again
// at every bar line, so odd bars (7/8 with triplets) still start on a click.
namespace TinCan {

class BeatClock
{
public:
    struct Click
    {
        enum Kind : uint8_t { Bar, Beat, Sub };

        int offset = 0;         // sample within the block
        Kind kind = Beat;
        bool countIn = false;   // part of the count-in bars
        int beatInBar = 0;      // 0-based counted beat (an eighth in 6/8)
    };

    void setSampleRate(double rate) { sampleRate = rate > 0 ? rate : 48000.0; }
    void setTempo(double bpm) { tempo = bpm; }
    void setBeatsPerBar(int n) { beatsPerBar = n < 1 ? 1 : (n > 32 ? 32 : n); }
    // the note each counted beat is: 4 (quarter), 8 (eighth) or 16 (sixteenth); anything else is 4
    void setNoteValue(int n) { noteValue = (n == 8 || n == 16) ? n : 4; }
    void setSubdivision(int n) { subdivision = n < 1 ? 1 : (n > 8 ? 8 : n); }   // clicks per quarter
    void setCountInBars(int n) { countInBars = n < 0 ? 0 : (n > 4 ? 4 : n); }

    int getBeatsPerBar() const { return beatsPerBar; }
    int getSubdivision() const { return subdivision; }
    int getNoteValue() const { return noteValue; }
    // a bar's length in quarter notes (6/8: 3)
    double getBarLength() const { return beatsPerBar * 4.0 / noteValue; }
    // the clicks per quarter actually used: a click on every counted beat, the division within it
    // (QA T-103: triplets in /8 are each eighth in three, 6 a quarter; 16ths in /8 are 4 a quarter)
    static int effectiveSubdivision(int subdivision, int noteValue)
    {
        const int beat = noteValue >= 4 ? noteValue / 4 : 1;   // counted beats per quarter
        const int sub = subdivision < 1 ? 1 : subdivision;
        int a = sub, b = beat;
        while (b != 0) { const int r = a % b; a = b; b = r; }
        return sub / a * beat;   // least common multiple
    }
    int getEffectiveSubdivision() const { return effectiveSubdivision(subdivision, noteValue); }

    // start again from beat 0, with the count-in first if one is set
    void restart();
    // follow an external beat position (host or file playback); no count-in
    void setPosition(double beat);

    // Finds the clicks in the next nframes samples and advances. Writes at most maxClicks;
    // returns how many were written.
    int process(int nframes, Click * clicks, int maxClicks);

    // quarter notes since restart, counting the count-in (negative values never happen)
    double getPosition() const { return position; }
    // quarter notes left in the count-in, 0 when it's over or there is none
    double getCountInRemaining() const;

private:
    double sampleRate = 48000.0;
    double tempo = 100.0;
    int beatsPerBar = 1;
    int noteValue = 4;
    int subdivision = 1;
    int countInBars = 0;

    double position = 0.0;     // in quarter notes
    double countInBeats = 0.0; // count-in length in quarter notes, fixed at restart
};

}
