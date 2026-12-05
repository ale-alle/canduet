// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#pragma once

#include "JuceHeader.h"
#include "TinCanDock.h"

// Tin Can lesson workspace (T-037, D-019): the page in workspace-page/ (built into the app) shown
// in WebView2. Images and whiteboards on a board, with pen, highlighter, arrows and text.
// Stage 2 (T-103): in a lesson the board is shared with everyone in it over the peer channel the
// Score uses (tag kBoardTag); pictures go as a smaller copy. See doc/TINCAN-WORKSPACE.md.
namespace TinCan {

constexpr const char * kBoardTag = "canduet-board-1";
constexpr int kBoardMaxPayload = 2800;   // one message: "T|" or "S|" (the sender's role) + the page's text

// file:// address of the workspace page. The page is written from the app's resources to
// %APPDATA%/CanDuet/workspace/ each time (so it always matches this build); the
// TINCAN_WORKSPACE_PAGE environment variable can point at a folder with index.html instead,
// for working on the page without rebuilding.
String getWorkspacePageURL(const String & displayName, bool teacher = true);

// Closing only hides the window, so the board is still there when it's opened again. In a lesson it
// can dock inside the lesson window (T-085).
class WorkspaceWindow : public DockableWindow, private Timer
{
public:
    struct Hooks
    {
        bool shared = false;     // in a lesson (not Practice): every change goes to the others
        bool teacher = true;     // my role in the lesson
        std::function<void(const String & payload)> sendToPeers;
        std::function<int()> peerCount;   // others connected now
    };
    WorkspaceWindow(const String & displayName, Hooks hooks);
    ~WorkspaceWindow() override;

    // a message with kBoardTag from someone in the lesson (on the message thread)
    void receive(const String & from, const String & payload);
    bool isShared() const { return hooks.shared; }

private:
    // the page draws the dock icons at the end of its bar (T-089) and asks for these by message
    void handleMessage(const var & message);
    void postDock(bool docked, bool canDock);
    void postLesson();
    void timerCallback() override;
    WebBrowserComponent * browser = nullptr;   // owned by the window
    bool ready = false;
    Hooks hooks;
    int lastPeers = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WorkspaceWindow)
};

}
