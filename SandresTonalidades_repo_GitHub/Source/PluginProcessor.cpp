#include "PluginProcessor.h"
#include "PluginEditor.h"

SandresProcessor::SandresProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (int i = 0; i < 12; ++i)
        synth.addVoice (new PianoVoice());
    synth.addSound (new PianoSound());
}

void SandresProcessor::prepareToPlay (double sampleRate, int)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    for (auto& n : activeNotes)
        n.store (false);
}

bool SandresProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void SandresProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    if (resetWeights.exchange (false))
        for (auto& w : pcWeight)
            w.store (0.0f);

    // Olvido gradual de las notas escuchadas (vida media de unos 20 s)
    const float decay = std::pow (0.5f, (float) buffer.getNumSamples() / (float) (20.0 * juce::jmax (1.0, getSampleRate())));
    for (auto& w : pcWeight)
        w.store (w.load() * decay);

    // Analiza el MIDI que llega de otro instrumento
    for (const auto metadata : midi)
    {
        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
        {
            activeNotes[(size_t) msg.getNoteNumber()].store (true);
            auto& w = pcWeight[(size_t) (msg.getNoteNumber() % 12)];
            w.store (w.load() + msg.getFloatVelocity());
        }
        else if (msg.isNoteOff())
            activeNotes[(size_t) msg.getNoteNumber()].store (false);
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            for (auto& n : activeNotes)
                n.store (false);
    }

    const int n = buffer.getNumSamples();

    // Notas que tocas con el raton en la ventana del plugin
    juce::MidiBuffer uiMidi, synthMidi;
    keyboardState.processNextMidiBuffer (uiMidi, 0, n, true);

    if (ownSound.load())
        synthMidi.addEvents (uiMidi, 0, n, 0);
    if (hearIncoming.load())
        synthMidi.addEvents (midi, 0, n, 0);
    synth.renderNextBlock (buffer, synthMidi, 0, n);

    // MIDI de salida: lo que tocas aqui (para que suene el otro instrumento) + el MIDI entrante
    juce::MidiBuffer out;
    if (sendMidi.load())
        out.addEvents (uiMidi, 0, n, 0);
    if (passThrough.load())
        out.addEvents (midi, 0, n, 0);
    midi.swapWith (out);
}

juce::AudioProcessorEditor* SandresProcessor::createEditor()
{
    return new SandresEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SandresProcessor();
}
