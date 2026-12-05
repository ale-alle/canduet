// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#include "TinCanBeatClock.h"

#include <cmath>

namespace TinCan {

void BeatClock::restart()
{
    position = 0.0;
    countInBeats = (double) countInBars * getBarLength();
}

void BeatClock::setPosition(double beat)
{
    position = beat;
    countInBeats = 0.0;
}

double BeatClock::getCountInRemaining() const
{
    return position < countInBeats ? countInBeats - position : 0.0;
}

static int64_t floorDiv(int64_t a, int64_t b)
{
    int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
    return q;
}

int BeatClock::process(int nframes, Click * clicks, int maxClicks)
{
    if (nframes <= 0 || tempo <= 0.0) return 0;

    const double beatsPerSample = tempo / (60.0 * sampleRate);
    const double start = position;
    const double end = start + nframes * beatsPerSample;

    // A grid point belongs to the block holding its nearest sample, i.e. positions in
    // [start - half a sample, end - half a sample). Consecutive blocks share that boundary, so no
    // click is played twice or skipped.
    const double half = 0.5 * beatsPerSample;
    const double from = start - half;
    const double to = end - half;

    // Whole numbers of ticks, so every grid point is one exact division (T-103). A tick is
    // 1/(sub * noteValue) of a quarter: a click every noteValue ticks, a counted beat every 4 * sub
    // ticks, a bar every 4 * beatsPerBar * sub ticks. In 4/4 a click at tick t is (4k)/(4 sub), the
    // same double as k/sub before time signatures.
    const int64_t sub = getEffectiveSubdivision();
    const int64_t perQuarter = sub * noteValue;
    const int64_t step = noteValue;
    const int64_t beatTicks = 4 * sub;
    const int64_t barTicks = 4 * (int64_t) beatsPerBar * sub;
    const int64_t countInTicks = (int64_t) countInBars * barTicks;
    const double countInQuarters = countInBeats;

    const int64_t fromTick = (int64_t) std::floor(from * (double) perQuarter);
    int64_t bar = floorDiv(fromTick, barTicks);
    int64_t local = fromTick - bar * barTicks;
    local = ((local + step - 1) / step) * step;   // the first grid point at or after it (local >= 0)

    int count = 0;
    while (count < maxClicks) {
        if (local >= barTicks) { ++bar; local = 0; }
        const int64_t t = bar * barTicks + local;
        const double beat = (double) t / (double) perQuarter;
        if (beat < from) { local += step; continue; }
        if (beat >= to) break;

        int offset = (int) std::floor((beat - from) / beatsPerSample);
        if (offset < 0) offset = 0;
        if (offset >= nframes) offset = nframes - 1;

        Click & c = clicks[count++];
        c.offset = offset;
        const bool onBeat = local % beatTicks == 0;
        // the count-in is whole bars from 0 (restart), so it ends on a bar line
        c.countIn = countInQuarters > 0.0 && beat < countInQuarters && t < countInTicks;
        c.beatInBar = (int) (local / beatTicks);
        if (!onBeat) c.kind = Click::Sub;
        else if (c.beatInBar == 0 && beatsPerBar > 1) c.kind = Click::Bar;
        else c.kind = Click::Beat;
        local += step;
    }

    position = end;
    return count;
}

}
