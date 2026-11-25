#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Curves.h"

namespace ids
{
    static const juce::String curve     { "curve" };
    static const juce::String rate      { "rate" };
    static const juce::String depth     { "depth" };
    static const juce::String length    { "length" };
    static const juce::String offset    { "offset" };
    static const juce::String trigger   { "trigger" };
    static const juce::String threshold { "threshold" };
    static const juce::String band      { "band" };
    static const juce::String crossover { "crossover" };
    static const juce::String output    { "output" };
    static const juce::String smooth    { "smooth" };
}

//==============================================================================
GainDuckAudioProcessor::GainDuckAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                        .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "GainDuckState", createParameterLayout())
{
    pCurve     = apvts.getRawParameterValue (ids::curve);
    pRate      = apvts.getRawParameterValue (ids::rate);
    pDepth     = apvts.getRawParameterValue (ids::depth);
    pLength    = apvts.getRawParameterValue (ids::length);
    pOffset    = apvts.getRawParameterValue (ids::offset);
    pTrigger   = apvts.getRawParameterValue (ids::trigger);
    pThreshold = apvts.getRawParameterValue (ids::threshold);
    pBand      = apvts.getRawParameterValue (ids::band);
    pCrossover = apvts.getRawParameterValue (ids::crossover);
    pOutput    = apvts.getRawParameterValue (ids::output);
    pSmooth    = apvts.getRawParameterValue (ids::smooth);
}

juce::AudioProcessorValueTreeState::ParameterLayout GainDuckAudioProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto pct = AudioParameterFloatAttributes().withLabel ("%")
                 .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; });

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ids::curve, 1 }, "Curve", gd::curveNames(), 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ids::rate, 1 }, "Rate", gd::rateNames(), 2));
    p.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { ids::depth, 1 }, "Depth",
                                                          NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, pct));
    p.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { ids::length, 1 }, "Length",
                                                          NormalisableRange<float> (10.0f, 100.0f, 0.1f), 100.0f, pct));
    p.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { ids::offset, 1 }, "Offset",
                                                          NormalisableRange<float> (-50.0f, 50.0f, 0.1f), 0.0f, pct));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ids::trigger, 1 }, "Trigger",
                                                          StringArray { "Tempo Sync", "MIDI Note", "Audio Sidechain" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { ids::threshold, 1 }, "Threshold",
                                                          NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -24.0f,
                                                          AudioParameterFloatAttributes().withLabel ("dB")
                                                            .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ids::band, 1 }, "Band",
                                                          StringArray { "Full Range", "Lows Only", "Highs Only" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { ids::crossover, 1 }, "Crossover",
                                                          NormalisableRange<float> (40.0f, 2000.0f, 1.0f, 0.35f), 150.0f,
                                                          AudioParameterFloatAttributes().withLabel ("Hz")
                                                            .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " Hz"; })));
    p.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { ids::output, 1 }, "Output",
                                                          NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                          AudioParameterFloatAttributes().withLabel ("dB")
                                                            .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    p.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { ids::smooth, 1 }, "Smooth",
                                                          NormalisableRange<float> (0.5f, 50.0f, 0.1f, 0.5f), 10.0f,
                                                          AudioParameterFloatAttributes().withLabel ("ms")
                                                            .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " ms"; })));
    return { p.begin(), p.end() };
}

//==============================================================================
bool GainDuckAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != mainOut)
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void GainDuckAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    lastSmoothMs = -1.0f;
    updateSmoothing (pSmooth->load());
    envReleaseCoef = (float) std::exp (-1.0 / (0.030 * sampleRate));

    gainBufferSize = juce::jmax (1, samplesPerBlock);
    gainBuffer.allocate ((size_t) gainBufferSize, true);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, samplesPerBlock),
                                  (juce::uint32) juce::jmax (1, getMainBusNumOutputChannels()) };
    lowPass.setType  (juce::dsp::LinkwitzRileyFilterType::lowpass);
    highPass.setType (juce::dsp::LinkwitzRileyFilterType::highpass);
    lowPass.prepare (spec);
    highPass.prepare (spec);
    lowPass.reset();
    highPass.reset();

    outputGain.reset (sampleRate, 0.02);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));

    smoothStage1 = smoothedGain = 1.0f;
    clockValid = false;
    elapsedBeats = 1.0e9;
    scEnvelope = 0.0f;
    scArmed = true;
    samplesSinceTrigger = 0;
}

void GainDuckAudioProcessor::updateSmoothing (float ms)
{
    if (ms == lastSmoothMs) return;
    lastSmoothMs = ms;
    // Dos etapas en cascada: ~el tiempo indicado para completar la bajada.
    const auto coef = [this] (double t) { return (float) (1.0 - std::exp (-1.0 / (juce::jmax (0.05, t) * 0.001 * currentSampleRate))); };
    // Simétrico: suaviza también las bajadas internas de curvas como Double o Gate
    attackCoef  = coef (ms / 6.0);
    releaseCoef = coef (ms / 6.0);
}

float GainDuckAudioProcessor::computeTargetGain (float phase, int curve, float depth, float length) const
{
    const float t = phase / juce::jmax (0.01f, length);
    return 1.0f - depth * (1.0f - gd::curveGain (curve, t));
}

void GainDuckAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0) return;

    if (numSamples > gainBufferSize)
    {
        gainBufferSize = numSamples;
        gainBuffer.allocate ((size_t) gainBufferSize, true);
    }

    auto mainBuffer = getBusBuffer (buffer, false, 0);
    const int numCh = mainBuffer.getNumChannels();

    // Limpia canales de salida sobrantes
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    // --- Parámetros ---
    const int   curve     = (int) pCurve->load();
    const double cycle    = gd::rateInBeats ((int) pRate->load());
    const float depth     = pDepth->load() * 0.01f;
    const float length    = pLength->load() * 0.01f;
    const float offset    = pOffset->load() * 0.01f;
    const int   trigger   = (int) pTrigger->load();
    const float threshold = juce::Decibels::decibelsToGain (pThreshold->load());
    const int   band      = (int) pBand->load();

    // --- Tempo / transporte ---
    double bpm = 120.0, ppq = 0.0;
    bool playing = false, hasPpq = false;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jmax (1.0, *b);
            playing = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) { ppq = *p; hasPpq = true; }
        }
    }
    const double beatsPerSample = bpm / 60.0 / currentSampleRate;

    // --- Sidechain ---
    bool scConnected = false;
    juce::AudioBuffer<float> scBuffer;
    if (getBusCount (true) > 1)
    {
        if (auto* scBus = getBus (true, 1); scBus != nullptr && scBus->isEnabled())
        {
            scBuffer = getBusBuffer (buffer, true, 1);
            scConnected = scBuffer.getNumChannels() > 0;
        }
    }
    uiSidechainConnected.store (scConnected);

    updateSmoothing (pSmooth->load());

    // Reloj interno: avanza de forma continua y se corrige suavemente hacia la
    // posición del DAW. Solo se resincroniza de golpe ante saltos reales (loop, seek).
    if (trigger == triggerSync && playing && hasPpq)
    {
        const double drift = ppq - clockBeats;
        const double jumpThreshold = juce::jmax (0.03, 0.02 * bpm / 60.0);   // ~20 ms o 0.03 beats
        if (! clockValid || std::abs (drift) > jumpThreshold)
            clockBeats = ppq;
        else
            clockBeats += drift * 0.05;
        clockValid = true;
    }
    else
    {
        clockValid = false;
    }

    const double preDuckBeats = pSmooth->load() * 0.001 * bpm / 60.0;
    const float startGain = computeTargetGain (0.0f, curve, depth, length);

    // --- Curva de ganancia por muestra ---
    float* gains = gainBuffer.get();
    float lastPhase = -1.0f;

    auto midiIt = midi.cbegin();
    const auto midiEnd = midi.cend();
    const int minRetrigger = (int) (0.05 * currentSampleRate);

    for (int i = 0; i < numSamples; ++i)
    {
        float target = 1.0f;
        float phase = -1.0f;
        float preDuckWeight = 0.0f;

        if (trigger == triggerSync)
        {
            if (playing && hasPpq)
            {
                const double pos = clockBeats + i * beatsPerSample - offset * cycle;
                double ph = std::fmod (pos / cycle, 1.0);
                if (ph < 0.0) ph += 1.0;
                phase = (float) ph;

                // Pre-ducking: como el tempo es conocido, la bajada empieza ANTES
                // del tiempo con un fundido en S y llega al fondo justo en el golpe.
                const double remainingBeats = (1.0 - ph) * cycle;
                if (remainingBeats < preDuckBeats)
                {
                    const float x = (float) (1.0 - remainingBeats / preDuckBeats);
                    preDuckWeight = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * x);
                }
            }
        }
        else
        {
            if (trigger == triggerMidi)
            {
                while (midiIt != midiEnd && (*midiIt).samplePosition <= i)
                {
                    if ((*midiIt).getMessage().isNoteOn())
                        elapsedBeats = 0.0;
                    ++midiIt;
                }
            }
            else if (scConnected)
            {
                float peak = 0.0f;
                for (int ch = 0; ch < scBuffer.getNumChannels(); ++ch)
                    peak = juce::jmax (peak, std::abs (scBuffer.getReadPointer (ch)[i]));

                scEnvelope = juce::jmax (peak, scEnvelope * envReleaseCoef);
                ++samplesSinceTrigger;

                if (scArmed && peak >= threshold && samplesSinceTrigger > minRetrigger)
                {
                    elapsedBeats = 0.0;
                    scArmed = false;
                    samplesSinceTrigger = 0;
                }
                else if (! scArmed && scEnvelope < threshold * 0.5f)
                {
                    scArmed = true;
                }
            }

            const double p = elapsedBeats / cycle;
            if (p < 1.0) phase = (float) p;
            elapsedBeats += beatsPerSample;
        }

        if (phase >= 0.0f)
            target = computeTargetGain (phase, curve, depth, length);

        if (preDuckWeight > 0.0f)
            target = juce::jmin (target, 1.0f - (1.0f - startGain) * preDuckWeight);

        const float c = target < smoothedGain ? attackCoef : releaseCoef;
        smoothStage1 += (target - smoothStage1) * c;
        smoothedGain += (smoothStage1 - smoothedGain) * c;
        gains[i] = smoothedGain;
        lastPhase = phase;
    }

    if (elapsedBeats > 1.0e8) elapsedBeats = 1.0e9;

    // --- Aplicar ganancia ---
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (pOutput->load()));

    if (band != bandFull)
    {
        const float xover = pCrossover->load();
        lowPass.setCutoffFrequency (xover);
        highPass.setCutoffFrequency (xover);
    }

    for (int i = 0; i < numSamples; ++i)
    {
        const float g = gains[i];
        const float out = outputGain.getNextValue();

        for (int ch = 0; ch < numCh; ++ch)
        {
            float* d = mainBuffer.getWritePointer (ch);
            const float x = d[i];
            float y;

            if (band == bandFull)
            {
                y = x * g;
            }
            else
            {
                const float lo = lowPass.processSample (ch, x);
                const float hi = highPass.processSample (ch, x);
                y = (band == bandLows) ? lo * g + hi : lo + hi * g;
            }
            d[i] = y * out;
        }
    }

    if (band == bandFull)
    {
        // Mantiene los filtros "calientes" sin coste de CPU cuando no se usan
        lowPass.reset();
        highPass.reset();
    }

    if (clockValid)
        clockBeats += numSamples * beatsPerSample;

    uiPhase.store (lastPhase);
    uiGain.store (smoothedGain);
}

//==============================================================================
juce::AudioProcessorEditor* GainDuckAudioProcessor::createEditor()
{
    return new GainDuckAudioProcessorEditor (*this);
}

void GainDuckAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void GainDuckAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GainDuckAudioProcessor();
}
