// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#include "TinCanTuning.h"

#include <cmath>

namespace TinCan {
namespace StringGuide {

const std::vector<Instrument> & instruments()
{
    static const std::vector<Instrument> list = {
        { "free",      "Free tuning (any note)", {}, {} },
        { "guitar",    "Guitar",                 { 40, 45, 50, 55, 59, 64 }, { 6, 5, 4, 3, 2, 1 } },
        { "guitarDropD","Guitar, drop D",        { 38, 45, 50, 55, 59, 64 }, { 6, 5, 4, 3, 2, 1 } },
        { "bass4",     "Bass (4 strings)",       { 28, 33, 38, 43 },         { 4, 3, 2, 1 } },
        { "bass5",     "Bass (5 strings)",       { 23, 28, 33, 38, 43 },     { 5, 4, 3, 2, 1 } },
        { "ukulele",   "Ukulele",                { 67, 60, 64, 69 },         { 4, 3, 2, 1 } },
        { "violin",    "Violin",                 { 55, 62, 69, 76 },         { 4, 3, 2, 1 } },
        { "viola",     "Viola",                  { 48, 55, 62, 69 },         { 4, 3, 2, 1 } },
        { "cello",     "Cello",                  { 36, 43, 50, 57 },         { 4, 3, 2, 1 } },
        { "doublebass","Double bass",            { 28, 33, 38, 43 },         { 4, 3, 2, 1 } },
        { "mandolin",  "Mandolin",               { 55, 62, 69, 76 },         { 4, 3, 2, 1 } },
        { "banjo",     "Banjo (5 strings, open G)", { 67, 50, 55, 59, 62 },  { 5, 4, 3, 2, 1 } },
    };
    return list;
}

const Instrument * findInstrument(const std::string & id)
{
    for (auto & i : instruments()) if (i.id == id) return &i;
    return nullptr;
}

uint32_t stringColour(int index)
{
    static const uint32_t colours[] = {
        0xfff5d046,   // yellow
        0xffff5a5f,   // red
        0xff4aa8ff,   // blue
        0xff5cd17a,   // green
        0xffb38cff,   // purple
        0xffff9a3c,   // orange
        0xffff7ac6,   // pink
        0xff3fd6c8,   // teal
    };
    const int n = (int) (sizeof(colours) / sizeof(colours[0]));
    return colours[((index % n) + n) % n];
}

Guide guide(double p, const std::vector<int> & strings)
{
    Guide g;
    if (strings.empty() || !std::isfinite(p)) return g;
    int nearest = -1, below = -1, above = -1;
    double nearestDist = 1e9;
    for (int i = 0; i < (int) strings.size(); ++i) {
        const double s = strings[(size_t) i];
        const double d = std::abs(p - s);
        if (d < nearestDist) { nearestDist = d; nearest = i; }
        if (s < p && (below < 0 || s > strings[(size_t) below])) below = i;
        if (s > p && (above < 0 || s < strings[(size_t) above])) above = i;
    }
    // the zone: within half a semitone (the nearest semitone is that string's note)
    if (nearestDist <= 0.5) {
        g.zone = nearest;
        g.cents = (p - strings[(size_t) nearest]) * 100.0;
        return g;
    }
    const double dBelow = below >= 0 ? p - strings[(size_t) below] : 1e9;
    const double dAbove = above >= 0 ? strings[(size_t) above] - p : 1e9;
    const double close = 2.0;   // a whole tone
    const double tie = 0.05;
    if (std::min(dBelow, dAbove) <= close && std::abs(dBelow - dAbove) > tie) {
        if (dBelow < dAbove) g.left = below; else g.right = above;
        return g;
    }
    g.left = below;
    g.right = above;
    return g;
}

}
}
