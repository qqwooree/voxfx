#include "HandsPanel.h"
#include "InviteLogo.h"

using State = RemoteHands::State;
static const juce::Colour paper { 0xfff4f5f5 };

HandsPanel::HandsPanel (RemoteHands& h)
    : yes (VoxButton::Style::light, { "Allow", "Разрешить" }, {}, 15.0f), no (VoxButton::Style::outlineOnDark, {}, {}, 15.0f), hands (h), lnf (VoxTheme::aeth())
{
    setLookAndFeel (&lnf);
    setTitle ("Invite");
    setOpaque (true);
    yes.onClick = [this] { hands.allow(); };
    no.onClick = [this] { hands.stop(); };
    addChildComponent (yes);
    addAndMakeVisible (no);
    refresh();
    setAlwaysOnTop (true);
    addToDesktop (juce::ComponentPeer::windowIsTemporary);
    hands.getDesk().setPanel (getWindowHandle());                  // before it is seen
    setVisible (true);
}

HandsPanel::~HandsPanel() { setLookAndFeel (nullptr); }

void HandsPanel::refresh()
{
    const bool asked = hands.getState() == State::asked;
    yes.setVisible (asked);
    no.setText (asked ? VoxText { "Not now", "Не сейчас" } : VoxText { "Take it back", "Забрать" });
    // asking: in the middle, one cannot miss it. Later: in the corner, out of the way
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto screen = d->userArea;
        if (asked) setBounds (juce::Rectangle<int> (520, 124).withCentre (screen.getCentre()));
        else setBounds (juce::Rectangle<int> (292, 52).withPosition (screen.getRight() - 292 - 14, screen.getBottom() - 52 - 14));
    }
    resized();
    repaint();
}

void HandsPanel::resized()
{
    auto r = getLocalBounds();
    if (hands.getState() == State::asked)
    {
        auto row = r.removeFromBottom (58).reduced (22, 0).withTrimmedBottom (16);
        yes.setBounds (row.removeFromLeft (yes.getIdealWidth() + 20));
        row.removeFromLeft (10);
        no.setBounds (row.removeFromLeft (no.getIdealWidth() + 20));
        textArea = r.reduced (22, 0).withTrimmedTop (10);
    }
    else
    {
        no.setBounds (r.removeFromRight (no.getIdealWidth() + 26).reduced (8, 9));
        textArea = r.withTrimmedLeft (46);
    }
}

void HandsPanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff232524));
    g.setColour (paper.withAlpha (0.25f));
    g.drawRect (getLocalBounds(), 1);
    if (hands.getState() == State::asked)
    {
        static const VoxText title { "Your friend asks for control", "Друг просит управление" };
        static const VoxText text { "Mouse and keyboard, only inside %HOST. You can take it back at any moment", "Мышка и клавиши, только в %HOST. Забрать можно в любой момент" };
        auto r = textArea;
        g.setColour (paper);
        g.setFont (VoxLookAndFeel::display (19.0f));
        g.drawFittedText (title.host(), r.removeFromTop (30), juce::Justification::centredLeft, 1, 0.7f);
        g.setColour (paper.withAlpha (0.75f));
        g.setFont (VoxLookAndFeel::font (13.5f));
        g.drawFittedText (text.host(), r.removeFromTop (20), juce::Justification::centredLeft, 1, 0.7f);
        return;
    }
    g.setColour (paper);
    for (auto* d : inviteLogo) g.fillPath (juce::Drawable::parseSVGPath (d), juce::AffineTransform::scale (0.1f).translated (27.0f, 26.0f));
    static const VoxText text { "Your friend is in control", "Друг управляет" };
    g.setFont (VoxLookAndFeel::font (14.5f, true));
    g.drawFittedText (text.get(), textArea, juce::Justification::centredLeft, 1, 0.8f);
}
