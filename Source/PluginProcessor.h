#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>

// GainDuck — plugin de sidechain / ducking de volumen.
// (c) 2026 Nazari Software
class GainDuckAudioProcessor : public juce::AudioProcessor
{
public:
    enum TriggerMode { triggerSync = 0, triggerMidi, triggerAudio };
    enum BandMode    { bandFull = 0, bandLows, bandHighs };

    GainDuckAudioProcessor();
    ~GainDuckAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "GainDuck"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

    // Estado para la interfaz (leído desde el hilo de UI)
    std::atomic<float> uiPhase { -1.0f };   // posición en la curva (0..1), -1 = inactivo
    std::atomic<float> uiGain  { 1.0f };    // ganancia aplicada actualmente
    std::atomic<bool>  uiSidechainConnected { false };

private:
    float computeTargetGain (float phase, int curve, float depth, float length) const;

    std::atomic<float>* pCurve      = nullptr;
    std::atomic<float>* pRate       = nullptr;
    std::atomic<float>* pDepth      = nullptr;
    std::atomic<float>* pLength     = nullptr;
    std::atomic<float>* pOffset     = nullptr;
    std::atomic<float>* pTrigger    = nullptr;
    std::atomic<float>* pThreshold  = nullptr;
    std::atomic<float>* pBand       = nullptr;
    std::atomic<float>* pCrossover  = nullptr;
    std::atomic<float>* pOutput     = nullptr;
    std::atomic<float>* pSmooth     = nullptr;

    double currentSampleRate = 44100.0;

    // Disparo por MIDI / audio
    double elapsedBeats = 1.0e9;   // tiempo desde el último disparo (en beats)
    float  scEnvelope = 0.0f;
    bool   scArmed = true;
    int    samplesSinceTrigger = 0;

    // Suavizado de ganancia (anti-clicks)
    // Suavizado de 2 etapas: la bajada empieza con pendiente cero (sin click)
    float smoothStage1 = 1.0f, smoothedGain = 1.0f;
    float attackCoef = 1.0f, releaseCoef = 1.0f, envReleaseCoef = 0.0f;
    float lastSmoothMs = -1.0f;

    // Reloj interno continuo (evita clicks por irregularidades en la posición del DAW)
    double clockBeats = 0.0;
    bool   clockValid = false;
    void updateSmoothing (float ms);

    juce::HeapBlock<float> gainBuffer;
    int gainBufferSize = 0;

    juce::dsp::LinkwitzRileyFilter<float> lowPass, highPass;
    juce::SmoothedValue<float> outputGain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GainDuckAudioProcessor)
};
