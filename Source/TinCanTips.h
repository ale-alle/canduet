// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#pragma once

#include "JuceHeader.h"

// One tooltip look for the whole app (T-099, owner 2026-11-30): after a 1 s pause, drawn on the top
// layer (over every window, web page and docked tool), right over the button or the mouse.
//
// - Components: the app's TooltipWindow (SonobusPluginEditor) is a top-level window with a 1 s delay,
//   and SonoLookAndFeel::getTooltipBounds puts the tip just above the mouse.
// - Web pages can't draw over native windows, so they don't draw tips themselves: each page waits
//   1 s on a button, then posts {"t":"tip","text","x","y","w","h"} (the button's box in CSS pixels)
//   and {"t":"tip"} to hide it; handleTipMessage draws it here, just above the button.
namespace TinCan {

constexpr int tooltipDelayMs = 1000;

// true if the message was a tip message (shown or hidden); browser: the WebBrowserComponent it came from
bool handleTipMessage(WebBrowserComponent & browser, const var & message);

// hides a web page's tip (its page went away, a window closed)
void hideWebTip();

// development aid (T-099): with TINCAN_AUDIT_TIPS set, every button and list on screen without a
// tooltip is written to tip-audit.txt in the settings folder (one line each, kept across runs)
void auditTooltipsIfAsked(const File & settingsFolder);

}
