#include "PluginEditor.h"

MM1AudioProcessorEditor::MM1AudioProcessorEditor(MM1AudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    titleLabel.setText("HUNTERICE RECORDS  /  MM1", juce::dontSendNotification);
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    titleLabel.setFont(juce::Font(juce::FontOptions(22.0f).withStyle("Bold")));
    titleLabel.setColour(juce::Label::textColourId, juce::Colour(0xffe6dfd0));
    addAndMakeVisible(titleLabel);

    modeSelector.addItem("MIXING", 1);
    modeSelector.addItem("MASTERING", 2);
    addAndMakeVisible(modeSelector);

    const auto configureGain = [this](juce::Slider& slider)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 90, 22);
        slider.setTextValueSuffix(" dB");
        slider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffb99a65));
        slider.setColour(juce::Slider::thumbColourId, juce::Colour(0xffeee5d5));
        slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffeee5d5));
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff202326));
        addAndMakeVisible(slider);
    };

    configureGain(mixingOutputGain);
    configureGain(masteringOutputGain);

    mixingLabel.setText("MIXING OUTPUT", juce::dontSendNotification);
    masteringLabel.setText("MASTERING OUTPUT", juce::dontSendNotification);

    for (auto* label : { &mixingLabel, &masteringLabel })
    {
        label->setJustificationType(juce::Justification::centred);
        label->setColour(juce::Label::textColourId, juce::Colour(0xffc7bda9));
        addAndMakeVisible(*label);
    }

    modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::modeParameterId, modeSelector);

    mixingGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::mixingGainParameterId, mixingOutputGain);

    masteringGainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, MM1AudioProcessor::masteringGainParameterId, masteringOutputGain);

    setResizable(true, true);
    setResizeLimits(640, 420, 1440, 900);
    setSize(900, 560);
}

void MM1AudioProcessorEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(juce::Colour(0xff111416));

    auto panel = getLocalBounds().reduced(18).toFloat();
    graphics.setColour(juce::Colour(0xff252a2d));
    graphics.fillRoundedRectangle(panel, 10.0f);

    graphics.setColour(juce::Colour(0xff8e744d));
    graphics.drawRoundedRectangle(panel, 10.0f, 1.5f);

    graphics.setColour(juce::Colour(0xffb99a65));
    graphics.drawLine(36.0f, 82.0f, static_cast<float>(getWidth() - 36), 82.0f, 1.0f);

    graphics.setColour(juce::Colour(0xff8e9699));
    graphics.setFont(12.0f);
    graphics.drawText("BUILD 01  |  AUDIO ENGINE FOUNDATION",
                      36, getHeight() - 34, getWidth() - 72, 18,
                      juce::Justification::centredLeft);
}

void MM1AudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(36);
    titleLabel.setBounds(area.removeFromTop(48));
    area.removeFromTop(20);

    modeSelector.setBounds(area.removeFromTop(34).removeFromLeft(220));
    area.removeFromTop(28);

    const int columnWidth = area.getWidth() / 2;
    auto left = area.removeFromLeft(columnWidth);
    auto right = area;

    mixingLabel.setBounds(left.removeFromTop(28));
    mixingOutputGain.setBounds(left.reduced(24, 8));

    masteringLabel.setBounds(right.removeFromTop(28));
    masteringOutputGain.setBounds(right.reduced(24, 8));
}
