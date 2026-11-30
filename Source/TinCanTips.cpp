// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#include "TinCanTips.h"

namespace TinCan {

namespace {

// a tip for a button in a web page: top-level, always on top, never takes the mouse or the keyboard
class WebTipWindow : public Component, private Timer, public DeletedAtShutdown
{
public:
    static WebTipWindow & get()
    {
        static WebTipWindow * instance = nullptr;
        if (instance == nullptr) instance = new WebTipWindow(&instance);
        return *instance;
    }

    void show(Rectangle<int> buttonOnScreen, const String & newText)
    {
        text = newText;
        button = buttonOnScreen;
        auto & lf = getLookAndFeel();
        const auto * display = Desktop::getInstance().getDisplays().getDisplayForRect(buttonOnScreen);
        const auto area = display != nullptr ? display->userArea : Rectangle<int>(0, 0, 4000, 4000);
        // the same place a component's tip goes: centred, just above the point (here the button's top)
        setBounds(lf.getTooltipBounds(text, { buttonOnScreen.getCentreX(), buttonOnScreen.getY() }, area));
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
    explicit WebTipWindow(WebTipWindow ** owner_) : owner(owner_)
    {
        setInterceptsMouseClicks(false, false);
        setWantsKeyboardFocus(false);
        setOpaque(false);
    }
    ~WebTipWindow() override { if (owner != nullptr) *owner = nullptr; }

    void timerCallback() override
    {
        // the pointer left the button (a missed hide message, the window moved or closed): hide
        // (TINCAN_TIP_HOLD: development aid for scripted checks, whose pointer isn't the real one)
        static const bool hold = SystemStats::getEnvironmentVariable("TINCAN_TIP_HOLD", {}).isNotEmpty();
        const auto mouse = Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt();
        if (!hold && !button.expanded(6).contains(mouse)) hide();
    }

    WebTipWindow ** owner;
    String text;
    Rectangle<int> button;
};

}

bool handleTipMessage(WebBrowserComponent & browser, const var & m)
{
    if (m.getProperty("t", var()).toString() != "tip") return false;
    const String text = m.getProperty("text", var()).toString().trim().substring(0, 300);
    if (text.isEmpty() || !browser.isShowing()) { hideWebTip(); return true; }
    const double x = m.getProperty("x", var(0.0)), y = m.getProperty("y", var(0.0));
    const double w = m.getProperty("w", var(0.0)), h = m.getProperty("h", var(0.0));
    if (!(std::isfinite(x) && std::isfinite(y) && std::isfinite(w) && std::isfinite(h)) || w < 0 || h < 0 || w > 10000 || h > 10000) return true;
    // CSS pixels -> the component's pixels (the page may be zoomed out, T-098) -> the screen
    const double zoom = browser.getZoomFactor();
    const auto topLeft = browser.localPointToGlobal(Point<float>((float) (x * zoom), (float) (y * zoom)));
    const auto bottomRight = browser.localPointToGlobal(Point<float>((float) ((x + w) * zoom), (float) ((y + h) * zoom)));
    WebTipWindow::get().show(Rectangle<float>(topLeft, bottomRight).getSmallestIntegerContainer(), text);
    return true;
}

void hideWebTip()
{
    WebTipWindow::get().hide();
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
