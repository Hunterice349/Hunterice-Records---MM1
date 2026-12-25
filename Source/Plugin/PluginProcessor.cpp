#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr auto stateTreeType = "MM1_STATE";
}

MM1AudioProcessor::MM1AudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, stateTreeType, createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout
MM1AudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    juce::StringArray modes { "Mixing", "Mastering" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { modeParameterId, 1 },
        "Processing Mode",
        modes,
        0));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { mixingGainParameterId, 1 },
        "Mixing Output Gain",
        juce::NormalisableRange<float> { -24.0f, 12.0f, 0.01f },
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { masteringGainParameterId, 1 },
        "Mastering Output Gain",
        juce::NormalisableRange<float> { -24.0f, 12.0f, 0.01f },
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));

    return layout;
}

const juce::String MM1AudioProcessor::getName() const
{
    return JucePlugin_Name;
}

void MM1AudioProcessor::prepareToPlay(double sampleRate, int)
{
    const auto* modeValue = parameters.getRawParameterValue(modeParameterId);
    const auto* mixingGain = parameters.getRawParameterValue(mixingGainParameterId);
    const auto* masteringGain = parameters.getRawParameterValue(masteringGainParameterId);

    const bool isMastering = modeValue != nullptr && modeValue->load() >= 0.5f;
    const float gainDb = isMastering
        ? (masteringGain != nullptr ? masteringGain->load() : 0.0f)
        : (mixingGain != nullptr ? mixingGain->load() : 0.0f);

    outputGainSmoothed.reset(sampleRate, 0.02);
    outputGainSmoothed.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(gainDb));
}

void MM1AudioProcessor::releaseResources()
{
}

bool MM1AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& input = layouts.getMainInputChannelSet();
    const auto& output = layouts.getMainOutputChannelSet();

    if (input.isDisabled() || output.isDisabled())
        return false;

    if (input != output)
        return false;

    return input == juce::AudioChannelSet::mono()
        || input == juce::AudioChannelSet::stereo();
}

void MM1AudioProcessor::processBlock(
    juce::AudioBuffer<float>& buffer,
    juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const auto* modeValue = parameters.getRawParameterValue(modeParameterId);
    const auto* mixingGain = parameters.getRawParameterValue(mixingGainParameterId);
    const auto* masteringGain = parameters.getRawParameterValue(masteringGainParameterId);

    if (modeValue == nullptr || mixingGain == nullptr || masteringGain == nullptr)
        return;

    const bool isMastering = modeValue->load() >= 0.5f;
    const float gainDb = isMastering
        ? masteringGain->load()
        : mixingGain->load();

    const float targetGain = juce::Decibels::decibelsToGain(gainDb);
    outputGainSmoothed.setTargetValue(targetGain);

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    const float startGain = outputGainSmoothed.getCurrentValue();
    const float endGain = outputGainSmoothed.skip(numSamples);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        buffer.applyGain(channel, 0, numSamples, startGain, endGain);
}

juce::AudioProcessorEditor* MM1AudioProcessor::createEditor()
{
    return new MM1AudioProcessorEditor(*this);
}

void MM1AudioProcessor::getStateInformation(juce::MemoryBlock& destinationData)
{
    const auto state = parameters.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destinationData);
}

void MM1AudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        if (xml->hasTagName(parameters.state.getType()))
        {
            const auto restoredState = juce::ValueTree::fromXml(*xml);
            if (restoredState.isValid())
                parameters.replaceState(restoredState);
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MM1AudioProcessor();
}
