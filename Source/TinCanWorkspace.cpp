// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#include "TinCanWorkspace.h"
#include "TinCanTips.h"
#include "TinCanPaths.h"
#include "TinCanTheme.h"
#include "TinCanVideo.h"
#include "BinaryData.h"

namespace TinCan {

String getWorkspacePageURL(const String & displayName, bool teacher)
{
    auto dev = SystemStats::getEnvironmentVariable("TINCAN_WORKSPACE_PAGE", {}).trim();
    File index;
    if (dev.isNotEmpty() && File::isAbsolutePath(dev) && File(dev).getChildFile("index.html").existsAsFile()) {
        index = File(dev).getChildFile("index.html");
    }
    else {
        auto folder = TinCan::getDataFolder().getChildFile("workspace");
        folder.createDirectory();
        const struct { const char * name; const char * data; int size; } files[] = {
            { "index.html", BinaryData::index_html, BinaryData::index_htmlSize },
            { "workspace-model.js", BinaryData::workspacemodel_js, BinaryData::workspacemodel_jsSize },
            { "workspace-sync.js", BinaryData::workspacesync_js, BinaryData::workspacesync_jsSize },
            { "workspace-ui.js", BinaryData::workspaceui_js, BinaryData::workspaceui_jsSize },
        };
        for (auto & f : files) {
            folder.getChildFile(f.name).replaceWithData(f.data, (size_t) f.size);
        }
        index = folder.getChildFile("index.html");
    }
    // the fragment stays on this computer; the page reads role and name from it
    return URL(index).toString(false) + (teacher ? "#role=teacher&name=" : "#role=student&name=")
        + URL::addEscapeChars(displayName.substring(0, 80), true);
}

#if JUCE_WEB_BROWSER && JUCE_USE_WIN_WEBVIEW2

namespace {

// Stays on the workspace page; links and new windows never open.
class WorkspaceBrowser : public WebBrowserComponent
{
public:
    WorkspaceBrowser(const Options & options, const String & page_, std::function<void(const var &)> onMessage_)
        : WebBrowserComponent(options), page(page_), onMessage(std::move(onMessage_)) {}

    bool pageAboutToLoad(const String & newURL) override
    {
        return newURL.upToFirstOccurrenceOf("#", false, false) == page || newURL == "about:blank";
    }

    void newWindowAttemptingToLoad(const String &) override {}

    void webMessageReceived(const String & sourceURL, const String & message) override
    {
        if (sourceURL.upToFirstOccurrenceOf("#", false, false) != page || message.length() > kBoardMaxPayload + 200) return;
        var m;
        if (JSON::parse(message, m).failed() || !m.isObject()) return;
        if (TinCan::handleTipMessage(*this, m)) return;   // T-099
        if (onMessage) onMessage(m);
    }

private:
    String page;
    std::function<void(const var &)> onMessage;
};

}

WorkspaceWindow::WorkspaceWindow(const String & displayName, Hooks h)
    : DockableWindow(TRANS("Board"), 1200, 800), hooks(std::move(h))
{
    auto options = makeWebViewOptions();
    if (WebBrowserComponent::areOptionsSupported(options)) {
        auto url = getWorkspacePageURL(displayName, hooks.teacher);
        auto b = std::make_unique<WorkspaceBrowser>(options, url.upToFirstOccurrenceOf("#", false, false),
                                                    [this](const var & m) { handleMessage(m); });
        b->setFitSize(760, 480);   // T-098
        b->goToURL(url);
        browser = b.get();
        setBody(std::move(b));
        getHolder().setControlsInBody([this](bool docked, bool canDock) { postDock(docked, canDock); });
    }
    else {
        auto label = std::make_unique<Label>(String(), TRANS("The workspace needs Microsoft Edge WebView2, which isn't installed on this computer."));
        label->setJustificationType(Justification::centred);
        setBody(std::move(label));
    }
}

void WorkspaceWindow::handleMessage(const var & m)
{
    const auto type = m.getProperty("t", var()).toString();
    if (type == "ready") {
        ready = true;
        postDock(getHolder().isDocked(), getHolder().canDockIn());
        lastPeers = -1;
        postLesson();
        if (hooks.shared) startTimer(2000);
    }
    else if (type == "peer") {
        // one message of the page's sharing (T-103), with my role in front (the receiver's app
        // uses it only when it isn't the teacher itself)
        const auto d = m.getProperty("d", var()).toString();
        if (hooks.shared && hooks.sendToPeers && d.isNotEmpty() && d.length() <= kBoardMaxPayload - 2)
            hooks.sendToPeers(String(hooks.teacher ? "T|" : "S|") + d);
    }
    else if (type == "dockToggle") getHolder().requestToggleDock();
    else if (type == "dockClose") {
        if (getHolder().isDocked()) getHolder().requestClose();
        else closeButtonPressed();
    }
}

void WorkspaceWindow::receive(const String & from, const String & payload)
{
    if (browser == nullptr || !ready || !hooks.shared) return;   // a page opened later asks for the board
    if (payload.length() < 3 || payload.length() > kBoardMaxPayload || payload[1] != '|') return;
    // the teacher's app treats everyone else as a student. A student's app believes the sender only
    // in a one-to-one lesson, where the other person is the teacher (QA T-103: in a group a student
    // could claim it; until the lesson server says who the teacher is, everyone is a student there)
    const bool fromTeacher = !hooks.teacher && payload[0] == 'T' && hooks.peerCount && hooks.peerCount() == 1;
    DynamicObject::Ptr m = new DynamicObject();
    m->setProperty("t", "peer");
    m->setProperty("from", from.substring(0, 80));
    m->setProperty("role", fromTeacher ? "teacher" : "student");
    m->setProperty("d", payload.substring(2));
    browser->postWebMessage(JSON::toString(var(m.get()), true));
}

void WorkspaceWindow::postLesson()
{
    if (browser == nullptr || !ready) return;
    const int peers = hooks.peerCount ? hooks.peerCount() : 0;
    if (peers == lastPeers) return;
    lastPeers = peers;
    DynamicObject::Ptr m = new DynamicObject();
    m->setProperty("t", "lesson");
    m->setProperty("shared", hooks.shared);
    m->setProperty("peers", peers);
    browser->postWebMessage(JSON::toString(var(m.get()), true));
}

void WorkspaceWindow::timerCallback()
{
    postLesson();
}

void WorkspaceWindow::postDock(bool docked, bool canDock)
{
    if (browser == nullptr || !ready) return;
    DynamicObject::Ptr m = new DynamicObject();
    m->setProperty("t", "dock");
    m->setProperty("docked", docked);
    m->setProperty("canDock", canDock);
    browser->postWebMessage(JSON::toString(var(m.get()), true));
}

#else

WorkspaceWindow::WorkspaceWindow(const String &, Hooks h)
    : DockableWindow(TRANS("Board"), 480, 240), hooks(std::move(h))
{
    auto label = std::make_unique<Label>(String(), TRANS("The workspace isn't available in this build."));
    label->setJustificationType(Justification::centred);
    setBody(std::move(label));
}

void WorkspaceWindow::handleMessage(const var &) {}
void WorkspaceWindow::postDock(bool, bool) {}
void WorkspaceWindow::receive(const String &, const String &) {}
void WorkspaceWindow::postLesson() {}
void WorkspaceWindow::timerCallback() {}

#endif

WorkspaceWindow::~WorkspaceWindow() { stopTimer(); }

}
