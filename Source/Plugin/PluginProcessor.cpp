#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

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
        layout.add(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { eqBandEnabledId(band), 1 }, "Band Enabled" + suffix, true));
    }
    // Independent EQ parameter sets for Mixing and Mastering.
    for (int chain = 0; chain < 2; ++chain)
    {
        const auto prefix = chain == 0 ? juce::String("mix.") : juce::String("master.");
        layout.add(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { prefix + eqEnabledParameterId, 1 }, chain == 0 ? "Mixing EQ Enabled" : "Mastering EQ Enabled", true));
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { prefix + eqMixParameterId, 1 }, chain == 0 ? "Mixing EQ Mix" : "Mastering EQ Mix",
            juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 100.0f,
            juce::AudioParameterFloatAttributes().withLabel("%")));
        for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
        {
            const auto suffix = " Band " + juce::String(band + 1);
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID { prefix + eqFrequencyId(band), 1 }, "Frequency" + suffix,
                juce::NormalisableRange<float> { 20.0f, 20000.0f, 0.01f, 0.25f },
                defaults[static_cast<size_t>(band)], juce::AudioParameterFloatAttributes().withLabel("Hz")));
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID { prefix + eqGainId(band), 1 }, "Gain" + suffix,
                juce::NormalisableRange<float> { -24.0f, 24.0f, 0.01f }, 0.0f,
                juce::AudioParameterFloatAttributes().withLabel("dB")));
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                juce::ParameterID { prefix + eqQId(band), 1 }, "Q" + suffix,
                juce::NormalisableRange<float> { 0.1f, 18.0f, 0.001f, 0.35f }, 1.0f));
            layout.add(std::make_unique<juce::AudioParameterChoice>(
                juce::ParameterID { prefix + eqTypeId(band), 1 }, "Filter Type" + suffix, filterTypes, 0));
            layout.add(std::make_unique<juce::AudioParameterBool>(
                juce::ParameterID { prefix + eqBandEnabledId(band), 1 }, "Band Enabled" + suffix, true));
        }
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
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { compressorDetectorHpfId, 1 }, "Compressor Detector HPF",
        juce::NormalisableRange<float> { 20.0f, 500.0f, 0.1f, 0.35f }, 20.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")));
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
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { dynamicsPhaseOffsetId, 1 }, "Dynamics LFO Phase Offset",
        juce::NormalisableRange<float> { 0.0f, 360.0f, 0.1f }, 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("deg")));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { dynamicsSyncId, 1 }, "Dynamics Host Tempo Sync", false));
    juce::StringArray divisions {
        "4 Bars", "2 Bars", "1 Bar", "1/2", "1/4", "1/8", "1/16", "1/8 Triplet", "1/8 Dotted"
    };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { dynamicsDivisionId, 1 }, "Dynamics Beat Division", divisions, 4));


    // Independent Compressor, Limiter and Dynamics parameters for Mixing and Mastering.
    for (int chain = 0; chain < 2; ++chain)
    {
        const auto prefix = chain == 0 ? juce::String("mix.") : juce::String("master.");
        const auto modeName = chain == 0 ? juce::String("Mixing ") : juce::String("Mastering ");
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { prefix + compressorEnabledId, 1 }, modeName + "Compressor Enabled", false));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + compressorThresholdId, 1 }, modeName + "Compressor Threshold", juce::NormalisableRange<float> { -60.0f, 0.0f, 0.01f }, -18.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + compressorRatioId, 1 }, modeName + "Compressor Ratio", juce::NormalisableRange<float> { 1.0f, 20.0f, 0.01f }, 3.0f, juce::AudioParameterFloatAttributes().withLabel(":1")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + compressorAttackId, 1 }, modeName + "Compressor Attack", juce::NormalisableRange<float> { 0.1f, 200.0f, 0.01f, 0.35f }, 10.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + compressorReleaseId, 1 }, modeName + "Compressor Release", juce::NormalisableRange<float> { 5.0f, 2000.0f, 0.01f, 0.35f }, 100.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + compressorKneeId, 1 }, modeName + "Compressor Knee", juce::NormalisableRange<float> { 0.0f, 24.0f, 0.01f }, 6.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + compressorMakeupId, 1 }, modeName + "Compressor Makeup", juce::NormalisableRange<float> { -24.0f, 24.0f, 0.01f }, 0.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + compressorMixId, 1 }, modeName + "Compressor Mix", juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 100.0f, juce::AudioParameterFloatAttributes().withLabel("%")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + compressorDetectorHpfId, 1 }, modeName + "Compressor Detector HPF", juce::NormalisableRange<float> { 20.0f, 500.0f, 0.1f, 0.35f }, 20.0f, juce::AudioParameterFloatAttributes().withLabel("Hz")));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { prefix + limiterEnabledId, 1 }, modeName + "Limiter Enabled", false));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + limiterCeilingId, 1 }, modeName + "Limiter Ceiling", juce::NormalisableRange<float> { -12.0f, 0.0f, 0.01f }, -1.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + limiterReleaseId, 1 }, modeName + "Limiter Release", juce::NormalisableRange<float> { 10.0f, 1000.0f, 0.1f, 0.35f }, 100.0f, juce::AudioParameterFloatAttributes().withLabel("ms")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + limiterMixId, 1 }, modeName + "Limiter Mix", juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 100.0f, juce::AudioParameterFloatAttributes().withLabel("%")));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { prefix + dynamicsEnabledId, 1 }, modeName + "Dynamics Enabled", false));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + dynamicsRateId, 1 }, modeName + "Dynamics LFO Rate", juce::NormalisableRange<float> { 0.05f, 20.0f, 0.001f, 0.35f }, 2.0f, juce::AudioParameterFloatAttributes().withLabel("Hz")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + dynamicsDepthId, 1 }, modeName + "Dynamics Volume Depth", juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 0.0f, juce::AudioParameterFloatAttributes().withLabel("%")));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + dynamicsPanId, 1 }, modeName + "Dynamics Pan Depth", juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 0.0f, juce::AudioParameterFloatAttributes().withLabel("%")));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { prefix + dynamicsShapeId, 1 }, modeName + "Dynamics LFO Shape", shapes, 0));
        layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { prefix + dynamicsPhaseOffsetId, 1 }, modeName + "Dynamics LFO Phase Offset", juce::NormalisableRange<float> { 0.0f, 360.0f, 0.1f }, 0.0f, juce::AudioParameterFloatAttributes().withLabel("deg")));
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { prefix + dynamicsSyncId, 1 }, modeName + "Dynamics Host Tempo Sync", false));
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { prefix + dynamicsDivisionId, 1 }, modeName + "Dynamics Beat Division", divisions, 4));
    }

    juce::StringArray orders {
        "EQ > COMP > LIMITER > DYNAMICS", "COMP > EQ > LIMITER > DYNAMICS",
        "EQ > LIMITER > COMP > DYNAMICS", "LIMITER > EQ > COMP > DYNAMICS",
        "COMP > LIMITER > EQ > DYNAMICS", "LIMITER > COMP > EQ > DYNAMICS",
        "EQ > COMP > DYNAMICS > LIMITER", "COMP > EQ > DYNAMICS > LIMITER",
        "EQ > DYNAMICS > COMP > LIMITER", "DYNAMICS > EQ > COMP > LIMITER",
        "COMP > DYNAMICS > EQ > LIMITER", "DYNAMICS > COMP > EQ > LIMITER",
        "EQ > LIMITER > DYNAMICS > COMP", "LIMITER > EQ > DYNAMICS > COMP",
        "EQ > DYNAMICS > LIMITER > COMP", "DYNAMICS > EQ > LIMITER > COMP",
        "LIMITER > DYNAMICS > EQ > COMP", "DYNAMICS > LIMITER > EQ > COMP",
        "COMP > LIMITER > DYNAMICS > EQ", "LIMITER > COMP > DYNAMICS > EQ",
        "COMP > DYNAMICS > LIMITER > EQ", "DYNAMICS > COMP > LIMITER > EQ",
        "LIMITER > DYNAMICS > COMP > EQ", "DYNAMICS > LIMITER > COMP > EQ"
    };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { moduleOrderId, 1 }, "Module Order", orders, 0));
    return layout;
}

const juce::String MM1AudioProcessor::getName() const { return JucePlugin_Name; }

void MM1AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    maximumBlockSize = juce::jmax(1, samplesPerBlock);
    limiterEnvelopeGain = 1.0f;
    limiterMixSmoother.reset(sampleRate > 0.0 ? sampleRate : 44100.0, 0.02);
    limiterMixSmoother.setCurrentAndTargetValue(0.0f);
    dynamicsPhase = 0.0;
    const double safeSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    dynamicsDepthSmoother.reset(safeSampleRate, 0.02);
    dynamicsPanSmoother.reset(safeSampleRate, 0.02);
    dynamicsPhaseOffsetSmoother.reset(safeSampleRate, 0.02);
    dynamicsEnableSmoother.reset(safeSampleRate, 0.02);
    dynamicsDepthSmoother.setCurrentAndTargetValue(0.0f);
    dynamicsPanSmoother.setCurrentAndTargetValue(0.0f);
    dynamicsPhaseOffsetSmoother.setCurrentAndTargetValue(0.0f);
    dynamicsEnableSmoother.setCurrentAndTargetValue(0.0f);
    limiterLookaheadSamples = juce::jmax(1, static_cast<int>(std::round(safeSampleRate * 0.001)));
    limiterDelayBuffer.setSize(juce::jlimit(1, 2, getTotalNumOutputChannels()),
                               limiterLookaheadSamples, false, true, true);
    limiterDelayBuffer.clear();
    limiterPeakDequeValues.assign(static_cast<size_t>(limiterLookaheadSamples + 1), 0.0f);
    limiterPeakDequeIndices.assign(static_cast<size_t>(limiterLookaheadSamples + 1), 0);
    limiterPeakDequeHead = 0;
    limiterPeakDequeCount = 0;
    limiterSamplesProcessed = 0;
    limiterDelayWritePosition = 0;
    setLatencySamples(limiterLookaheadSamples);
    audioEngine.prepare(safeSampleRate, maximumBlockSize, getTotalNumOutputChannels());
}
void MM1AudioProcessor::releaseResources()
{
    audioEngine.release();
    limiterDelayBuffer.setSize(0, 0);
    limiterPeakDequeValues.clear();
    limiterPeakDequeIndices.clear();
    limiterPeakDequeHead = 0;
    limiterPeakDequeCount = 0;
    limiterSamplesProcessed = 0;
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

    // Sanitize invalid host input before it can poison persistent DSP filter/envelope state.
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* channelData = buffer.getWritePointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            if (!std::isfinite(channelData[sample]))
                channelData[sample] = 0.0f;
    }
    const auto* modeValue = parameters.getRawParameterValue(modeParameterId);
    const auto* mixingGain = parameters.getRawParameterValue(mixingGainParameterId);
    const auto* masteringGain = parameters.getRawParameterValue(masteringGainParameterId);
    const int selectedMode = modeValue != nullptr && modeValue->load() >= 0.5f ? 1 : 0;
    const auto* enabled = parameters.getRawParameterValue(chainEQId(selectedMode, eqEnabledParameterId));
    const auto* mix = parameters.getRawParameterValue(chainEQId(selectedMode, eqMixParameterId));
    const auto* compEnabled = parameters.getRawParameterValue(chainModuleId(selectedMode, compressorEnabledId));
    const auto* compThreshold = parameters.getRawParameterValue(chainModuleId(selectedMode, compressorThresholdId));
    const auto* compRatio = parameters.getRawParameterValue(chainModuleId(selectedMode, compressorRatioId));
    const auto* compAttack = parameters.getRawParameterValue(chainModuleId(selectedMode, compressorAttackId));
    const auto* compRelease = parameters.getRawParameterValue(chainModuleId(selectedMode, compressorReleaseId));
    const auto* compKnee = parameters.getRawParameterValue(chainModuleId(selectedMode, compressorKneeId));
    const auto* compMakeup = parameters.getRawParameterValue(chainModuleId(selectedMode, compressorMakeupId));
    const auto* compMix = parameters.getRawParameterValue(chainModuleId(selectedMode, compressorMixId));
    const auto* compDetectorHpf = parameters.getRawParameterValue(chainModuleId(selectedMode, compressorDetectorHpfId));
    const auto* orderValue = parameters.getRawParameterValue(moduleOrderId);
    const auto* limiterEnabled = parameters.getRawParameterValue(chainModuleId(selectedMode, limiterEnabledId));
    const auto* limiterCeiling = parameters.getRawParameterValue(chainModuleId(selectedMode, limiterCeilingId));
    const auto* limiterRelease = parameters.getRawParameterValue(chainModuleId(selectedMode, limiterReleaseId));
    const auto* limiterMix = parameters.getRawParameterValue(chainModuleId(selectedMode, limiterMixId));
    if (modeValue == nullptr || mixingGain == nullptr || masteringGain == nullptr || enabled == nullptr || mix == nullptr
        || compEnabled == nullptr || compThreshold == nullptr || compRatio == nullptr || compAttack == nullptr
        || compRelease == nullptr || compKnee == nullptr || compMakeup == nullptr || compMix == nullptr
        || compDetectorHpf == nullptr || orderValue == nullptr
        || limiterEnabled == nullptr || limiterCeiling == nullptr || limiterRelease == nullptr || limiterMix == nullptr)
        return;

    MM1AudioEngine::CompressorSettings compressor {
        compThreshold->load(), compRatio->load(), compAttack->load(), compRelease->load(),
        compKnee->load(), compMakeup->load(), compMix->load(), compDetectorHpf->load(),
        compEnabled->load() >= 0.5f
    };
    MM1AudioEngine::EQSettings eqSettings {};
    for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
    {
        const auto* frequency = parameters.getRawParameterValue(chainEQId(selectedMode, eqFrequencyId(band)));
        const auto* gain = parameters.getRawParameterValue(chainEQId(selectedMode, eqGainId(band)));
        const auto* q = parameters.getRawParameterValue(chainEQId(selectedMode, eqQId(band)));
        const auto* type = parameters.getRawParameterValue(chainEQId(selectedMode, eqTypeId(band)));
        const auto* bandEnabled = parameters.getRawParameterValue(chainEQId(selectedMode, eqBandEnabledId(band)));
        if (frequency == nullptr || gain == nullptr || q == nullptr || type == nullptr || bandEnabled == nullptr) return;
        const int typeIndex = juce::jlimit(0, 5, static_cast<int>(std::round(type->load())));
        eqSettings[static_cast<size_t>(band)] = {
            frequency->load(), gain->load(), q->load(),
            static_cast<MM1AudioEngine::EQFilterType>(typeIndex), bandEnabled->load() >= 0.5f
        };
    }
    const auto mode = modeValue->load() >= 0.5f ? MM1AudioEngine::Mode::mastering : MM1AudioEngine::Mode::mixing;
    const int channelCount = buffer.getNumChannels();

    const auto* dynEnabled = parameters.getRawParameterValue(chainModuleId(selectedMode, dynamicsEnabledId));
    const auto* dynRate = parameters.getRawParameterValue(chainModuleId(selectedMode, dynamicsRateId));
    const auto* dynDepth = parameters.getRawParameterValue(chainModuleId(selectedMode, dynamicsDepthId));
    const auto* dynPan = parameters.getRawParameterValue(chainModuleId(selectedMode, dynamicsPanId));
    const auto* dynShape = parameters.getRawParameterValue(chainModuleId(selectedMode, dynamicsShapeId));
    const auto* dynSync = parameters.getRawParameterValue(chainModuleId(selectedMode, dynamicsSyncId));
    const auto* dynDivision = parameters.getRawParameterValue(chainModuleId(selectedMode, dynamicsDivisionId));
    const auto* dynPhaseOffset = parameters.getRawParameterValue(chainModuleId(selectedMode, dynamicsPhaseOffsetId));

    double hostBpm = 0.0;
    double hostPpq = 0.0;
    bool hostTempoValid = false;
    bool hostPpqValid = false;
    if (auto* hostPlayHead = getPlayHead())
    {
        const auto position = hostPlayHead->getPosition();
        if (position.hasValue())
        {
            const auto bpm = position->getBpm();
            if (bpm.hasValue() && *bpm > 0.0)
            {
                hostBpm = *bpm;
                hostTempoValid = true;
                const auto ppq = position->getPpqPosition();
                if (ppq.hasValue())
                {
                    hostPpq = *ppq;
                    hostPpqValid = true;
                }
            }
        }
    }

    auto applyLimiter = [&](juce::AudioBuffer<float>& target) noexcept
    {
        const bool active = limiterEnabled->load() >= 0.5f;
        const float ceiling = juce::Decibels::decibelsToGain(
            juce::jlimit(-12.0f, 0.0f, limiterCeiling->load()));
        const float releaseMs = juce::jlimit(10.0f, 1000.0f, limiterRelease->load());
        const float releaseCoefficient = std::exp(-1.0f / (0.001f * releaseMs
            * static_cast<float>(juce::jmax(1.0, getSampleRate()))));
        limiterMixSmoother.setTargetValue(active
            ? juce::jlimit(0.0f, 1.0f, limiterMix->load() * 0.01f) : 0.0f);

        if (limiterLookaheadSamples <= 0 || limiterDelayBuffer.getNumChannels() < target.getNumChannels()
            || limiterPeakDequeValues.empty()
            || limiterPeakDequeIndices.size() != limiterPeakDequeValues.size())
            return;

        const int delayLength = limiterDelayBuffer.getNumSamples();
        for (int sample = 0; sample < target.getNumSamples(); ++sample)
        {
            float inputPeak = 0.0f;
            for (int channel = 0; channel < target.getNumChannels(); ++channel)
                inputPeak = juce::jmax(inputPeak, std::abs(target.getSample(channel, sample)));

            // Monotonic deque: keep only candidates for the maximum peak in the
            // complete lookahead window. This changes per-sample work from O(L) to
            // amortized O(1), without allocating in the audio callback.
            const auto currentIndex = limiterSamplesProcessed++;
            const int dequeCapacity = static_cast<int>(limiterPeakDequeValues.size());
            while (limiterPeakDequeCount > 0)
            {
                const auto oldestIndex = limiterPeakDequeIndices[static_cast<size_t>(limiterPeakDequeHead)];
                if (oldestIndex + static_cast<std::uint64_t>(delayLength) >= currentIndex)
                    break;
                limiterPeakDequeHead = (limiterPeakDequeHead + 1) % dequeCapacity;
                --limiterPeakDequeCount;
            }
            while (limiterPeakDequeCount > 0)
            {
                const int back = (limiterPeakDequeHead + limiterPeakDequeCount - 1) % dequeCapacity;
                if (limiterPeakDequeValues[static_cast<size_t>(back)] > inputPeak)
                    break;
                --limiterPeakDequeCount;
            }
            const int tail = (limiterPeakDequeHead + limiterPeakDequeCount) % dequeCapacity;
            limiterPeakDequeValues[static_cast<size_t>(tail)] = inputPeak;
            limiterPeakDequeIndices[static_cast<size_t>(tail)] = currentIndex;
            ++limiterPeakDequeCount;
            const float windowPeak = limiterPeakDequeValues[static_cast<size_t>(limiterPeakDequeHead)];

            if (active)
            {
                const float targetGain = windowPeak > ceiling && windowPeak > 0.0f
                    ? ceiling / windowPeak : 1.0f;
                if (targetGain < limiterEnvelopeGain)
                    limiterEnvelopeGain = targetGain;
                else
                    limiterEnvelopeGain = releaseCoefficient * limiterEnvelopeGain
                        + (1.0f - releaseCoefficient) * targetGain;
            }
            else
                limiterEnvelopeGain = 1.0f;

            const float wetMix = limiterMixSmoother.getNextValue();
            for (int channel = 0; channel < target.getNumChannels(); ++channel)
            {
                const float input = target.getSample(channel, sample);
                const float delayed = limiterDelayBuffer.getSample(channel, limiterDelayWritePosition);
                limiterDelayBuffer.setSample(channel, limiterDelayWritePosition, input);
                const float limited = delayed * limiterEnvelopeGain;
                target.setSample(channel, sample, delayed + (limited - delayed) * wetMix);
            }
            limiterDelayWritePosition = (limiterDelayWritePosition + 1) % delayLength;
        }
    };

    auto applyDynamics = [&](juce::AudioBuffer<float>& target, int blockOffset) noexcept
    {
        if (dynRate == nullptr || dynDepth == nullptr || dynPan == nullptr || dynShape == nullptr)
            return;
        const double sampleRate = juce::jmax(1.0, getSampleRate());
        const bool syncToHost = dynSync != nullptr && dynSync->load() >= 0.5f;
        static constexpr std::array<double, 9> beatsPerCycle {
            16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 0.25, 1.0 / 3.0, 0.75
        };
        const int division = dynDivision != nullptr
            ? juce::jlimit(0, 8, static_cast<int>(std::round(dynDivision->load()))) : 4;
        const double beats = beatsPerCycle[static_cast<size_t>(division)];
        const double rateHz = syncToHost && hostTempoValid
            ? (hostBpm / 60.0) / beats
            : static_cast<double>(juce::jlimit(0.05f, 20.0f, dynRate->load()));
        const double phaseStep = juce::MathConstants<double>::twoPi * rateHz / sampleRate;
        const int shape = juce::jlimit(0, 2, static_cast<int>(std::round(dynShape->load())));
        double phase = dynamicsPhase;
        if (syncToHost && hostTempoValid && hostPpqValid)
        {
            double cyclePosition = std::fmod(hostPpq + static_cast<double>(blockOffset) * hostBpm
                / (60.0 * sampleRate), beats);
            if (cyclePosition < 0.0)
                cyclePosition += beats;
            phase = (cyclePosition / beats) * juce::MathConstants<double>::twoPi;
        }
        for (int sample = 0; sample < target.getNumSamples(); ++sample)
        {
            const double phaseOffset = juce::MathConstants<double>::pi
                * static_cast<double>(dynamicsPhaseOffsetSmoother.getNextValue()) / 180.0;
            const float sine = static_cast<float>(std::sin(phase + phaseOffset));
            float lfo = sine;
            if (shape == 1)
                lfo = 2.0f / juce::MathConstants<float>::pi
                    * std::asin(juce::jlimit(-1.0f, 1.0f, sine));
            else if (shape == 2)
                lfo = sine >= 0.0f ? 1.0f : -1.0f;
            phase += phaseStep;
            if (phase >= juce::MathConstants<double>::twoPi)
                phase -= juce::MathConstants<double>::twoPi;

            const float depth = dynamicsDepthSmoother.getNextValue();
            const float panDepth = dynamicsPanSmoother.getNextValue();
            const float enableBlend = dynamicsEnableSmoother.getNextValue();
            const float volumeGain = 1.0f - depth * 0.5f * (1.0f - lfo);
            if (target.getNumChannels() >= 2 && panDepth > 0.0f)
            {
                const float pan = lfo * panDepth;
                // Stereo balance attenuates only the opposite side; it never boosts.
                const float leftGain = std::sqrt(1.0f - juce::jmax(0.0f, pan));
                const float rightGain = std::sqrt(1.0f + juce::jmin(0.0f, pan));
                const float dryLeft = target.getSample(0, sample);
                const float dryRight = target.getSample(1, sample);
                const float wetLeft = dryLeft * volumeGain * leftGain;
                const float wetRight = dryRight * volumeGain * rightGain;
                target.setSample(0, sample, dryLeft + (wetLeft - dryLeft) * enableBlend);
                target.setSample(1, sample, dryRight + (wetRight - dryRight) * enableBlend);
            }
            else
            {
                for (int channel = 0; channel < target.getNumChannels(); ++channel)
                {
                    const float dry = target.getSample(channel, sample);
                    const float wet = dry * volumeGain;
                    target.setSample(channel, sample, dry + (wet - dry) * enableBlend);
                }
            }
        }
        dynamicsPhase = phase;
    };

    dynamicsEnableSmoother.setTargetValue(dynEnabled != nullptr && dynEnabled->load() >= 0.5f ? 1.0f : 0.0f);
    dynamicsDepthSmoother.setTargetValue(dynDepth != nullptr
        ? juce::jlimit(0.0f, 1.0f, dynDepth->load() * 0.01f) : 0.0f);
    dynamicsPanSmoother.setTargetValue(dynPan != nullptr
        ? juce::jlimit(0.0f, 1.0f, dynPan->load() * 0.01f) : 0.0f);
    dynamicsPhaseOffsetSmoother.setTargetValue(dynPhaseOffset != nullptr
        ? juce::jlimit(0.0f, 360.0f, dynPhaseOffset->load()) : 0.0f);

    static constexpr std::array<std::array<int, 4>, 24> permutations {{
        {{0,1,2,3}}, {{1,0,2,3}}, {{0,2,1,3}}, {{2,0,1,3}},
        {{1,2,0,3}}, {{2,1,0,3}}, {{0,1,3,2}}, {{1,0,3,2}},
        {{0,3,1,2}}, {{3,0,1,2}}, {{1,3,0,2}}, {{3,1,0,2}},
        {{0,2,3,1}}, {{2,0,3,1}}, {{0,3,2,1}}, {{3,0,2,1}},
        {{2,3,0,1}}, {{3,2,0,1}}, {{1,2,3,0}}, {{2,1,3,0}},
        {{1,3,2,0}}, {{3,1,2,0}}, {{2,3,1,0}}, {{3,2,1,0}}
    }};
    const int selectedOrder = juce::jlimit(0, 23, static_cast<int>(std::round(orderValue->load())));
    const auto& order = permutations[static_cast<size_t>(selectedOrder)];

    for (int offset = 0; offset < buffer.getNumSamples(); offset += maximumBlockSize)
    {
        const int count = juce::jmin(maximumBlockSize, buffer.getNumSamples() - offset);
        std::array<float*, 2> channelPointers {};
        for (int channel = 0; channel < channelCount; ++channel)
            channelPointers[static_cast<size_t>(channel)] = buffer.getWritePointer(channel) + offset;
        juce::AudioBuffer<float> blockView(channelPointers.data(), channelCount, count);

        for (const int module : order)
        {
            switch (module)
            {
                case 0:
                    audioEngine.processEQ(blockView, mode, enabled->load() >= 0.5f,
                                           mix->load() * 0.01f, eqSettings);
                    break;
                case 1:
                    audioEngine.processCompressor(blockView, mode, compressor);
                    break;
                case 2:
                    applyLimiter(blockView);
                    break;
                case 3:
                    applyDynamics(blockView, offset);
                    break;
                default:
                    break;
            }
        }
        audioEngine.applyOutputGain(blockView, mode, mixingGain->load(), masteringGain->load());
    }
}

juce::AudioProcessorEditor* MM1AudioProcessor::createEditor() { return new MM1AudioProcessorEditor(*this); }

void MM1AudioProcessor::getStateInformation(juce::MemoryBlock& destinationData)
{
    const auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destinationData);
}

void MM1AudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(parameters.state.getType()))
    {
        const auto incoming = juce::ValueTree::fromXml(*xml);
        parameters.replaceState(incoming);
        // Migrate legacy shared EQ values into both new chains only when the
        // incoming project does not already contain the corresponding chain ID.
        auto hasParameter = [](const juce::ValueTree& tree, const juce::String& id)
        {
            for (int i = 0; i < tree.getNumChildren(); ++i)
                if (tree.getChild(i).getProperty("id").toString() == id) return true;
            return false;
        };
        auto migrate = [&](const juce::String& legacyId)
        {
            auto* oldParameter = parameters.getParameter(legacyId);
            if (oldParameter == nullptr) return;
            for (int chain = 0; chain < 2; ++chain)
            {
                const auto newId = chainEQId(chain, legacyId);
                auto* newParameter = parameters.getParameter(newId);
                if (newParameter != nullptr && !hasParameter(incoming, newId))
                    newParameter->setValueNotifyingHost(oldParameter->getValue());
            }
        };

        auto migrateModule = [&](const juce::String& legacyId)
        {
            auto* oldParameter = parameters.getParameter(legacyId);
            if (oldParameter == nullptr) return;
            for (int chain = 0; chain < 2; ++chain)
            {
                const auto newId = chainModuleId(chain, legacyId);
                auto* newParameter = parameters.getParameter(newId);
                if (newParameter != nullptr && !hasParameter(incoming, newId))
                    newParameter->setValueNotifyingHost(oldParameter->getValue());
            }
        };
        migrateModule(compressorEnabledId); migrateModule(compressorThresholdId);
        migrateModule(compressorRatioId); migrateModule(compressorAttackId);
        migrateModule(compressorReleaseId); migrateModule(compressorKneeId);
        migrateModule(compressorMakeupId); migrateModule(compressorMixId);
        migrateModule(compressorDetectorHpfId);
        migrateModule(limiterEnabledId); migrateModule(limiterCeilingId);
        migrateModule(limiterReleaseId); migrateModule(limiterMixId);
        migrateModule(dynamicsEnabledId); migrateModule(dynamicsRateId);
        migrateModule(dynamicsDepthId); migrateModule(dynamicsPanId);
        migrateModule(dynamicsShapeId); migrateModule(dynamicsSyncId);
        migrateModule(dynamicsDivisionId); migrateModule(dynamicsPhaseOffsetId);

        migrate(eqEnabledParameterId);
        migrate(eqMixParameterId);
        for (int band = 0; band < MM1AudioEngine::eqBandCount; ++band)
        {
            migrate(eqFrequencyId(band)); migrate(eqGainId(band));
            migrate(eqQId(band)); migrate(eqTypeId(band)); migrate(eqBandEnabledId(band));
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MM1AudioProcessor();
}
