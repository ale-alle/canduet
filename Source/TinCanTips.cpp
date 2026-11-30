// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#include "TinCanTips.h"

namespace TinCan {

namespace {

// TINCAN_TIP_HOLD: development aid for scripted checks, whose pointer isn't the real one and whose
// terminal is the app in front: tips stay up and show anyway
bool holdForChecks() { static const bool hold = SystemStats::getEnvironmentVariable("TINCAN_TIP_HOLD", {}).isNotEmpty(); return hold; }
bool inFront() { return holdForChecks() || Process::isForegroundProcess(); }

// a tip for a button in a web page: top-level, always on top, never takes the mouse or the keyboard
class WebTipWindow : public Component, private Timer, public DeletedAtShutdown
{
public:
    // nullptr once the app is shutting down (it isn't made again then, QA T-099 L10)
    static WebTipWindow * get(bool create = true)
    {
        if (instance == nullptr && create && !shutDown) instance = new WebTipWindow();
        return instance;
    }

    void show(Component & from, Rectangle<int> buttonOnScreen, const String & newText)
    {
        source = &from;
        text = newText;
        button = buttonOnScreen;
        auto & lf = getLookAndFeel();
        const auto * display = Desktop::getInstance().getDisplays().getDisplayForRect(buttonOnScreen);
        const auto area = display != nullptr ? display->userArea : Rectangle<int>(0, 0, 4000, 4000);
        // the same place a component's tip goes: centred, just above the button; if there's no room
        // above, just below the button, not over it (QA T-099 L5)
        auto b = lf.getTooltipBounds(text, { buttonOnScreen.getCentreX(), buttonOnScreen.getY() }, area);
        if (b.getBottom() > buttonOnScreen.getY()) b.setY(jmin(buttonOnScreen.getBottom() + 6, area.getBottom() - b.getHeight()));
        setBounds(b);
        if (!isOnDesktop()) {
            addToDesktop(ComponentPeer::windowHasDropShadow | ComponentPeer::windowIsTemporary
                         | ComponentPeer::windowIgnoresKeyPresses | ComponentPeer::windowIgnoresMouseClicks);
        }
        setAlwaysOnTop(true);
        setVisible(true);
        toFront(false);
        repaint();
        startTimer(100);
    }

    void hide()
    {
        stopTimer();
        setVisible(false);
    }

    void paint(Graphics & g) override
    {
        getLookAndFeel().drawTooltip(g, text, getWidth(), getHeight());
    }

private:
    WebTipWindow()
    {
        setInterceptsMouseClicks(false, false);
        setWantsKeyboardFocus(false);
        setOpaque(false);
    }
    ~WebTipWindow() override { instance = nullptr; shutDown = true; }

    void timerCallback() override
    {
        // its page went away or was hidden (a lesson ended, a tool closed), or CanDuet isn't in front
        // any more: never left over another app (QA T-099 M1)
        if (source == nullptr || !source->isShowing() || !inFront()) { hide(); return; }
        // the pointer left the button (a missed hide message, the window moved or closed): hide
        const auto mouse = Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt();
        if (!holdForChecks() && !button.expanded(6).contains(mouse)) hide();
    }

    static inline WebTipWindow * instance = nullptr;
    static inline bool shutDown = false;
    Component::SafePointer<Component> source;
    String text;
    Rectangle<int> button;
};

}

bool handleTipMessage(WebBrowserComponent & browser, const var & m)
{
    if (m.getProperty("t", var()).toString() != "tip") return false;
    const String text = m.getProperty("text", var()).toString().trim().substring(0, 300);
    // only for a page that's showing, while CanDuet is the app in front (QA T-099 M1)
    if (text.isEmpty() || !browser.isShowing() || !inFront()) { hideWebTip(); return true; }
    const double x = m.getProperty("x", var(0.0)), y = m.getProperty("y", var(0.0));
    const double w = m.getProperty("w", var(0.0)), h = m.getProperty("h", var(0.0));
    if (!(std::isfinite(x) && std::isfinite(y) && std::isfinite(w) && std::isfinite(h)) || w < 0 || h < 0 || w > 10000 || h > 10000) return true;
    // CSS pixels -> the component's pixels (the page may be zoomed out, T-098) -> the screen
    const double zoom = browser.getZoomFactor();
    const auto topLeft = browser.localPointToGlobal(Point<float>((float) (x * zoom), (float) (y * zoom)));
    const auto bottomRight = browser.localPointToGlobal(Point<float>((float) ((x + w) * zoom), (float) ((y + h) * zoom)));
    // kept inside the page's own area on screen (QA T-099 L11)
    const auto rect = Rectangle<float>(topLeft, bottomRight).getSmallestIntegerContainer()
                          .getIntersection(browser.getScreenBounds().expanded(2));
    if (rect.isEmpty()) { hideWebTip(); return true; }
    if (auto * w = WebTipWindow::get()) w->show(browser, rect, text);
    return true;
}

void hideWebTip()
{
    if (auto * w = WebTipWindow::get(false)) w->hide();
}

void auditTooltipsIfAsked(const File & folder)
{
    static const bool asked = SystemStats::getEnvironmentVariable("TINCAN_AUDIT_TIPS", {}).isNotEmpty();
    static uint32 last = 0;
    if (!asked || Time::getMillisecondCounter() - last < 3000) return;
    last = Time::getMillisecondCounter();
    auto file = folder.getChildFile("tip-audit.txt");
    StringArray lines;
    lines.addLines(file.loadFileAsString());
    lines.removeEmptyStrings();
    const int before = lines.size();
    std::function<void(Component &, const String &)> walk = [&](Component & c, const String & path) {
        if (!c.isShowing()) return;
        const String here = path + " > " + (c.getName().isNotEmpty() ? c.getName() : String(typeid(c).name()).fromLastOccurrenceOf(" ", false, false));
        auto * tc = dynamic_cast<TooltipClient *>(&c);
        const bool control = dynamic_cast<Button *>(&c) != nullptr || dynamic_cast<ComboBox *>(&c) != nullptr;
        if (control && (tc == nullptr || tc->getTooltip().trim().isEmpty())) {
            String label;
            if (auto * b = dynamic_cast<Button *>(&c)) label = b->getButtonText();
            if (label.isEmpty()) label = c.getTitle();
            lines.addIfNotAlreadyThere(here + "  [" + label + "]");
        }
        for (auto * child : c.getChildren()) walk(*child, here);
    };
    for (int i = 0; i < Desktop::getInstance().getNumComponents(); ++i)
        if (auto * top = Desktop::getInstance().getComponent(i))
            walk(*top, top->getName().isNotEmpty() ? top->getName() : String("window"));
    if (lines.size() != before) file.replaceWithText(lines.joinIntoString(newLine) + newLine);
}

}
