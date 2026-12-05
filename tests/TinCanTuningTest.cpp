// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#include "TinCanTest.h"
#include "../Source/TinCanTuning.h"

#include <set>

using namespace TinCan::StringGuide;

static void testGuitarGuide()
{
    const auto * gtr = findInstrument("guitar");
    CHECK(gtr != nullptr);
    if (!gtr) return;
    const auto & s = gtr->strings;   // E2 A2 D3 G3 B3 E4 = 40 45 50 55 59 64

    // on E2, a little sharp: E2's zone, no arrows
    auto g = guide(40.12, s);
    CHECK(g.zone == 0 && g.left < 0 && g.right < 0 && g.cents > 11.9 && g.cents < 12.1);
    // half a semitone flat of A2 is still A2's zone
    CHECK(guide(44.5, s).zone == 1);
    // F2 (one semitone over E2): only the arrow back to E2 (left)
    g = guide(41.0, s);
    CHECK(g.zone < 0 && g.left == 0 && g.right < 0);
    // F#2 (a whole tone over E2): still only E2
    g = guide(42.0, s);
    CHECK(g.left == 0 && g.right < 0);
    // G#2 (a semitone under A2): only the right arrow, A2
    g = guide(44.0, s);
    CHECK(g.left < 0 && g.right == 1);
    // exactly between B3 and E4 is closer than a whole tone to neither... 61.5: 2.5 from both: both arrows
    g = guide(61.5, s);
    CHECK(g.left == 4 && g.right == 5);
    // below the lowest string: only the right arrow, to E2
    g = guide(30.0, s);
    CHECK(g.left < 0 && g.right == 0);
    g = guide(38.5, s);   // 1.5 under E2
    CHECK(g.left < 0 && g.right == 0);
    // above the highest: only the left one
    g = guide(80.0, s);
    CHECK(g.left == 5 && g.right < 0);
}

static void testWideGapBothArrows()
{
    // cello C2 G2 D3 A3: a fifth apart; the middle of a fifth (3.5 from both) shows both
    const auto * c = findInstrument("cello");
    CHECK(c != nullptr);
    if (!c) return;
    auto g = guide(39.5, c->strings);
    CHECK(g.left == 0 && g.right == 1 && g.zone < 0);
    // 2.4 over C2 (more than a whole tone from both): both
    g = guide(38.4, c->strings);
    CHECK(g.left == 0 && g.right == 1);
}

static void testUnorderedStrings()
{
    // ukulele's high G is listed first; below/above still go by pitch
    const auto * u = findInstrument("ukulele");
    CHECK(u != nullptr);
    if (!u) return;
    auto g = guide(62.0, u->strings);   // D4: C4 (index 1) and E4 (index 2) both a whole tone away
    CHECK(g.left == 1 && g.right == 2);
    g = guide(67.2, u->strings);
    CHECK(g.zone == 0);
    g = guide(65.0, u->strings);   // F4: a semitone over E4
    CHECK(g.left == 2 && g.right < 0);
}

static void testPresetsAndColours()
{
    CHECK(instruments().size() >= 10);
    CHECK(instruments()[0].id == "free" && instruments()[0].strings.empty());
    CHECK(guide(50.0, {}).zone < 0 && guide(50.0, {}).left < 0);
    for (auto & i : instruments()) {
        CHECK(i.strings.size() == i.numbers.size());
        std::set<int> unique(i.strings.begin(), i.strings.end());
        CHECK(unique.size() == i.strings.size());
        for (int n : i.strings) CHECK(n >= 23 && n <= 84);   // inside the tuner's range (B0 ...)
    }
    std::set<uint32_t> colours;
    for (int k = 0; k < 8; ++k) colours.insert(stringColour(k));
    CHECK(colours.size() == 8);
    CHECK(stringColour(0) == stringColour(8));
    CHECK(findInstrument("nope") == nullptr);
}

void runTuningTests()
{
    testGuitarGuide();
    testWideGapBothArrows();
    testUnorderedStrings();
    testPresetsAndColours();
}
