#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

struct PianoSound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

// Voz sencilla tipo piano: fundamental + armonicos con caida rapida.
class PianoVoice : public juce::SynthesiserVoice
{
public:
    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<PianoSound*> (s) != nullptr; }

    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int) override
    {
        level = velocity * 0.22f;
        phase = 0.0;
        dphase = juce::MathConstants<double>::twoPi * juce::MidiMessage::getMidiNoteInHertz (midiNote) / getSampleRate();
        adsr.setSampleRate (getSampleRate());
        adsr.setParameters ({ 0.004f, 1.6f, 0.0f, 0.3f });
        adsr.noteOn();
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff)
            adsr.noteOff();
        else
        {
            adsr.reset();
            clearCurrentNote();
        }
    }

    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        if (! adsr.isActive())
        {
            clearCurrentNote();
            return;
        }

        while (--num >= 0)
        {
            const float env = adsr.getNextSample();
            const float s = (float) (std::sin (phase) * 0.7 + std::sin (2.0 * phase) * 0.2 + std::sin (3.0 * phase) * 0.1) * level * env;

            for (int ch = 0; ch < out.getNumChannels(); ++ch)
                out.addSample (ch, start, s);

            phase += dphase;
            if (phase > juce::MathConstants<double>::twoPi)
                phase -= juce::MathConstants<double>::twoPi;
            ++start;
        }

        if (! adsr.isActive())
            clearCurrentNote();
    }

private:
    juce::ADSR adsr;
    double phase = 0.0, dphase = 0.0;
    float level = 0.0f;
};

class SandresProcessor : public juce::AudioProcessor
{
public:
    SandresProcessor();
    ~SandresProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Sandres tonalidades"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    juce::MidiKeyboardState keyboardState;

    // Notas MIDI que llegan desde otro instrumento de la cadena (las escribe el hilo de audio)
    std::array<std::atomic<bool>, 128> activeNotes {};
    std::array<std::atomic<float>, 12> pcWeight {};
    std::atomic<bool> hearIncoming { false };
    std::atomic<bool> ownSound { true };     // suena el sintetizador de este plugin
    std::atomic<bool> sendMidi { false };    // envia lo que tocas aqui como MIDI al siguiente plugin
    std::atomic<bool> passThrough { true };  // deja pasar el MIDI entrante hacia el siguiente plugin
    std::atomic<bool> resetWeights { false };

private:
    juce::Synthesiser synth;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SandresProcessor)
};
