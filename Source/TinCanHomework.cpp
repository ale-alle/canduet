// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
// Copyright (C) 2026 Tin Can Studios

#include "TinCanHomework.h"
#include "TinCanTips.h"
#include "TinCanDock.h"
#include "TinCanJoin.h"
#include "TinCanTheme.h"
#include "TinCanVideo.h"
#include "TinCanScore.h"

namespace TinCan {

// stays on the site; any other link opens in the normal browser
class HomeworkPanel::Browser : public WebBrowserComponent
{
public:
    Browser(const Options & options, const String & origin_, std::function<void(const var &)> openInScore_)
        : WebBrowserComponent(options), origin(origin_), openInScore(std::move(openInScore_)) {}

    bool pageAboutToLoad(const String & newURL) override
    {
        if (newURL.startsWith(origin + "/") || newURL == origin || newURL == "about:blank") return true;
        if (newURL.startsWithIgnoreCase("https://")) URL(newURL).launchInDefaultBrowser();
        return false;
    }
    void newWindowAttemptingToLoad(const String & newURL) override
    {
        if (newURL.startsWithIgnoreCase("https://")) URL(newURL).launchInDefaultBrowser();
    }

    // the site's tips (T-099): only from the site's own pages, small messages
    void webMessageReceived(const String & sourceURL, const String & message) override
    {
        if (!(sourceURL.startsWith(origin + "/") || sourceURL == origin) || message.length() > 4096) return;
        var m;
        if (JSON::parse(message, m).failed() || !m.isObject()) return;
        if (TinCan::handleTipMessage(*this, m)) return;
        // T-095: Open on a library piece (the Library or an assignment)
        if (m.getProperty("t", var()).toString() == "piece" && openInScore) {
            auto piece = checkLibraryPiece(m);
            // later, not now: showing the Score can dock it in this panel's place, which closes the
            // panel and this browser while we're still in its callback (QA T-095)
            if (piece.isObject()) MessageManager::callAsync([fn = openInScore, piece] { fn(piece); });
        }
    }

private:
    String origin;
    std::function<void(const var &)> openInScore;
};

static String originOf(const String & url)
{
    const auto scheme = url.upToFirstOccurrenceOf("://", true, false);
    const auto rest = url.fromFirstOccurrenceOf("://", false, false);
    return scheme + rest.upToFirstOccurrenceOf("/", false, false);
}

HomeworkPanel::HomeworkPanel(SummaryHooks summaryHooks, int64 lessonStartMs, std::function<void(const var &)> openInScore)
{
    const auto base = getApiBase().trimCharactersAtEnd("/");
    homeworkUrl = base + "/homework?app=canduet" + (lessonStartMs > 0 ? "&starts=" + String(lessonStartMs) : String());
    libraryUrl = base + "/library?app=canduet";

    auto options = makeWebViewOptions();
    if (WebBrowserComponent::areOptionsSupported(options)) {
        browser = std::make_unique<Browser>(options, originOf(base), openInScore);
        browser->setFitSize(340, 360);   // T-098
        addChildComponent(browser.get());
        libraryBrowser = std::make_unique<Browser>(options, originOf(base), openInScore);
        libraryBrowser->setFitSize(340, 360);
        addChildComponent(libraryBrowser.get());
    }
    noBrowser.setText(TRANS("Homework and the library need Microsoft Edge WebView2, which isn't installed on this computer. "
                            "You can see it on My lessons at tincanstudios.ca."), dontSendNotification);
    noBrowser.setJustificationType(Justification::centred);
    noBrowser.setColour(Label::textColourId, TinCanTheme::muted);
    addChildComponent(noBrowser);

    recordings = std::make_unique<SummariesPanel>(std::move(summaryHooks));
    // its icons stop before the dock icons; they start after the section icons (set below)
    recordings->getProperties().set("railRight", DockHolder::cornerWidth);
    addChildComponent(recordings.get());

    sections.setOptions({ { 0, Icons::homework(), {}, {}, TRANS("Homework") },
                          { 1, Icons::recording(), {}, {}, TRANS("Recordings and highlights from this computer") },
                          { 2, Icons::library(), {}, {}, TRANS("School library: pieces to open in the Score") } }, 0);
    sections.setAlwaysOpen(true);
    recordings->getProperties().set("railLeft", 8 + sections.getOpenWidth() + 14);
    sections.onChange = [this](int id) { showSection(id); };
    addAndMakeVisible(sections);
    showSection(0);
}

HomeworkPanel::~HomeworkPanel() = default;

void HomeworkPanel::showSection(int index)
{
    sections.setSelected(index);
    const bool hw = index == 0, lib = index == 2, web = hw || lib;
    if (hw && browser && !loaded) { browser->goToURL(homeworkUrl); loaded = true; }
    if (lib && libraryBrowser && !libraryLoaded) { libraryBrowser->goToURL(libraryUrl); libraryLoaded = true; }
    if (browser) browser->setVisible(hw);
    if (libraryBrowser) libraryBrowser->setVisible(lib);
    noBrowser.setVisible(web && !browser);
    recordings->setVisible(!web);
    if (!web) recordings->refresh();
    sections.toFront(false);
}

void HomeworkPanel::showHomework() { showSection(0); }

void HomeworkPanel::showRecordings(const File & select)
{
    showSection(1);
    recordings->refresh(select);
}

void HomeworkPanel::showLibrary() { showSection(2); }

void HomeworkPanel::refreshRecordings() { recordings->refresh(); }

void HomeworkPanel::paint(Graphics & g)
{
    g.fillAll(TinCanTheme::surface);
    g.setColour(TinCanTheme::line);
    g.fillRect(0, ToolRail::height - 1, getWidth(), 1);
}

void HomeworkPanel::resized()
{
    const int d = IconCircle::size + 4;
    sections.setBounds(8, (ToolRail::height - d) / 2, sections.getOpenWidth(), d);
    recordings->setBounds(getLocalBounds());
    auto below = getLocalBounds().withTrimmedTop(ToolRail::height);
    if (browser) browser->setBounds(below);
    if (libraryBrowser) libraryBrowser->setBounds(below);
    noBrowser.setBounds(below.reduced(24));
    sections.toFront(false);
}

}
