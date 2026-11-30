#include "PluginEditor.h"

namespace
{
const juce::Colour kBg (0xff0f1524), kCard (0xff18203a), kInk (0xffe8ecf8),
                   kMute (0xff8d98b8), kAcc (0xff8fa4ff), kOn (0xff0f1524), kLine (0xff2b3556);

juce::Font mono (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font sans (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

bool isBlackKey (int m)
{
    const int p = m % 12;
    return p == 1 || p == 3 || p == 6 || p == 8 || p == 10;
}

juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
} // namespace

//==============================================================================
void PianoView::paint (juce::Graphics& g)
{
    const int low = 60, high = 83;
    const auto b = getLocalBounds().toFloat();
    const float ww = b.getWidth() / 14.0f;

    int wi = 0;
    for (int m = low; m <= high; ++m)
    {
        if (isBlackKey (m)) continue;
        const juce::Rectangle<float> r (b.getX() + (float) wi * ww, b.getY(), ww, b.getHeight());
        const auto it = lit.find (m);
        g.setColour (it != lit.end() ? kAcc : juce::Colours::white);
        g.fillRect (r);
        g.setColour (juce::Colour (0xffc9ced9));
        g.drawRect (r, 1.0f);
        if (it != lit.end())
        {
            g.setColour (kOn);
            g.setFont (sans (13.0f, true));
            g.drawText (it->second, r.withTrimmedBottom (6.0f), juce::Justification::centredBottom);
        }
        ++wi;
    }

    wi = 0;
    for (int m = low; m <= high; ++m)
    {
        if (! isBlackKey (m)) { ++wi; continue; }
        const juce::Rectangle<float> r (b.getX() + (float) wi * ww - ww * 0.3f, b.getY(), ww * 0.6f, b.getHeight() * 0.6f);
        const auto it = lit.find (m);
        g.setColour (it != lit.end() ? kAcc : juce::Colour (0xff1b2236));
        g.fillRect (r);
        if (it != lit.end())
        {
            g.setColour (kOn);
            g.setFont (sans (11.0f, true));
            g.drawText (it->second, r.withTrimmedBottom (4.0f), juce::Justification::centredBottom);
        }
    }
}

//==============================================================================
SandresEditor::SandresEditor (SandresProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setSize (780, 582);

    juce::StringArray types;
    types.add ("Mayor");
    types.add ("Menor natural");
    types.add (juce::String::fromUTF8 ("Menor arm\xC3\xB3" "nica"));
    types.add (juce::String::fromUTF8 ("Menor mel\xC3\xB3" "dica"));
    typeBox.addItemList (types, 1);
    typeBox.setSelectedId (1, juce::dontSendNotification);

    playBtn.setButtonText (juce::String::fromUTF8 ("\xE2\x96\xB6 Escuchar escala"));
    playBtn.setColour (juce::TextButton::buttonColourId, kAcc);
    playBtn.setColour (juce::TextButton::textColourOffId, kOn);

    for (auto* c : { &typeBox, &keyBox })
    {
        c->setColour (juce::ComboBox::backgroundColourId, kCard);
        c->setColour (juce::ComboBox::textColourId, kInk);
        c->setColour (juce::ComboBox::outlineColourId, kLine);
        c->setColour (juce::ComboBox::arrowColourId, kMute);
    }

    followBtn.setButtonText ("Seguir tonalidad detectada");
    followBtn.setToggleState (true, juce::dontSendNotification);
    hearBtn.setButtonText ("Que suene el MIDI entrante");
    resetBtn.setButtonText (juce::String::fromUTF8 ("Reiniciar detecci\xC3\xB3" "n"));
    ownBtn.setButtonText (juce::String::fromUTF8 ("Sonar aqu\xC3\xAD"));
    ownBtn.setToggleState (true, juce::dontSendNotification);
    sendBtn.setButtonText ("Enviar MIDI al otro instrumento");
    ownBtn.onClick = [this]
    {
        stopAll();
        proc.ownSound.store (ownBtn.getToggleState());
    };
    sendBtn.onClick = [this]
    {
        stopAll();
        const bool on = sendBtn.getToggleState();
        proc.sendMidi.store (on);
        if (on) // para no duplicar el sonido, silencia el sintetizador de este plugin
        {
            ownBtn.setToggleState (false, juce::dontSendNotification);
            proc.ownSound.store (false);
        }
    };
    addAndMakeVisible (ownBtn);
    addAndMakeVisible (sendBtn);

    for (auto* t : { &followBtn, &hearBtn, &ownBtn, &sendBtn })
    {
        t->setColour (juce::ToggleButton::textColourId, kInk);
        t->setColour (juce::ToggleButton::tickColourId, kAcc);
        t->setColour (juce::ToggleButton::tickDisabledColourId, kMute);
    }
    hearBtn.onClick = [this] { proc.hearIncoming.store (hearBtn.getToggleState()); };
    resetBtn.onClick = [this]
    {
        proc.resetWeights.store (true);
        detectedIdx = -1;
        detectedText = {};
        repaint();
    };
    addAndMakeVisible (followBtn);
    addAndMakeVisible (hearBtn);
    addAndMakeVisible (resetBtn);
    poller.fn = [this] { pollIncoming(); };
    poller.startTimerHz (10);

    addAndMakeVisible (typeBox);
    addAndMakeVisible (keyBox);
    addAndMakeVisible (playBtn);
    addAndMakeVisible (piano);

    rebuildKeys();

    typeBox.onChange = [this] { rebuildKeys(); refresh(); };
    keyBox.onChange  = [this] { refresh(); };
    playBtn.onClick  = [this] { playSteps (scaleSteps(), 420, currentTitle() + " - escala"); };

    refresh();
}

SandresEditor::~SandresEditor()
{
    poller.stopTimer();
    stopTimer();
    releaseHeld();
}

juce::String SandresEditor::currentTitle() const
{
    const bool minor = typeBox.getSelectedId() > 1;
    const auto idx = (size_t) juce::jmax (0, keyBox.getSelectedId() - 1);
    return u8 (theory::title (keys[idx], minor));
}

void SandresEditor::rebuildKeys()
{
    const bool minor = typeBox.getSelectedId() > 1;
    keys = minor ? theory::MINOR_KEYS : theory::MAJOR_KEYS;
    keyBox.clear (juce::dontSendNotification);
    for (size_t i = 0; i < keys.size(); ++i)
        keyBox.addItem (u8 (theory::title (keys[i], minor)), (int) i + 1);
    keyBox.setSelectedId (1, juce::dontSendNotification);
}

void SandresEditor::refresh()
{
    stopAll();
    const auto idx = (size_t) juce::jmax (0, keyBox.getSelectedId() - 1);
    sc = theory::build (keys[idx], typeBox.getSelectedId() - 1);
    status = {};
    repaint();
}

SandresEditor::Step SandresEditor::noteStep (int i) const
{
    const auto k = (size_t) i;
    return { { sc.midi[k], u8 (sc.notes[k]) } };
}

SandresEditor::Step SandresEditor::chordStep (int i) const
{
    const auto k = (size_t) i;
    Step s;
    for (size_t n = 0; n < 3; ++n)
        s.push_back ({ sc.chordMidi[k][n], u8 (sc.chordNotes[k][n]) });
    return s;
}

std::vector<SandresEditor::Step> SandresEditor::scaleSteps() const
{
    std::vector<Step> v;
    for (int i = 0; i < 7; ++i)
        v.push_back (noteStep (i));
    v.push_back ({ { sc.rootMidi + 12, u8 (sc.notes[0]) } });
    return v;
}

void SandresEditor::releaseHeld()
{
    for (int m : held)
        proc.keyboardState.noteOff (1, m, 0.0f);
    held.clear();
}

void SandresEditor::stopAll()
{
    stopTimer();
    releaseHeld();
    steps.clear();
    stepIdx = 0;
    piano.setLit ({});
}

void SandresEditor::playSteps (std::vector<Step> s, int ms, const juce::String& text)
{
    stopAll();
    steps = std::move (s);
    stepIdx = 0;
    status = text;
    repaint();
    timerCallback();
    startTimer (ms);
}

void SandresEditor::timerCallback()
{
    releaseHeld();

    if (stepIdx >= steps.size())
    {
        stopTimer();
        piano.setLit ({});
        return;
    }

    std::map<int, juce::String> lit;
    for (const auto& n : steps[stepIdx])
    {
        proc.keyboardState.noteOn (1, n.midi, 0.8f);
        held.push_back (n.midi);
        lit[n.midi] = n.name;
    }
    piano.setLit (lit);
    ++stepIdx;
}

//==============================================================================
juce::Rectangle<int> SandresEditor::tableArea() const
{
    return { 20, 130, getWidth() - 40, 3 * 46 + 20 };
}

juce::Rectangle<int> SandresEditor::cell (int row, int col) const
{
    const auto a = tableArea();
    const int labelW = 80;
    const int colW = (a.getWidth() - 20 - labelW) / 7;
    const int y = a.getY() + 10 + row * 46;
    if (col < 0)
        return { a.getX() + 10, y, labelW, 46 };
    return { a.getX() + 10 + labelW + col * colW, y, colW, 46 };
}

void SandresEditor::resized()
{
    typeBox.setBounds (20, 56, 190, 32);
    keyBox.setBounds (220, 56, 190, 32);
    playBtn.setBounds (420, 56, 170, 32);
    piano.setBounds (20, 310, getWidth() - 40, 140);
    followBtn.setBounds (20, 486, 230, 24);
    hearBtn.setBounds (260, 486, 230, 24);
    resetBtn.setBounds (500, 484, 170, 28);
    ownBtn.setBounds (20, 514, 230, 24);
    sendBtn.setBounds (260, 514, 300, 24);
}

void SandresEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);

    g.setColour (kInk);
    g.setFont (sans (24.0f, true));
    g.drawText ("Sandres tonalidades", 20, 12, 500, 32, juce::Justification::centredLeft);

    g.setColour (kMute);
    g.setFont (sans (14.0f));
    g.drawText (status.isEmpty() ? juce::String::fromUTF8 ("Toca una escala, una nota o un acorde para o\xC3\xADrlo")
                                 : status,
                20, 96, getWidth() - 40, 22, juce::Justification::centredLeft);

    const auto area = tableArea().toFloat();
    g.setColour (kCard);
    g.fillRoundedRectangle (area, 12.0f);
    g.setColour (kLine);
    g.drawRoundedRectangle (area, 12.0f, 1.0f);

    // Resalta lo que esta sonando en el otro instrumento
    for (int c = 0; c < 7; ++c)
    {
        const auto k = (size_t) c;
        g.setColour (kAcc.withAlpha (0.28f));
        if (activePcs.count (sc.midi[k] % 12) > 0)
            g.fillRoundedRectangle (cell (0, c).reduced (3).toFloat(), 8.0f);

        bool all = true;
        for (size_t n = 0; n < 3; ++n)
            all = all && activePcs.count (sc.chordMidi[k][n] % 12) > 0;
        if (all)
            g.fillRoundedRectangle (cell (1, c).getUnion (cell (2, c)).reduced (3).toFloat(), 8.0f);
    }

    g.setColour (kInk);
    g.setFont (sans (15.0f, true));
    g.drawText (detectedText.isEmpty() ? juce::String ("Tonalidad detectada: esperando notas MIDI...")
                                       : "Tonalidad detectada: " + detectedText,
                20, 458, getWidth() - 40, 22, juce::Justification::centredLeft);

    const char* labels[3] = { "Notas", "Acorde", "Grado" };
    for (int r = 0; r < 3; ++r)
    {
        g.setColour (kMute);
        g.setFont (mono (14.0f));
        g.drawText (labels[r], cell (r, -1), juce::Justification::centredLeft);

        for (int c = 0; c < 7; ++c)
        {
            const auto k = (size_t) c;
            const std::string& t = r == 0 ? sc.notes[k] : r == 1 ? sc.chord[k] : sc.grade[k];
            g.setColour (c == 0 ? kAcc : (r == 2 ? kMute : kInk));
            g.setFont (mono (18.0f, c == 0));
            g.drawText (u8 (t), cell (r, c), juce::Justification::centred);
        }
    }

    g.setColour (kMute);
    g.setFont (sans (13.0f));
    g.drawText (juce::String::fromUTF8 ("May\xC3\xBAsculas: acorde mayor  \xC2\xB7  min\xC3\xBAsculas: acorde menor  \xC2\xB7  \xC2\xB0 disminuido  \xC2\xB7  + aumentado"),
                20, 548, getWidth() - 40, 22, juce::Justification::centredLeft);
}

void SandresEditor::mouseDown (const juce::MouseEvent& e)
{
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 7; ++c)
            if (cell (r, c).contains (e.getPosition()))
            {
                const auto k = (size_t) c;
                if (r == 0)
                    playSteps (std::vector<Step> { noteStep (c) }, 1500, currentTitle() + " - nota " + u8 (sc.notes[k]));
                else
                    playSteps (std::vector<Step> { chordStep (c) }, 1800, currentTitle() + " - acorde " + u8 (sc.chord[k]));
                return;
            }
}

//==============================================================================
void SandresEditor::applyDetectedKey (int idx)
{
    const bool minor = idx >= 12;
    typeBox.setSelectedId (minor ? 2 : 1, juce::dontSendNotification);
    rebuildKeys();
    keyBox.setSelectedId ((idx % 12) + 1, juce::dontSendNotification);
    refresh();
}

void SandresEditor::pollIncoming()
{
    static const char* chromatic[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    auto nameFor = [this] (int pc) -> juce::String
    {
        for (size_t i = 0; i < 7; ++i)
            if (sc.midi[i] % 12 == pc)
                return u8 (sc.notes[i]);
        return chromatic[pc];
    };

    // Notas que suenan ahora mismo en el otro instrumento
    std::set<int> pcs;
    std::map<int, juce::String> lit;
    for (int m = 0; m < 128; ++m)
        if (proc.activeNotes[(size_t) m].load())
        {
            pcs.insert (m % 12);
            lit[60 + ((m - 60) % 24 + 24) % 24] = nameFor (m % 12);
        }

    if (pcs != activePcs)
    {
        activePcs = pcs;
        repaint();
    }
    if (held.empty()) // no pisa lo que tocas tu con el raton
        piano.setLit (lit);

    // Deteccion de tonalidad con las notas escuchadas
    float w[12], total = 0.0f;
    for (size_t i = 0; i < 12; ++i)
    {
        w[i] = proc.pcWeight[i].load();
        total += w[i];
    }
    if (total < 1.5f)
        return;

    float score[24];
    theory::scoreKeys (w, score);
    int best = 0;
    for (int i = 1; i < 24; ++i)
        if (score[i] > score[best]) best = i;

    if (detectedIdx < 0 || (best != detectedIdx && score[best] > score[detectedIdx] + 0.35f))
    {
        detectedIdx = best;
        const bool minor = best >= 12;
        detectedText = u8 (theory::title ((minor ? theory::MINOR_KEYS : theory::MAJOR_KEYS)[(size_t) (best % 12)], minor));
        if (followBtn.getToggleState())
            applyDetectedKey (best);
        repaint();
    }
}
