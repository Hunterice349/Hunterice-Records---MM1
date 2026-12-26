#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace { constexpr auto stateTreeType = "MM1_STATE"; }

MM1AudioProcessor::MM1AudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, stateTreeType, createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout MM1AudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    juce::StringArray modes { "Mixing", "Mastering" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { modeParameterId, 1 }, "Processing Mode", modes, 0));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { mixingGainParameterId, 1 }, "Mixing Output Gain",
        juce::NormalisableRange<float> { -24.0f, 12.0f, 0.01f }, 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { masteringGainParameterId, 1 }, "Mastering Output Gain",
        juce::NormalisableRange<float> { -24.0f, 12.0f, 0.01f }, 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { eqEnabledParameterId, 1 }, "EQ Enabled", true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { eqMixParameterId, 1 }, "EQ Mix",
        juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    constexpr std::array<float, MM1AudioEngine::eqBandCount> defaults { 80.0f, 200.0f, 500.0f, 1500.0f, 5000.0f, 12000.0f };
    const juce::StringArray filterTypes { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch" };
    for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
    {
        const auto suffix = " Band " + juce::String(band + 1);
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { eqFrequencyId(band), 1 }, "Frequency" + suffix,
            juce::NormalisableRange<float> { 20.0f, 20000.0f, 0.01f, 0.25f },
            defaults[static_cast<size_t>(band)], juce::AudioParameterFloatAttributes().withLabel("Hz")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { eqGainId(band), 1 }, "Gain" + suffix,
            juce::NormalisableRange<float> { -24.0f, 24.0f, 0.01f }, 0.0f,
            juce::AudioParameterFloatAttributes().withLabel("dB")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { eqQId(band), 1 }, "Q" + suffix,
            juce::NormalisableRange<float> { 0.1f, 18.0f, 0.001f, 0.35f }, 1.0f));
        layout.add(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { eqTypeId(band), 1 }, "Filter Type" + suffix, filterTypes, 0));
    }
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { compressorEnabledId, 1 }, "Compressor Enabled", true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { compressorThresholdId, 1 }, "Compressor Threshold",
        juce::NormalisableRange<float> { -60.0f, 0.0f, 0.01f }, -18.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { compressorRatioId, 1 }, "Compressor Ratio",
        juce::NormalisableRange<float> { 1.0f, 20.0f, 0.01f }, 3.0f,
        juce::AudioParameterFloatAttributes().withLabel(":1")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { compressorAttackId, 1 }, "Compressor Attack",
        juce::NormalisableRange<float> { 0.1f, 200.0f, 0.01f, 0.35f }, 10.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { compressorReleaseId, 1 }, "Compressor Release",
        juce::NormalisableRange<float> { 5.0f, 2000.0f, 0.01f, 0.35f }, 100.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { compressorKneeId, 1 }, "Compressor Knee",
        juce::NormalisableRange<float> { 0.0f, 24.0f, 0.01f }, 6.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { compressorMakeupId, 1 }, "Compressor Makeup",
        juce::NormalisableRange<float> { -24.0f, 24.0f, 0.01f }, 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { compressorMixId, 1 }, "Compressor Mix",
        juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));
    juce::StringArray orders { "EQ > COMP", "COMP > EQ" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { moduleOrderId, 1 }, "Module Order", orders, 0));
    return layout;
}

const juce::String MM1AudioProcessor::getName() const { return JucePlugin_Name; }

void MM1AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    audioEngine.prepare(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
}
void MM1AudioProcessor::releaseResources() { audioEngine.release(); }

bool MM1AudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& input = layouts.getMainInputChannelSet();
    const auto& output = layouts.getMainOutputChannelSet();
    if (input.isDisabled() || output.isDisabled() || input != output) return false;
    return input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo();
}

void MM1AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;
    const auto* modeValue = parameters.getRawParameterValue(modeParameterId);
    const auto* mixingGain = parameters.getRawParameterValue(mixingGainParameterId);
    const auto* masteringGain = parameters.getRawParameterValue(masteringGainParameterId);
    const auto* enabled = parameters.getRawParameterValue(eqEnabledParameterId);
    const auto* mix = parameters.getRawParameterValue(eqMixParameterId);
    const auto* compEnabled = parameters.getRawParameterValue(compressorEnabledId);
    const auto* compThreshold = parameters.getRawParameterValue(compressorThresholdId);
    const auto* compRatio = parameters.getRawParameterValue(compressorRatioId);
    const auto* compAttack = parameters.getRawParameterValue(compressorAttackId);
    const auto* compRelease = parameters.getRawParameterValue(compressorReleaseId);
    const auto* compKnee = parameters.getRawParameterValue(compressorKneeId);
    const auto* compMakeup = parameters.getRawParameterValue(compressorMakeupId);
    const auto* compMix = parameters.getRawParameterValue(compressorMixId);
    const auto* orderValue = parameters.getRawParameterValue(moduleOrderId);
    if (modeValue == nullptr || mixingGain == nullptr || masteringGain == nullptr || enabled == nullptr || mix == nullptr
        || compEnabled == nullptr || compThreshold == nullptr || compRatio == nullptr || compAttack == nullptr
        || compRelease == nullptr || compKnee == nullptr || compMakeup == nullptr || compMix == nullptr || orderValue == nullptr)
        return;

    MM1AudioEngine::CompressorSettings compressor {
        compThreshold->load(), compRatio->load(), compAttack->load(), compRelease->load(),
        compKnee->load(), compMakeup->load(), compMix->load(), compEnabled->load() >= 0.5f
    };
    const auto order = orderValue->load() >= 0.5f
        ? MM1AudioEngine::ModuleOrder::compressorThenEq
        : MM1AudioEngine::ModuleOrder::eqThenCompressor;

    MM1AudioEngine::EQSettings eqSettings {};
    for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
    {
        const auto* frequency = parameters.getRawParameterValue(eqFrequencyId(band));
        const auto* gain = parameters.getRawParameterValue(eqGainId(band));
        const auto* q = parameters.getRawParameterValue(eqQId(band));
        const auto* type = parameters.getRawParameterValue(eqTypeId(band));
        if (frequency == nullptr || gain == nullptr || q == nullptr || type == nullptr) return;
        const int typeIndex = juce::jlimit(0, 5, static_cast<int>(std::round(type->load())));
        eqSettings[static_cast<size_t>(band)] = {
            frequency->load(), gain->load(), q->load(),
            static_cast<MM1AudioEngine::EQFilterType>(typeIndex)
        };
    }
    const auto mode = modeValue->load() >= 0.5f ? MM1AudioEngine::Mode::mastering : MM1AudioEngine::Mode::mixing;
    audioEngine.process(buffer, mode, mixingGain->load(), masteringGain->load(),
                        enabled->load() >= 0.5f, mix->load() * 0.01f, eqSettings, compressor, order);
}

juce::AudioProcessorEditor* MM1AudioProcessor::createEditor() { return new MM1AudioProcessorEditor(*this); }

void MM1AudioProcessor::getStateInformation(juce::MemoryBlock& destinationData)
{
    const auto state = parameters.copyState();
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destinationData);
}
void MM1AudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(parameters.state.getType()))
        {
            const auto restoredState = juce::ValueTree::fromXml(*xml);
            if (restoredState.isValid()) parameters.replaceState(restoredState);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MM1AudioProcessor(); }
