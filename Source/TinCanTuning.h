// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#pragma once

#include <cstdint>
#include <string>
#include <vector>

// The tuner's guide (T-103, owner 2026-12-05): each instrument's open strings, a colour for each, and
// which way to go from the note being played. No JUCE (unit tested in tests/TinCanTuningTest.cpp).
//
// Owner's rules, in semitones from the strings (a played pitch p, fractional MIDI note):
//  - within half a semitone of a string's note: that string's zone. No arrows; the tuning bar takes
//    that string's colour and the needle shows the cents.
//  - otherwise, within a whole tone (2 semitones) of the nearest string: one arrow, towards it.
//  - otherwise an arrow towards the nearest string below (pointing left) and above (pointing right),
//    each in its string's colour and labelled with its note. Below the lowest string only the right
//    arrow, above the highest only the left one. (Both just as near: both arrows.)
//  - a note that's no string's note leaves the bar neutral.
namespace TinCan {
namespace StringGuide {

struct Instrument
{
    std::string id, name;
    // the open strings in the order players number them (string 1 first is the highest on guitar)
    std::vector<int> strings;     // MIDI notes, low string first as players list them (E2 A2 D3 ...)
    std::vector<int> numbers;     // the string number shown beside each (guitar: 6 5 4 3 2 1)
};

// "free" (no strings, chromatic) first, then the instruments
const std::vector<Instrument> & instruments();
const Instrument * findInstrument(const std::string & id);

// one colour per string in the order given (ARGB), the same for every instrument: yellow, red,
// blue, green, purple, orange, pink, teal
uint32_t stringColour(int index);

struct Guide
{
    int zone = -1;            // index into strings when within half a semitone of one, else -1
    double cents = 0.0;       // from the zone's note (when zone >= 0)
    int left = -1, right = -1;// strings to show arrows for (left: lower, right: higher), -1 none
};

// p: the played pitch as a fractional MIDI note; strings: the instrument's notes (any order)
Guide guide(double p, const std::vector<int> & strings);

}
}
