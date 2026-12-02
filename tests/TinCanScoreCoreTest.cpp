// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#include "TinCanTest.h"
#include "../Source/TinCanScoreCore.h"

#include <cmath>
#include <vector>

using namespace TinCan;

namespace {

struct Hit { long sample; int midi; bool on; };

// plays the schedule at a fixed tempo in blocks, returning every event with its absolute sample
std::vector<Hit> runSchedule(ScoreSchedule & s, double startBeat, double bpm, double rate, int block, long total)
{
    std::vector<Hit> out;
    ScoreSchedule::Event ev[64];
    const double bps = bpm / 60.0 / rate;
    double beat = startBeat;
    for (long done = 0; done < total; done += block) {
        int n = (int) std::min<long>(block, total - done);
        int c = s.process(beat, beat + n * bps, n, ev, 64);
        for (int i = 0; i < c; ++i) out.push_back({ done + ev[i].offset, ev[i].midi, ev[i].on });
        beat += n * bps;
    }
    return out;
}

void testLibraryPieceLink()
{
    const std::string ok = "https://abcd1234.supabase.co/storage/v1/object/sign/library/"
                           "00000000-0000-4000-8000-000000000001/11111111-1111-4111-8111-111111111111.musicxml?token=eyJ.a.b";
    CHECK(isLibraryPieceLink(ok));
    CHECK(isLibraryPieceLink("https://x.supabase.co/storage/v1/object/sign/library/a/b.MXL?token=t"));
    CHECK(!isLibraryPieceLink("http://x.supabase.co/storage/v1/object/sign/library/a/b.mxl?token=t"));          // not https
    CHECK(!isLibraryPieceLink("https://evil.example/storage/v1/object/sign/library/a/b.mxl?token=t"));          // not Supabase
    CHECK(!isLibraryPieceLink("https://x.supabase.co.evil.example/storage/v1/object/sign/library/a/b.mxl?token=t"));
    CHECK(!isLibraryPieceLink("https://u@x.supabase.co/storage/v1/object/sign/library/a/b.mxl?token=t"));       // user info
    CHECK(!isLibraryPieceLink("https://x.supabase.co:8443/storage/v1/object/sign/library/a/b.mxl?token=t"));    // port
    CHECK(!isLibraryPieceLink("https://x.supabase.co/storage/v1/object/sign/materials/a/b.pdf?token=t"));      // other bucket
    CHECK(!isLibraryPieceLink("https://x.supabase.co/storage/v1/object/sign/library/a/b.pdf?token=t"));        // not MusicXML
    CHECK(!isLibraryPieceLink("https://x.supabase.co/storage/v1/object/sign/library/../materials/b.mxl?token=t"));
    CHECK(!isLibraryPieceLink("https://x.supabase.co/storage/v1/object/public/library/a/b.mxl?token=t"));      // not signed
    CHECK(!isLibraryPieceLink("https://x.supabase.co/storage/v1/object/sign/library/a/b.mxl"));                // no token
    CHECK(!isLibraryPieceLink("https://x.supabase.co/storage/v1/object/sign/library/a/b.mxl?token="));
    CHECK(!isLibraryPieceLink("https://x.supabase.co/storage/v1/object/sign/library/a/b.mxl?token=t#x"));
    CHECK(!isLibraryPieceLink("https://x.supabase.co/storage/v1/object/sign/library/.mxl?token=t"));
    CHECK(!isLibraryPieceLink(ok + std::string(4000, 'a')));
    CHECK(!isLibraryPieceLink(""));
    CHECK(!isLibraryPieceLink("https://x.supabase.co/storage/v1/object/sign/library/%2e%2e/materials/b.mxl?token=t"));
    const char bs = 0x5c, tab = 0x09, nl = 0x0a;   // backslash, tab, newline
    CHECK(!isLibraryPieceLink(std::string("https://x.supabase.co") + bs + "@evil.example/storage/v1/object/sign/library/a/b.mxl?token=t"));
    CHECK(!isLibraryPieceLink(std::string("https://x.supabase.co/storage/v1/object/sign/library/a/b") + tab + "c.mxl?token=t"));
    CHECK(!isLibraryPieceLink(std::string("https://x.supabase.co/storage/v1/object/sign/library/a/b.mxl?token=t") + nl + "x"));
}

void testScheduleTiming()
{
    // 120 bpm at 48 kHz: one beat = 24000 samples
    ScoreSchedule s;
    s.setNotes({ { 0.0, 1.0, 60 }, { 1.0, 0.5, 62 }, { 1.5, 0.5, 64 }, { 0.0, 2.0, 48 } }, 4.0);
    auto hits = runSchedule(s, 0.0, 120.0, 48000.0, 512, 48000 * 3);
    // ons at 0 (two), 24000, 36000; offs at 24000 (60), 36000 (62), 48000 (64 and 48)
    int ons = 0, offs = 0;
    for (auto & h : hits) (h.on ? ons : offs)++;
    CHECK(ons == 4);
    CHECK(offs == 4);
    auto find = [&](int midi, bool on) { for (auto & h : hits) if (h.midi == midi && h.on == on) return h.sample; return -1L; };
    CHECK(find(60, true) == 0);
    CHECK(find(62, true) == 24000);
    CHECK(std::labs(find(60, false) - 24000) <= 1);
    CHECK(std::labs(find(64, true) - 36000) <= 1);
    CHECK(std::labs(find(48, false) - 48000) <= 1);
    // at 24000 the off for 60 comes before the on for 62
    size_t offAt = 0, onAt = 0;
    for (size_t i = 0; i < hits.size(); ++i) {
        if (hits[i].midi == 60 && !hits[i].on) offAt = i;
        if (hits[i].midi == 62 && hits[i].on) onAt = i;
    }
    CHECK(offAt < onAt);
    CHECK(s.finished(4.0));
    CHECK(!s.finished(3.9));
}

void testScheduleSameBlockSizesAgree()
{
    // the same schedule in odd block sizes gives the same samples (within one)
    std::vector<ScoreNote> notes;
    for (int i = 0; i < 64; ++i) notes.push_back({ i * 0.25, 0.25, 60 + (i % 12) });
    ScoreSchedule a, b;
    a.setNotes(notes, 16.0);
    b.setNotes(notes, 16.0);
    auto ha = runSchedule(a, 0.0, 97.0, 44100.0, 64, 44100 * 11);
    auto hb = runSchedule(b, 0.0, 97.0, 44100.0, 1031, 44100 * 11);
    CHECK(ha.size() == hb.size());
    for (size_t i = 0; i < ha.size() && i < hb.size(); ++i) {
        CHECK(ha[i].midi == hb[i].midi && ha[i].on == hb[i].on);
        CHECK(std::labs(ha[i].sample - hb[i].sample) <= 1);
    }
}

void testScheduleRepeatedNoteAndCountIn()
{
    // count-in: playback starts at beat -4; nothing sounds before beat 0
    ScoreSchedule s;
    s.setNotes({ { 0.0, 1.0, 60 }, { 0.5, 1.0, 60 } }, 2.0);   // overlapping repeat of the same key
    auto hits = runSchedule(s, -4.0, 60.0, 1000.0, 100, 7000);
    CHECK(hits.size() == 4);
    if (hits.size() == 4) {
        CHECK(hits[0].on && hits[0].sample == 4000);
        CHECK(!hits[1].on && hits[1].sample == 4500);   // ended so it can restart
        CHECK(hits[2].on && hits[2].sample == 4500);
        CHECK(!hits[3].on && hits[3].sample == 5500);
    }
}

void testScheduleSkipsBadNotesAndReleases()
{
    ScoreSchedule s;
    s.setNotes({ { -1.0, 1.0, 60 }, { 0.0, 0.0, 61 }, { 0.0, 1.0, 200 }, { NAN, 1.0, 62 }, { 0.0, 8.0, 64 } }, 1.0);
    CHECK(s.size() == 1);
    CHECK(s.getEndBeat() == 8.0);
    ScoreSchedule::Event ev[8];
    int c = s.process(0.0, 0.1, 100, ev, 8);
    CHECK(c == 1 && ev[0].on && ev[0].midi == 64);
    c = s.releaseAll(ev, 8);
    CHECK(c == 1 && !ev[0].on && ev[0].midi == 64);
    CHECK(s.releaseAll(ev, 8) == 0);
}

void testStartOnMetronome()
{
    CHECK(scoreStartOnMetronome(0.0, 8.0, 4) == 8.0);         // fresh start with two bars to count in
    CHECK(scoreStartOnMetronome(2.5, 5.5, 4) == 8.0);         // count-in already running
    CHECK(scoreStartOnMetronome(9.3, 0.0, 4) == 12.0);        // running: the next bar
    CHECK(scoreStartOnMetronome(12.01, 0.0, 4) == 12.0);      // just past a bar line: now
    CHECK(scoreStartOnMetronome(0.0, 0.0, 3) == 0.0);
    CHECK(scoreStartOnMetronome(4.0, 0.0, 0) == 4.0);
}

void testTempoWire()
{
    double bpm = 0; int64_t seq = 0;
    CHECK(TempoWire::decode(TempoWire::encode(96.5, 3), bpm, seq));
    CHECK(bpm == 96.5 && seq == 3);
    CHECK(TempoWire::decode("{ \"seq\": 7, \"bpm\": 120 }", bpm, seq) && bpm == 120.0 && seq == 7);
    CHECK(!TempoWire::decode("", bpm, seq));
    CHECK(!TempoWire::decode("{\"bpm\":5,\"seq\":1}", bpm, seq));
    CHECK(!TempoWire::decode("{\"bpm\":500,\"seq\":1}", bpm, seq));
    CHECK(!TempoWire::decode("{\"bpm\":100,\"seq\":0}", bpm, seq));
    CHECK(!TempoWire::decode("{\"bpm\":100,\"seq\":1.5}", bpm, seq));
    CHECK(!TempoWire::decode("{\"bpm\":nan,\"seq\":1}", bpm, seq));
    CHECK(!TempoWire::decode("{\"bpm\":100}", bpm, seq));
    CHECK(!TempoWire::decode(std::string(200, ' '), bpm, seq));
    CHECK(TempoWire::newer(2, "Ann", 1, "Zed"));
    CHECK(TempoWire::newer(2, "Zed", 2, "Ann"));
    CHECK(!TempoWire::newer(2, "Ann", 2, "Zed"));
    CHECK(!TempoWire::newer(2, "Ann", 2, "Ann"));
}

// T-093: chosen bars on repeat with a 1-bar break. Every pass must start exactly one period after
// the last (no drift, whatever the block size), each note must stop before it starts again, and a
// loop never finishes by itself.
void testScheduleLoopEveryPassOnTime()
{
    // one bar of 4/4 (4 beats) and a 1-bar break: a pass every 8 beats. 113 bpm at 44.1 kHz gives
    // a period that isn't a whole number of samples, so rounding errors would show up.
    const double bpm = 113.0, rate = 44100.0, period = 8.0;
    const double samplesPerBeat = rate * 60.0 / bpm;
    std::vector<ScoreNote> bar = { { 0.0, 1.0, 60 }, { 1.0, 1.0, 62 }, { 2.0, 1.0, 64 }, { 3.0, 1.0, 65 } };
    const int passes = 100;
    const long total = (long) std::ceil(passes * period * samplesPerBeat) - 10;   // just before pass 101
    std::vector<std::vector<long>> startsPerBlock;
    for (int block : { 64, 333, 512, 4096 }) {
        ScoreSchedule s;
        s.setNotes(bar, 4.0, 4.0);
        CHECK(s.isLooping());
        CHECK(s.getLoopPeriod() == period);
        auto hits = runSchedule(s, 0.0, bpm, rate, block, total);
        std::vector<long> starts;
        int ons = 0, offs = 0;
        for (auto & h : hits) {
            (h.on ? ons : offs)++;
            if (h.on && h.midi == 60) starts.push_back(h.sample);
        }
        CHECK((int) starts.size() == passes);
        CHECK(ons == 4 * passes);
        CHECK(offs == 4 * passes);
        // each pass starts on the sample nearest k * period beats
        long worst = 0;
        for (size_t k = 0; k < starts.size(); ++k) {
            long ideal = (long) std::floor(k * period * samplesPerBeat + 0.5);
            worst = std::max(worst, std::labs(starts[k] - ideal));
        }
        CHECK(worst <= 1);
        // nothing sounds in the break: no event between beat 4 and beat 8 of any pass
        for (auto & h : hits) {
            double inPass = std::fmod(h.sample / samplesPerBeat, period);
            CHECK(inPass < 4.0 + 0.01 || inPass > period - 0.01);
        }
        CHECK(!s.finished(1.0e6));
        startsPerBlock.push_back(starts);
    }
    // the block size never moves a pass by more than a sample
    for (size_t b = 1; b < startsPerBlock.size(); ++b) {
        CHECK(startsPerBlock[b].size() == startsPerBlock[0].size());
        for (size_t k = 0; k < startsPerBlock[b].size() && k < startsPerBlock[0].size(); ++k)
            CHECK(std::labs(startsPerBlock[b][k] - startsPerBlock[0][k]) <= 1);
    }
}

void testScheduleLoopSampleBlocksAndCountIn()
{
    // one-sample blocks, after a 4-beat count-in: 60 bpm at 1 kHz, 1000 samples a beat.
    // A 3/4 bar (3 beats) with a 1-bar break of 3 beats: passes start at 4000, 10000, 16000.
    ScoreSchedule s;
    s.setNotes({ { 0.0, 3.0, 67 } }, 3.0, 3.0);
    auto hits = runSchedule(s, -4.0, 60.0, 1000.0, 1, 20000);
    CHECK(hits.size() == 6);
    if (hits.size() == 6) {
        CHECK(hits[0].on && hits[0].sample == 4000);
        CHECK(!hits[1].on && hits[1].sample == 7000);
        CHECK(hits[2].on && hits[2].sample == 10000);
        CHECK(!hits[3].on && hits[3].sample == 13000);
        CHECK(hits[4].on && hits[4].sample == 16000);
        CHECK(!hits[5].on && hits[5].sample == 19000);
    }
}

void testScheduleLoopNoteEndsBeforeItRestarts()
{
    // A note held to the very end of the bars, no break (the smallest gap a caller can ask for is
    // tiny): its off comes before the next pass's on at the same sample, and nothing sticks.
    ScoreSchedule s;
    s.setNotes({ { 0.0, 2.0, 60 } }, 2.0, 1.0e-9);
    auto hits = runSchedule(s, 0.0, 60.0, 1000.0, 256, 6500);
    // ons at 0, 2000, 4000, 6000; offs at 2000, 4000, 6000
    CHECK(hits.size() == 7);
    for (size_t i = 0; i + 1 < hits.size(); ++i) {
        if (!hits[i].on) CHECK(hits[i + 1].on && hits[i + 1].sample == hits[i].sample);
    }
    // what's still sounding is released when playback stops
    ScoreSchedule::Event ev[4];
    CHECK(s.releaseAll(ev, 4) == 1);
}

void testScheduleLoopOffAndLimits()
{
    ScoreSchedule s;
    s.setNotes({ { 0.0, 1.0, 60 } }, 4.0);            // no gap: plays once
    CHECK(!s.isLooping());
    CHECK(s.finished(4.0));
    s.setNotes({ { 0.0, 0.25, 60 } }, 0.25, 0.25);     // a pass shorter than a beat: refused, plays once
    CHECK(!s.isLooping());
    s.setNotes({ { 0.0, 1.0, 60 } }, 4.0, NAN);
    CHECK(!s.isLooping());
    s.setNotes({ { 0.0, 1.0, 60 } }, 4.0, -4.0);
    CHECK(!s.isLooping());
    // the current pass's own beats
    s.setNotes({ { 0.0, 1.0, 60 } }, 4.0, 4.0);
    ScoreSchedule::Event ev[16];
    s.process(0.0, 8.5, 100, ev, 16);   // one big block crossing into pass 2
    CHECK(std::fabs(s.beatInPass(8.5) - 0.5) < 1e-9);
    s.rewind();
    CHECK(s.beatInPass(8.5) == 8.5);
}

void testScheduleLoopBoundariesAndJumps()
{
    // a block that starts exactly on a pass boundary: the pass's first note is at offset 0 of it
    {
        ScoreSchedule s;
        s.setNotes({ { 0.0, 1.0, 60 } }, 4.0, 4.0);   // a pass every 8 beats
        ScoreSchedule::Event ev[16];
        s.process(0.0, 4.0, 4000, ev, 16);           // 1000 samples a beat
        s.process(4.0, 8.0, 4000, ev, 16);           // the break
        int c = s.process(8.0, 9.0, 1000, ev, 16);
        CHECK(c == 1 && ev[0].on && ev[0].midi == 60 && ev[0].offset == 0);
    }
    // the player falls far behind (a block of 100 passes): it catches up without a burst of the
    // passes it skipped, and the pass after the jump still starts on its sample
    {
        ScoreSchedule s;
        s.setNotes({ { 0.0, 1.0, 60 }, { 2.0, 1.0, 64 } }, 4.0, 4.0);
        ScoreSchedule::Event ev[64];
        int first = s.process(0.0, 800.5, 1000, ev, 64);
        CHECK(first <= 64);
        int ons = 0;
        // then normal blocks of a quarter beat: at most the notes of the current pass come out
        std::vector<Hit> later;
        double b = 800.5;
        for (int k = 0; k < 200; ++k, b += 0.25) {
            int c = s.process(b, b + 0.25, 250, ev, 64);
            for (int i = 0; i < c; ++i) { if (ev[i].on) ++ons; later.push_back({ (long) std::lround((b - 800.5) * 1000) + ev[i].offset, ev[i].midi, ev[i].on }); }
        }
        // 50 beats later: passes start at 808, 816, ... 848 -> 6 passes, 2 notes each
        CHECK(ons == 12);
        long firstOn = -1;
        for (auto & h : later) if (h.on && h.midi == 60) { firstOn = h.sample; break; }
        CHECK(firstOn == 7500);   // beat 808
    }
}

// T-098: the metronome switched on mid-playback joins at the next bar line: exactly one block per
// bar says "here", it's the block holding the bar line, whatever the block size
void testMetronomeJoinsAtBarLine()
{
    for (int block : { 1, 64, 333, 512, 4096 }) {
        const double bps = 113.0 / 60.0 / 44100.0;
        double b = 1.3;   // switched on during beat 2 of bar 1
        std::vector<double> joins;
        for (int k = 0; k < 2000000 && b < 22.0; ++k) {   // up to beat 22: bar lines 4-20
            double b1 = b + block * bps;
            if (scoreBarLineInBlock(b, b1, 4)) joins.push_back(b);
            b = b1;
        }
        // bar lines at 4, 8, 12, 16, 20: one block each, holding it
        CHECK(joins.size() == 5);
        for (size_t i = 0; i < joins.size(); ++i) {
            double line = 4.0 * (i + 1);
            CHECK(joins[i] <= line + 1e-9 && line < joins[i] + block * bps);
        }
    }
    CHECK(scoreBarLineInBlock(8.0, 8.01, 4));      // a block starting on the bar line
    CHECK(!scoreBarLineInBlock(8.01, 8.5, 4));
    CHECK(scoreBarLineInBlock(2.9, 3.1, 3));       // 3/4
    CHECK(scoreBarLineInBlock(0.5, 1.5, 0));       // no bar length: every beat
    CHECK(!scoreBarLineInBlock(-1.0, 0.5, 4));     // count-in
    CHECK(!scoreBarLineInBlock(5.0, 5.0, 4));
}

}

void runScoreCoreTests()
{
    testMetronomeJoinsAtBarLine();
    testScheduleLoopBoundariesAndJumps();
    testScheduleLoopEveryPassOnTime();
    testScheduleLoopSampleBlocksAndCountIn();
    testScheduleLoopNoteEndsBeforeItRestarts();
    testScheduleLoopOffAndLimits();
    testScheduleTiming();
    testScheduleSameBlockSizesAgree();
    testScheduleRepeatedNoteAndCountIn();
    testScheduleSkipsBadNotesAndReleases();
    testStartOnMetronome();
    testTempoWire();
    testLibraryPieceLink();
}
