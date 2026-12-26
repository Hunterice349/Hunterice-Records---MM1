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
        juce::ParameterID { compressorEnabledId, 1 }, "Compressor Enabled", false));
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
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { limiterEnabledId, 1 }, "Limiter Enabled", false));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { limiterCeilingId, 1 }, "Limiter Ceiling",
        juce::NormalisableRange<float> { -12.0f, 0.0f, 0.01f }, -1.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { limiterReleaseId, 1 }, "Limiter Release",
        juce::NormalisableRange<float> { 10.0f, 1000.0f, 0.1f, 0.35f }, 100.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { limiterMixId, 1 }, "Limiter Mix",
        juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { dynamicsEnabledId, 1 }, "Dynamics Enabled", false));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { dynamicsRateId, 1 }, "Dynamics LFO Rate",
        juce::NormalisableRange<float> { 0.05f, 20.0f, 0.001f, 0.35f }, 2.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { dynamicsDepthId, 1 }, "Dynamics Volume Depth",
        juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { dynamicsPanId, 1 }, "Dynamics Pan Depth",
        juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));
    juce::StringArray shapes { "Sine", "Triangle", "Square" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { dynamicsShapeId, 1 }, "Dynamics LFO Shape", shapes, 0));

    juce::StringArray orders { "EQ > COMP", "COMP > EQ" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { moduleOrderId, 1 }, "Module Order", orders, 0));
    return layout;
}

const juce::String MM1AudioProcessor::getName() const { return JucePlugin_Name; }

void MM1AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    maximumBlockSize = juce::jmax(1, samplesPerBlock);
    limiterEnvelopeGain = 1.0f;
    dynamicsPhase = 0.0;
    const double safeSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    limiterLookaheadSamples = juce::jmax(1, static_cast<int>(std::round(safeSampleRate * 0.001)));
    limiterDelayBuffer.setSize(juce::jlimit(1, 2, getTotalNumOutputChannels()),
                               limiterLookaheadSamples, false, true, true);
    limiterDelayBuffer.clear();
    limiterDelayWritePosition = 0;
    setLatencySamples(limiterLookaheadSamples);
    audioEngine.prepare(safeSampleRate, maximumBlockSize, getTotalNumOutputChannels());
}
void MM1AudioProcessor::releaseResources()
{
    audioEngine.release();
    limiterDelayBuffer.setSize(0, 0);
    limiterLookaheadSamples = 0;
    limiterDelayWritePosition = 0;
    setLatencySamples(0);
}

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
    const auto* limiterEnabled = parameters.getRawParameterValue(limiterEnabledId);
    const auto* limiterCeiling = parameters.getRawParameterValue(limiterCeilingId);
    const auto* limiterRelease = parameters.getRawParameterValue(limiterReleaseId);
    const auto* limiterMix = parameters.getRawParameterValue(limiterMixId);
    if (modeValue == nullptr || mixingGain == nullptr || masteringGain == nullptr || enabled == nullptr || mix == nullptr
        || compEnabled == nullptr || compThreshold == nullptr || compRatio == nullptr || compAttack == nullptr
        || compRelease == nullptr || compKnee == nullptr || compMakeup == nullptr || compMix == nullptr || orderValue == nullptr
        || limiterEnabled == nullptr || limiterCeiling == nullptr || limiterRelease == nullptr || limiterMix == nullptr)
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
    const int channelCount = buffer.getNumChannels();
    for (int offset = 0; offset < buffer.getNumSamples(); offset += maximumBlockSize)
    {
        const int count = juce::jmin(maximumBlockSize, buffer.getNumSamples() - offset);
        std::array<float*, 2> channelPointers {};
        for (int channel = 0; channel < channelCount; ++channel)
            channelPointers[static_cast<size_t>(channel)] = buffer.getWritePointer(channel) + offset;
        juce::AudioBuffer<float> blockView(channelPointers.data(), channelCount, count);
        audioEngine.process(blockView, mode, mixingGain->load(), masteringGain->load(),
                            enabled->load() >= 0.5f, mix->load() * 0.01f, eqSettings, compressor, order);
    }

    const bool limiterIsEnabled = limiterEnabled->load() >= 0.5f;
    const float ceiling = juce::Decibels::decibelsToGain(
        juce::jlimit(-12.0f, 0.0f, limiterCeiling->load()));
    const float releaseMs = juce::jlimit(10.0f, 1000.0f, limiterRelease->load());
    const float releaseCoefficient = std::exp(-1.0f / (0.001f * releaseMs
        * static_cast<float>(juce::jmax(1.0, getSampleRate()))));
    const float wetMix = limiterIsEnabled
        ? juce::jlimit(0.0f, 1.0f, limiterMix->load() * 0.01f) : 0.0f;

    // Fixed 1 ms delay keeps host PDC stable, while the detector sees the
    // undelayed signal and controls the corresponding delayed audio.
    if (limiterLookaheadSamples > 0 && limiterDelayBuffer.getNumChannels() >= channelCount)
    {
        const int delayLength = limiterDelayBuffer.getNumSamples();
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            float peak = 0.0f;
            for (int channel = 0; channel < channelCount; ++channel)
                peak = juce::jmax(peak, std::abs(buffer.getSample(channel, sample)));

            if (limiterIsEnabled)
            {
                const float targetGain = peak > ceiling && peak > 0.0f ? ceiling / peak : 1.0f;
                if (targetGain < limiterEnvelopeGain)
                    limiterEnvelopeGain = targetGain;
                else
                    limiterEnvelopeGain = releaseCoefficient * limiterEnvelopeGain
                        + (1.0f - releaseCoefficient) * targetGain;
            }
            else
                limiterEnvelopeGain = 1.0f;

            for (int channel = 0; channel < channelCount; ++channel)
            {
                const float input = buffer.getSample(channel, sample);
                const float delayed = limiterDelayBuffer.getSample(channel, limiterDelayWritePosition);
                limiterDelayBuffer.setSample(channel, limiterDelayWritePosition, input);
                const float limited = delayed * limiterEnvelopeGain;
                buffer.setSample(channel, sample, delayed + (limited - delayed) * wetMix);
            }
            limiterDelayWritePosition = (limiterDelayWritePosition + 1) % delayLength;
        }
    }
    else
        limiterEnvelopeGain = 1.0f;

    const auto* dynEnabled = parameters.getRawParameterValue(dynamicsEnabledId);
    const auto* dynRate = parameters.getRawParameterValue(dynamicsRateId);
    const auto* dynDepth = parameters.getRawParameterValue(dynamicsDepthId);
    const auto* dynPan = parameters.getRawParameterValue(dynamicsPanId);
    const auto* dynShape = parameters.getRawParameterValue(dynamicsShapeId);
    if (dynEnabled != nullptr && dynRate != nullptr && dynDepth != nullptr && dynPan != nullptr
        && dynShape != nullptr && dynEnabled->load() >= 0.5f)
    {
        const double sampleRate = juce::jmax(1.0, getSampleRate());
        const double phaseStep = juce::MathConstants<double>::twoPi
            * juce::jlimit(0.05f, 20.0f, dynRate->load()) / sampleRate;
        const float depth = juce::jlimit(0.0f, 1.0f, dynDepth->load() * 0.01f);
        const float panDepth = juce::jlimit(0.0f, 1.0f, dynPan->load() * 0.01f);
        const int shape = juce::jlimit(0, 2, static_cast<int>(std::round(dynShape->load())));
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const float sine = static_cast<float>(std::sin(dynamicsPhase));
            float lfo = sine;
            if (shape == 1)
                lfo = 2.0f / juce::MathConstants<float>::pi
                    * std::asin(juce::jlimit(-1.0f, 1.0f, sine));
            else if (shape == 2)
                lfo = sine >= 0.0f ? 1.0f : -1.0f;
            dynamicsPhase += phaseStep;
            if (dynamicsPhase >= juce::MathConstants<double>::twoPi)
                dynamicsPhase -= juce::MathConstants<double>::twoPi;

            const float volumeGain = 1.0f - depth * 0.5f * (1.0f - lfo);
            if (channelCount >= 2 && panDepth > 0.0f)
            {
                const float pan = lfo * panDepth;
                const float leftGain = std::sqrt(0.5f * (1.0f - pan));
                const float rightGain = std::sqrt(0.5f * (1.0f + pan));
                buffer.setSample(0, sample, buffer.getSample(0, sample) * volumeGain * leftGain * 1.41421356f);
                buffer.setSample(1, sample, buffer.getSample(1, sample) * volumeGain * rightGain * 1.41421356f);
            }
            else
                for (int channel = 0; channel < channelCount; ++channel)
                    buffer.setSample(channel, sample, buffer.getSample(channel, sample) * volumeGain);
        }
    }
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
