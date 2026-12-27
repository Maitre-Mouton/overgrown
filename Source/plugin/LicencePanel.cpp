#include "LicencePanel.h"

#include "Doodle.h"

#include <cmath>

using namespace doodle;
using overgrow::Licence;

namespace
{
/** "ends in 4F2A": enough to tell keys apart, not enough to copy one from a screenshot. */
juce::String keyHint (const juce::String& key)
{
    return "key ending in " + key.getLastCharacters (4);
}

juce::String daysLeft (double days)
{
    const int whole = static_cast<int> (std::ceil (days));
    return whole <= 1 ? juce::String ("last day") : juce::String (whole) + " days left";
}

void drawText (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area, const juce::Font& font, juce::Colour colour)
{
    juce::AttributedString s;
    s.setJustification (juce::Justification::centredLeft);
    s.setWordWrap (juce::AttributedString::byWord);
    s.append (text, font, colour);
    s.draw (g, area.toFloat());
}
} // namespace

//==============================================================================
LicenceChip::LicenceChip() : juce::Button ("licence")
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (false);
}

void LicenceChip::update (const Licence::Status& status)
{
    juce::String newText, tip;
    const bool lastWeeks = status.mode == Licence::Mode::Beta && status.daysLeft <= 30.0; // before that a beta keeps quiet
    switch (status.mode)
    {
        case Licence::Mode::Open:
        case Licence::Mode::Fresh:
        case Licence::Mode::Licensed:
            newText = kTagline;
            tip = "Overgrown is unlocked on this Mac. Click to see your key or move it to another one.";
            break;
        case Licence::Mode::Trial:
            newText = "trial: " + daysLeft (status.daysLeft);
            tip = "Free trial: everything is open. Click to buy Overgrown or to unlock it with your key.";
            break;
        case Licence::Mode::TrialOver:
            newText = "trial over: get Overgrown";
            tip = "The free trial is over. Click to buy Overgrown or to unlock it with your key.";
            break;
        case Licence::Mode::Beta:
            newText = lastWeeks ? "beta: " + daysLeft (status.daysLeft) : juce::String (kTagline);
            tip = "This beta is free, all of it, until " + status.lastDay + ".";
            break;
        case Licence::Mode::BetaOver:
            newText = "beta over: get the new one";
            tip = "This beta ended on " + status.lastDay + ". Click to get the new version.";
            break;
    }
    if (newText != text || status.mode != mode)
    {
        text = newText;
        mode = status.mode;
        pill = lastWeeks || mode == Licence::Mode::Trial || mode == Licence::Mode::TrialOver || mode == Licence::Mode::BetaOver;
        setTooltip (tip);
        repaint();
    }
}

void LicenceChip::paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    if (! pill)
    {
        // A little smaller if that's what it takes to fit.
        auto font = hand (15.0f);
        const float room = static_cast<float> (getWidth()) / juce::GlyphArrangement::getStringWidth (font, text);
        g.setColour (isMouseOver ? palette::ink : palette::inkSoft);
        g.setFont (font.withHeight (font.getHeight() * juce::jmin (1.0f, room)));
        g.drawText (text, getLocalBounds(), juce::Justification::centredLeft);
        return;
    }

    const auto font = hand (16.0f, true);
    const float width = juce::jmin (static_cast<float> (getWidth()) - 4.0f, juce::GlyphArrangement::getStringWidth (font, text) + 28.0f);
    auto bounds = juce::Rectangle<float> (2.0f, 2.5f, width, static_cast<float> (getHeight()) - 6.0f);
    if (isButtonDown)
        bounds.translate (0.5f, 1.0f);
    juce::Path shape;
    shape.addRoundedRectangle (bounds, bounds.getHeight() * 0.45f);
    juce::Path shadow (shape);
    shadow.applyTransform (juce::AffineTransform::translation (1.5f, 2.5f));
    g.setColour (palette::ink.withAlpha (0.14f));
    g.fillPath (shadow);
    const bool over = mode == Licence::Mode::TrialOver || mode == Licence::Mode::BetaOver;
    const auto fill = over ? palette::coral.brighter (0.35f) : palette::butter;
    scribble (g, shape, isMouseOver ? fill.brighter (0.25f) : fill, 0.6f, 61, 1.6f, palette::ink, false);
    g.setColour (palette::ink);
    g.setFont (font);
    g.drawText (text, bounds, juce::Justification::centred);
}

//==============================================================================
LicencePanel::LicencePanel (Licence& l) : licence (l)
{
    setBufferedToImage (true); // the garden moves behind the card: don't redraw the card every frame

    buyButton.getProperties().set ("primary", true);
    buyButton.onClick = [this] { juce::URL (licence.getBuyUrl()).launchInDefaultBrowser(); };
    keyButton.onClick = [this]
    {
        licence.activate (canUseStoredKey() ? status.key : Licence::findKey (juce::SystemClipboard::getTextFromClipboard()));
        update();
    };
    unlinkButton.setButtonText ("unlink this Mac");
    unlinkButton.onClick = [this]
    {
        licence.deactivate();
        update();
    };
    closeButton.onClick = [this] { setVisible (false); };

    for (auto* b : { &buyButton, &keyButton, &unlinkButton, &closeButton })
    {
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (*b);
    }
    update();
}

bool LicencePanel::canUseStoredKey() const
{
    // A home folder moved to a new Mac brings its key along. One click is enough, unless it was refused.
    return status.mode != Licence::Mode::Licensed && status.key.isNotEmpty() && ! status.failed;
}

juce::String LicencePanel::title() const
{
    switch (status.mode)
    {
        case Licence::Mode::Licensed: return "it's yours!";
        case Licence::Mode::TrialOver: return "your free trial is over";
        case Licence::Mode::Trial: return daysLeft (status.daysLeft) + " to play";
        case Licence::Mode::Beta: return "you've got the beta";
        case Licence::Mode::BetaOver: return "this beta is over";
        case Licence::Mode::Open:
        case Licence::Mode::Fresh: break;
    }
    return "Overgrown";
}

juce::String LicencePanel::story() const
{
    switch (status.mode)
    {
        case Licence::Mode::Licensed:
            return (status.edition == Licence::Edition::Generative ? "Overgrown Generative Edition is unlocked on this Mac."
                                                                   : "Overgrown is unlocked on this Mac.")
                 + juce::String (" It works offline, for good.");
        case Licence::Mode::TrialOver:
        case Licence::Mode::BetaOver:
            return status.locked ? "The garden is asleep. Your own sound still goes through untouched, so your projects keep working."
                                 : "The garden plays on until you close your DAW. After that only your own sound goes through, "
                                   "so your projects keep working.";
        case Licence::Mode::Trial:
            return "Everything is open until then. Afterwards only your own sound goes through, so your projects keep working.";
        case Licence::Mode::Beta:
            return "It's free, all of it, until " + status.lastDay + ". Afterwards only your own sound goes through, so your projects keep working.";
        case Licence::Mode::Open:
        case Licence::Mode::Fresh: break;
    }
    return {};
}

juce::String LicencePanel::smallPrint() const
{
    if (status.mode == Licence::Mode::Beta)
        return "when a newer version is out, a green button at the top says so.";
    if (status.mode == Licence::Mode::BetaOver)
        return "install the new version over this one. your projects stay as they are.";
    if (status.message.isNotEmpty())
        return status.message;
    if (status.mode == Licence::Mode::Licensed)
        return keyHint (status.key) + ". new computer? unlink this one first.";
    if (canUseStoredKey())
        return "found your " + keyHint (status.key) + ".";
    return "already bought it? copy the key from your order email, then click \"paste my key\".";
}

void LicencePanel::update()
{
    const auto before = status;
    status = licence.getStatus();

    const bool licensed = status.mode == Licence::Mode::Licensed;
    const bool beta = status.mode == Licence::Mode::Beta || status.mode == Licence::Mode::BetaOver;
    const bool canUpgrade = licensed && status.edition == Licence::Edition::Classic;
    buyButton.setButtonText (status.mode == Licence::Mode::Beta ? "see the website"
                             : beta                             ? "get the new version"
                             : canUpgrade                       ? "get the Generative Edition"
                                                                : "buy Overgrown");
    buyButton.setVisible (! licensed || canUpgrade);
    keyButton.setButtonText (canUseStoredKey() ? "unlock with my key" : "paste my key");
    keyButton.setVisible (! beta && (! licensed || canUpgrade));
    unlinkButton.setVisible (licensed);
    keyButton.setEnabled (! status.busy);
    unlinkButton.setEnabled (! status.busy);

    if (before.mode != status.mode || before.edition != status.edition || before.locked != status.locked || before.busy != status.busy
        || before.message != status.message || before.key != status.key || daysLeft (before.daysLeft) != daysLeft (status.daysLeft))
    {
        resized();
        repaint();
    }
}

void LicencePanel::resized()
{
    cardArea = getLocalBounds().withSizeKeepingCentre (560, 290);
    auto c = cardArea.reduced (26, 20);
    closeButton.setBounds (cardArea.getRight() - 44, cardArea.getY() + 10, 34, 30);

    auto top = c.removeFromTop (80);
    mascotArea = top.removeFromLeft (140);
    top.removeFromLeft (12);
    titleArea = top.withTrimmedRight (20);
    storyArea = c.removeFromTop (66);

    messageArea = c.removeFromBottom (42);
    auto row = c.withSizeKeepingCentre (c.getWidth(), 38);
    const bool three = buyButton.isVisible() && keyButton.isVisible() && unlinkButton.isVisible();
    for (auto* b : { &buyButton, &keyButton, &unlinkButton })
        if (b->isVisible())
        {
            b->setBounds (row.removeFromLeft (! three ? 160 : b == &buyButton ? 216 : 138));
            row.removeFromLeft (8);
        }
}

void LicencePanel::paint (juce::Graphics& g)
{
    g.fillAll (palette::paper.withAlpha (0.72f));
    card (g, cardArea.toFloat(), 71);
    tape (g, { static_cast<float> (cardArea.getCentreX()), static_cast<float> (cardArea.getY()) + 2.0f }, -0.04f, 92.0f, palette::mint, 72);

    if (drawMascot)
        drawMascot (g, mascotArea.toFloat(), ! status.locked);
    drawText (g, title(), titleArea, hand (30.0f, true), palette::ink);
    drawText (g, story(), storyArea, hand (17.0f), palette::ink);
    drawText (g, smallPrint(), messageArea, hand (15.0f),
              status.message.isEmpty() ? palette::inkSoft : status.failed ? palette::coral.darker (0.45f) : palette::leafDark.darker (0.3f));
}

void LicencePanel::mouseDown (const juce::MouseEvent& e)
{
    if (! cardArea.contains (e.getPosition()))
        setVisible (false);
}
