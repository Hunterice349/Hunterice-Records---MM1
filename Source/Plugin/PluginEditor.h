#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class MM1AudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit MM1AudioProcessorEditor(MM1AudioProcessor&);
    ~MM1AudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    MM1AudioProcessor& audioProcessor;

    juce::ComboBox modeSelector;
    juce::Slider mixingOutputGain;
    juce::Slider masteringOutputGain;
    juce::Label titleLabel;
    juce::Label mixingLabel;
    juce::Label masteringLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixingGainAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masteringGainAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MM1AudioProcessorEditor)
};
