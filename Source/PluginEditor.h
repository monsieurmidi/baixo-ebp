#pragma once
#include "PluginProcessor.h"
#include <map>

class BaixoEBPEditor final : public juce::AudioProcessorEditor,
                             public juce::Timer
{
public:
    explicit BaixoEBPEditor(BaixoEBPAudioProcessor& p);
    ~BaixoEBPEditor() override = default;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void timerCallback() override;

    bool keyPressed(const juce::KeyPress& key) override;
    bool keyStateChanged(bool isKeyDown) override;

private:
    BaixoEBPAudioProcessor& processor;

    // teclado visivel (desenha e recebe clique/arraste)
    struct KeyboardView final : public juce::Component
    {
        BaixoEBPAudioProcessor& proc;
        static constexpr int lowNote = 21;    // A0
        static constexpr int numNotes = 88;   // A0 ate C8
        int pressedNote = -1;

        explicit KeyboardView(BaixoEBPAudioProcessor& p) : proc(p) {}
        void paint(juce::Graphics& g) override;
        void mouseDown(const juce::MouseEvent& e) override;
        void mouseDrag(const juce::MouseEvent& e) override;
        void mouseUp(const juce::MouseEvent& e) override;
        int noteAt(const juce::Point<int>& pos, int& velOut) const;
        bool isBlack(int midi) const;
    };
    KeyboardView keyboard;

    juce::Slider volumeSlider, toneSlider, releaseSlider, driveSlider, preampSlider;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SliderAttachment> volumeAtt, toneAtt, releaseAtt, driveAtt, preampAtt;

    juce::Label volumeLabel, toneLabel, releaseLabel, libLabel, driveLabel, preampLabel, ampLabel;
    juce::Label statusLabel;
    std::vector<juce::String> libLabels;
    std::vector<std::vector<juce::File>> libVarFiles;
    std::map<int, juce::File> menuFileById;

    // botao de menu em cascata (Biblioteca e Amplificador): hover/click abre o menu
    struct MenuButton final : public juce::Component
    {
        enum Kind { Library, Amp };
        BaixoEBPEditor& ed;
        Kind kind;
        bool menuOpen = false;
        juce::String text;
        MenuButton(BaixoEBPEditor& e, Kind k) : ed(e), kind(k) {}
        void paint(juce::Graphics& g) override;
        void mouseEnter(const juce::MouseEvent&) override;
        void mouseDown(const juce::MouseEvent&) override;
    };
    MenuButton libraryButton, ampButton;

    // LED do pedal de sustain (CC64)
    struct SustainLed final : public juce::Component
    {
        BaixoEBPEditor& ed;
        explicit SustainLed(BaixoEBPEditor& e) : ed(e) {}
        void paint(juce::Graphics& g) override;
    };
    SustainLed sustainLed;
    juce::Label sustainLabel;

    juce::TextButton samplesButton { "Bibliotecas..." };
    juce::Image bassPhoto;
    juce::Label rangeLabel;

    std::unique_ptr<juce::FileChooser> fileChooser;
    std::map<int, int> pcKeyToNote; // teclas do PC -> nota (keyCode -> midi)
    int lastShownNote = -2;
    int lastShownCount = -1;
    int lastShownMin = -2, lastShownMax = -2;
    juce::String lastShownSampleFile;
    int lastShownAmp = -2;
    std::map<int, int> ampIdById;

    void updateRangeLabel();
    void refreshLibraryMenu();
    void showMenuFor(MenuButton* button);
    void showLibraryMenu(MenuButton* button);
    void showAmpMenu(MenuButton* button);
    void updateAmpButtonText();
    void updateLibraryButtonText();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BaixoEBPEditor)
};
