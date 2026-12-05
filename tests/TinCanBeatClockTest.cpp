// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#include "TinCanTest.h"
#include "../Source/TinCanBeatClock.h"

#include <cmath>
#include <cstdint>
#include <vector>

using namespace TinCan;

struct Seen
{
    int64_t sample;
    BeatClock::Click click;
};

// runs the clock for totalSamples in blocks of blockSize, collecting clicks with absolute times
static std::vector<Seen> run(BeatClock & clock, int64_t totalSamples, int blockSize)
{
    std::vector<Seen> out;
    BeatClock::Click buf[64];
    for (int64_t done = 0; done < totalSamples; done += blockSize) {
        int n = (int) std::min<int64_t>(blockSize, totalSamples - done);
        int c = clock.process(n, buf, 64);
        for (int i = 0; i < c; ++i) out.push_back({ done + buf[i].offset, buf[i] });
    }
    return out;
}

static void testBasicBeats()
{
    BeatClock clock;
    clock.setSampleRate(48000);
    clock.setTempo(120);  // a beat every 24000 samples
    clock.restart();
    auto seen = run(clock, 96000, 512);
    CHECK(seen.size() == 4);
    for (size_t i = 0; i < seen.size(); ++i) {
        CHECK(seen[i].sample == (int64_t) i * 24000);
        CHECK(seen[i].click.kind == BeatClock::Click::Beat);  // one beat per bar: no accent (old behaviour)
        CHECK(!seen[i].click.countIn);
    }
}

static void testBarsAndSubdivisions()
{
    BeatClock clock;
    clock.setSampleRate(44100);
    clock.setTempo(90);
    clock.setBeatsPerBar(3);
    clock.setSubdivision(2);
    clock.restart();
    // 6 beats = 4 s at 90 bpm
    auto seen = run(clock, 4 * 44100, 300);
    CHECK(seen.size() == 12);
    if (seen.size() != 12) return;
    // pattern: Bar Sub Beat Sub Beat Sub | Bar ...
    const BeatClock::Click::Kind expected[6] = { BeatClock::Click::Bar, BeatClock::Click::Sub, BeatClock::Click::Beat,
                                                 BeatClock::Click::Sub, BeatClock::Click::Beat, BeatClock::Click::Sub };
    for (int i = 0; i < 12; ++i) {
        CHECK(seen[(size_t) i].click.kind == expected[i % 6]);
        // half-beat spacing: 60/90/2 s = 14700 samples exactly
        CHECK(seen[(size_t) i].sample == (int64_t) i * 14700);
    }
    CHECK(seen[2].click.beatInBar == 1 && seen[4].click.beatInBar == 2 && seen[6].click.beatInBar == 0);
}

static void testCountIn()
{
    BeatClock clock;
    clock.setSampleRate(48000);
    clock.setTempo(60);  // 48000 samples a beat
    clock.setBeatsPerBar(4);
    clock.setCountInBars(1);
    clock.restart();
    CHECK(clock.getCountInRemaining() == 4.0);
    auto seen = run(clock, 8 * 48000, 1024);
    CHECK(seen.size() == 8);
    if (seen.size() != 8) return;
    for (int i = 0; i < 4; ++i) {
        CHECK(seen[(size_t) i].click.countIn);
        CHECK(seen[(size_t) i].click.beatInBar == i);
    }
    CHECK(!seen[4].click.countIn && seen[4].click.kind == BeatClock::Click::Bar && seen[4].click.beatInBar == 0);
    CHECK(seen[5].click.kind == BeatClock::Click::Beat);
    CHECK(clock.getCountInRemaining() == 0.0);

    // restarting brings the count-in back; following an external position has none
    clock.restart();
    CHECK(clock.getCountInRemaining() == 4.0);
    clock.setPosition(10.0);
    CHECK(clock.getCountInRemaining() == 0.0);
}

static void testNoDriftOverAnHour()
{
    // 113 bpm at 48 kHz: 25486.7 samples a beat, which the old schedule rounded down to 25486
    BeatClock clock;
    clock.setSampleRate(48000);
    clock.setTempo(113);
    clock.restart();
    const int64_t hour = 3600LL * 48000;
    auto seen = run(clock, hour, 256);
    const double samplesPerBeat = 60.0 * 48000 / 113;
    int64_t expectedBeats = (int64_t) std::floor((hour - 0.5) / samplesPerBeat) + 1;
    CHECK((int64_t) seen.size() == expectedBeats);
    double worst = 0;
    for (size_t i = 0; i < seen.size(); ++i) {
        double exact = i * samplesPerBeat;
        worst = std::max(worst, std::abs(seen[i].sample - exact));
    }
    CHECK(worst <= 1.0);  // every click within a sample of its exact time, even after an hour
}

static void testBlockSizesAgree()
{
    // the same clicks whatever the block size: nothing doubled or lost at block edges
    for (int block : { 1, 7, 64, 333, 4096 }) {
        BeatClock clock;
        clock.setSampleRate(44100);
        clock.setTempo(137);
        clock.setSubdivision(3);
        clock.restart();
        auto seen = run(clock, 10 * 44100, block);
        const double perClick = 60.0 * 44100 / 137 / 3;
        CHECK((int64_t) seen.size() == (int64_t) std::floor((10 * 44100 - 0.5) / perClick) + 1);
        bool ok = true;
        for (size_t i = 0; i < seen.size(); ++i) {
            if (seen[i].sample != (int64_t) std::floor(i * perClick + 0.5)) ok = false;
        }
        CHECK(ok);
    }
}

static void testTempoChangeAndLimits()
{
    BeatClock clock;
    clock.setSampleRate(48000);
    clock.setTempo(60);
    clock.restart();
    auto first = run(clock, 48000, 480);   // beat 0 at 0
    CHECK(first.size() == 1);
    clock.setTempo(120);                    // now at beat 1: next clicks every 24000 samples
    auto second = run(clock, 48000, 480);
    CHECK(second.size() == 2 && second[0].sample == 0 && second[1].sample == 24000);

    BeatClock::Click buf[2];
    clock.setTempo(0);
    CHECK(clock.process(512, buf, 2) == 0);
    clock.setTempo(400);
    clock.setSubdivision(8);
    clock.restart();
    CHECK(clock.process(48000, buf, 2) == 2);  // never writes more than asked

    clock.setBeatsPerBar(0);
    CHECK(clock.getBeatsPerBar() == 1);
    clock.setSubdivision(99);
    CHECK(clock.getSubdivision() == 8);
}

// T-103: 6/8 at 60 quarter bpm: six eighths a bar (three quarters), an eighth every half second
static void testSixEight()
{
    BeatClock clock;
    clock.setSampleRate(48000);
    clock.setTempo(60);
    clock.setBeatsPerBar(6);
    clock.setNoteValue(8);
    clock.setSubdivision(1);   // too coarse for eighths: clicks every eighth anyway
    CHECK(clock.getEffectiveSubdivision() == 2);
    CHECK(clock.getBarLength() == 3.0);
    clock.restart();
    auto seen = run(clock, 6 * 48000, 333);   // two bars
    CHECK(seen.size() == 12);
    if (seen.size() != 12) return;
    for (int i = 0; i < 12; ++i) {
        CHECK(seen[(size_t) i].sample == (int64_t) i * 24000);
        CHECK(seen[(size_t) i].click.beatInBar == i % 6);
        CHECK(seen[(size_t) i].click.kind == (i % 6 == 0 ? BeatClock::Click::Bar : BeatClock::Click::Beat));
    }
    // twice as fast as 6/4 at the same tempo
    BeatClock four;
    four.setSampleRate(48000); four.setTempo(60); four.setBeatsPerBar(6); four.restart();
    CHECK(run(four, 6 * 48000, 333).size() == 6);

    // sixteenths in 6/8: Beat, Sub, Beat, Sub ...
    clock.setSubdivision(4);
    clock.restart();
    auto sixteenths = run(clock, 3 * 48000, 512);
    CHECK(sixteenths.size() == 12);
    if (sixteenths.size() == 12) {
        CHECK(sixteenths[1].click.kind == BeatClock::Click::Sub && sixteenths[2].click.kind == BeatClock::Click::Beat);
        CHECK(sixteenths[2].click.beatInBar == 1 && sixteenths[3].click.beatInBar == 1);
    }

    // a one-bar count-in in 6/8 is three quarters
    clock.setSubdivision(2);
    clock.setCountInBars(1);
    clock.restart();
    CHECK(clock.getCountInRemaining() == 3.0);
    auto counted = run(clock, 6 * 48000, 256);
    CHECK(counted.size() == 12 && counted[5].click.countIn && !counted[6].click.countIn && counted[6].click.kind == BeatClock::Click::Bar);
}

// 7/8 with triplets: 3.5 quarters a bar, the triplet grid starts again on every bar line
static void testSevenEightTriplets()
{
    for (int block : { 1, 64, 4096 }) {
        BeatClock clock;
        clock.setSampleRate(48000);
        clock.setTempo(60);
        clock.setBeatsPerBar(7);
        clock.setNoteValue(8);
        clock.setSubdivision(3);
        clock.restart();
        auto seen = run(clock, 7 * 48000, block);   // two bars of 3.5 s
        // QA T-103: triplets in /8 split each eighth in three: 21 clicks a bar, every eighth counted
        CHECK(seen.size() == 42);
        if (seen.size() != 42) continue;
        CHECK(seen[0].click.kind == BeatClock::Click::Bar && seen[21].click.kind == BeatClock::Click::Bar);
        CHECK(seen[21].sample == 3 * 48000 + 24000);   // the second bar line
        for (int e = 1; e < 7; ++e)
            CHECK(seen[(size_t) (3 * e)].click.kind == BeatClock::Click::Beat && seen[(size_t) (3 * e)].click.beatInBar == e);
        CHECK(seen[1].click.kind == BeatClock::Click::Sub && seen[2].click.kind == BeatClock::Click::Sub);
        CHECK(seen[3].sample == 24000);   // eighth 2 at half a second (60 bpm)
    }
}

// x/16: a sixteenth per counted beat
static void testSixteenths()
{
    BeatClock clock;
    clock.setSampleRate(48000);
    clock.setTempo(60);
    clock.setBeatsPerBar(5);
    clock.setNoteValue(16);
    clock.setSubdivision(2);
    CHECK(clock.getEffectiveSubdivision() == 4);
    CHECK(clock.getBarLength() == 1.25);
    clock.restart();
    auto seen = run(clock, 48000 * 5 / 2, 100);   // two bars
    CHECK(seen.size() == 10);
    if (seen.size() == 10) CHECK(seen[5].click.kind == BeatClock::Click::Bar && seen[5].sample == 60000);
    clock.setNoteValue(3);
    CHECK(clock.getNoteValue() == 4);
}

void runBeatClockTests()
{
    testBasicBeats();
    testBarsAndSubdivisions();
    testCountIn();
    testNoDriftOverAnHour();
    testBlockSizesAgree();
    testTempoChangeAndLimits();
    testSixEight();
    testSevenEightTriplets();
    testSixteenths();
    // every division lands a click on every counted beat
    for (int nv : { 4, 8, 16 })
        for (int sub = 1; sub <= 4; ++sub) {
            const int eff = BeatClock::effectiveSubdivision(sub, nv);
            CHECK(eff % (nv / 4 > 0 ? nv / 4 : 1) == 0 && eff % sub == 0);
        }
    CHECK(BeatClock::effectiveSubdivision(3, 8) == 6 && BeatClock::effectiveSubdivision(4, 8) == 4 && BeatClock::effectiveSubdivision(1, 8) == 2);
    CHECK(BeatClock::effectiveSubdivision(3, 4) == 3 && BeatClock::effectiveSubdivision(3, 16) == 12);
}
