#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Licence.h"

#include <functional>

/** In the header, where the tagline goes: how much of the trial, or of the beta, is left. Click it for the LicencePanel. */
class LicenceChip : public juce::Button
{
public:
    LicenceChip();

    void update (const overgrow::Licence::Status& status);
    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;

    static constexpr const char* kTagline = "a little garden grows around your sound";

private:
    overgrow::Licence::Mode mode = overgrow::Licence::Mode::Fresh;
    juce::String text;
    bool pill = false; // it has something to say
};

/**
    A paper card over the plugin: how the trial is going, buying, and unlocking with a key. For a beta
    with a last day: when that is, and where the next version will be.

    There is nothing to type. Most hosts keep the keyboard to themselves (the space bar has to stay
    "play"), so the key is read from the clipboard.
*/
class LicencePanel : public juce::Component
{
public:
    explicit LicencePanel (overgrow::Licence&);

    /** Call now and then: shows what changed. */
    void update();

    /** The little animal in the corner of the card: asleep when the garden is. */
    std::function<void (juce::Graphics&, juce::Rectangle<float> area, bool awake)> drawMascot;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    bool canUseStoredKey() const;
    juce::String title() const;
    juce::String story() const;
    juce::String smallPrint() const;

    overgrow::Licence& licence;
    overgrow::Licence::Status status;
    juce::Rectangle<int> cardArea, mascotArea, titleArea, storyArea, messageArea;
    juce::TextButton buyButton, keyButton, unlinkButton, closeButton { "x" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LicencePanel)
};
