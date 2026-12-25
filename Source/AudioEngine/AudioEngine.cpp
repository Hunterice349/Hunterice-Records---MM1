#include "AudioEngine.h"

void MM1AudioEngine::Chain::prepare(double sampleRate) noexcept
{
    outputGain.reset(sampleRate, 0.02);
    outputGain.setCurrentAndTargetValue(1.0f);
}

void MM1AudioEngine::Chain::process(juce::AudioBuffer<float>& buffer, float outputDb) noexcept
{
    outputGain.setTargetValue(juce::Decibels::decibelsToGain(outputDb));

    const int samples = buffer.getNumSamples();
    if (samples <= 0)
        return;

    const float startGain = outputGain.getCurrentValue();
    const float endGain = outputGain.skip(samples);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        buffer.applyGainRamp(channel, 0, samples, startGain, endGain);
}

void MM1AudioEngine::Chain::reset() noexcept
{
    outputGain.setCurrentAndTargetValue(1.0f);
}

void MM1AudioEngine::prepare(double sampleRate, int, int channels)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    preparedChannels = juce::jmax(1, channels);
    mixingChain.prepare(currentSampleRate);
    masteringChain.prepare(currentSampleRate);
    isPrepared = true;
}

void MM1AudioEngine::release() noexcept
{
    isPrepared = false;
    preparedChannels = 0;
}

void MM1AudioEngine::reset() noexcept
{
    mixingChain.reset();
    masteringChain.reset();
}

void MM1AudioEngine::process(juce::AudioBuffer<float>& buffer,
                             Mode mode,
                             float mixingOutputDb,
                             float masteringOutputDb) noexcept
{
    if (!isPrepared || buffer.getNumChannels() > preparedChannels)
        return;

    if (mode == Mode::mastering)
        masteringChain.process(buffer, masteringOutputDb);
    else
        mixingChain.process(buffer, mixingOutputDb);
}
