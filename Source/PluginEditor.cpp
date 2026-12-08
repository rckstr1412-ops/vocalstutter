#include "PluginEditor.h"

void StutterEditor::HoldButton::mouseDown (const juce::MouseEvent& e)
{
    if (param != nullptr)
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (1.0f);
    }
    juce::TextButton::mouseDown (e);
}

void StutterEditor::HoldButton::mouseUp (const juce::MouseEvent& e)
{
    if (param != nullptr)
    {
        param->setValueNotifyingHost (0.0f);
        param->endChangeGesture();
    }
    juce::TextButton::mouseUp (e);
}

StutterEditor::StutterEditor (StutterProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p)
{
    auto setupKnob = [this] (juce::Slider& s, juce::Label& l, const juce::String& text)
    {
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
        addAndMakeVisible (s);

        l.setText (text, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.attachToComponent (&s, false);
        addAndMakeVisible (l);
    };

    setupKnob (repeatsSlider, repeatsLabel, "Repeats");
    setupKnob (fadeSlider,    fadeLabel,    "Fade");
    setupKnob (mixSlider,     mixLabel,     "Mix");

    repeatsSlider.textFromValueFunction = [] (double v)
    {
        return v < 0.5 ? juce::String ("Hold") : juce::String ((int) v);
    };
    fadeSlider.setTextValueSuffix (" ms");
    mixSlider.textFromValueFunction = [] (double v)
    {
        return juce::String ((int) std::round (v * 100.0)) + " %";
    };

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("rate")))
        rateBox.addItemList (choice->choices, 1);
    addAndMakeVisible (rateBox);
    rateLabel.setText ("Rate", juce::dontSendNotification);
    rateLabel.setJustificationType (juce::Justification::centredLeft);
    rateLabel.attachToComponent (&rateBox, false);
    addAndMakeVisible (rateLabel);

    triggerButton.setButtonText ("STUTTER (hold)");
    triggerButton.param = proc.apvts.getParameter ("trigger");
    addAndMakeVisible (triggerButton);

    rateAtt    = std::make_unique<ComboAttachment>  (proc.apvts, "rate",    rateBox);
    repeatsAtt = std::make_unique<SliderAttachment> (proc.apvts, "repeats", repeatsSlider);
    fadeAtt    = std::make_unique<SliderAttachment> (proc.apvts, "fade",    fadeSlider);
    mixAtt     = std::make_unique<SliderAttachment> (proc.apvts, "mix",     mixSlider);

    setSize (420, 280);
}

void StutterEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1b1b22));
    g.setColour (juce::Colours::white);
    g.setFont (20.0f);
    g.drawText ("Vocal Stutter", getLocalBounds().removeFromTop (40),
                juce::Justification::centred);
}

void StutterEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (28); // title

    auto bottom = area.removeFromBottom (68);
    auto left = bottom.removeFromLeft (130);
    rateBox.setBounds (left.removeFromBottom (28));
    triggerButton.setBounds (bottom.reduced (12, 0).removeFromBottom (40));

    const int w = area.getWidth() / 3;
    repeatsSlider.setBounds (area.removeFromLeft (w).withTrimmedTop (24));
    fadeSlider.setBounds    (area.removeFromLeft (w).withTrimmedTop (24));
    mixSlider.setBounds     (area.withTrimmedTop (24));
}
