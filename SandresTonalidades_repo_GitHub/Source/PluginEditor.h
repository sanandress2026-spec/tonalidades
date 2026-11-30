#pragma once
#include <functional>
#include <map>
#include <set>
#include "PluginProcessor.h"
#include "Theory.h"

class PianoView : public juce::Component
{
public:
    void setLit (const std::map<int, juce::String>& m) { if (m != lit) { lit = m; repaint(); } }
    void paint (juce::Graphics& g) override;

private:
    std::map<int, juce::String> lit;
};

class SandresEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SandresEditor (SandresProcessor&);
    ~SandresEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    struct Note { int midi; juce::String name; };
    using Step = std::vector<Note>;

    juce::Rectangle<int> tableArea() const;
    juce::Rectangle<int> cell (int row, int col) const;
    void rebuildKeys();
    void refresh();
    Step noteStep (int i) const;
    Step chordStep (int i) const;
    std::vector<Step> scaleSteps() const;
    void playSteps (std::vector<Step> s, int ms, const juce::String& text);
    void releaseHeld();
    void stopAll();
    void timerCallback() override;
    void pollIncoming();
    void applyDetectedKey (int idx);
    juce::String currentTitle() const;

    SandresProcessor& proc;
    juce::ComboBox typeBox, keyBox;
    juce::TextButton playBtn, resetBtn;
    juce::ToggleButton followBtn, hearBtn, ownBtn, sendBtn;
    PianoView piano;

    struct Poller : juce::Timer
    {
        std::function<void()> fn;
        void timerCallback() override { if (fn) fn(); }
    } poller;

    std::set<int> activePcs;
    int detectedIdx = -1; // 0-11 mayores, 12-23 menores
    juce::String detectedText;

    std::vector<std::string> keys;
    theory::Result sc;
    std::vector<Step> steps;
    size_t stepIdx = 0;
    std::vector<int> held;
    juce::String status;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SandresEditor)
};
