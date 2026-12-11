#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <tuple>
#include <vector>

class BaixoEBPAudioProcessor final : public juce::AudioProcessor
{
public:
    BaixoEBPAudioProcessor();
    ~BaixoEBPAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Baixo EBP"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Padrao"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---- estado p/ a GUI (teclado visivel) ----
    std::atomic<bool> noteActive[128] = {};
    std::atomic<int> lastNote { -1 };
    std::atomic<bool> pedalDown[16] = {}; // pedal de sustain (CC64) por canal — LED na GUI le daqui
    std::atomic<int> lastVelocity { 0 };
    std::atomic<int> loadedCount { 0 };
    std::atomic<bool> usingFallback { true };
    std::atomic<float> libraryTrim { 1.0f }; // nivelacao automatica por biblioteca
    std::atomic<int> sampleMin { -1 }; // faixa coberta pela biblioteca (nota mais baixa)
    std::atomic<int> sampleMax { -1 }; // (nota mais alta) -1 = desconhecida
    std::atomic<bool> hasSustain { false }; // biblioteca tem samples de sustain (artic 0)
    std::atomic<int> transposeCorrection { 0 }; // +12 se os samples soam 1 oitava abaixo do pitch_keycenter (convencao de pitch escrito)

    // ---- samples ----
    void loadSamplesAsync(const juce::File& rootFolder); // pasta (Growlybass) ou arquivo .sfz
    juce::File getSamplesRoot() const; // efetiva: env > escolha do usuario > padrao da instancia
    void setSamplesRootChoice(const juce::File& dir);
    juce::String getSamplesRootChoice() const { std::lock_guard<std::mutex> l(rootMutex); return chosenRoot; }
    juce::String getSampleRoot() const { std::lock_guard<std::mutex> l(rootMutex); return sampleRoot; }
    juce::String getSampleFile() const { std::lock_guard<std::mutex> l(rootMutex); return sampleFile; }
    static juce::File defaultSamplesRoot();

    // ---- amplificador (convolucao, como o Convolution Amp/Cab do REAPER) ----
    struct AmpModelInfo { juce::String label; juce::File file; int kind = 0; juce::String group; }; // kind: 0 off, 3 arquivo IR encontrado em disco; group = classe (pasta)
    static std::vector<AmpModelInfo> ampModels();
    void loadAmpModel(int index); // chamado da GUI/prepare; thread-safe
    void guiNoteOn(int note, int velocity);
    void guiNoteOff(int note);

    static juce::String noteNamePt(int midi);
    static double noteFrequency(int midi) { return 440.0 * std::pow(2.0, (midi - 69) / 12.0); }

private:
    struct SampleBuffer
    {
        juce::AudioBuffer<float> buffer;
        int rootNote = 60;      // centro MIDI gravado
        int zoneLo = 0, zoneHi = 127; // zona real do .sfz (lokey/hikey)
        int layer = 2;          // 0 pp, 1 p, 2 f, 3 ff
        int articulation = 0;   // 0 sustain, 1 staccato, 2 release
        double fileSR = 44100.0;
    };
    using SamplePtr = std::shared_ptr<SampleBuffer>;

    struct Voice
    {
        bool active = false;
        int note = -1;
        int channel = 0;
        float velocity = 0.8f;          // 0..1
        SamplePtr sample;               // null => synth fallback
        SamplePtr releaseSample;
        double pos = 0.0;               // posicao no sample (amostras do arquivo)
        double step = 1.0;              // incremento por amostra de saida
        double synthPhase = 0.0;
        double freq = 55.0;
        double age = 0.0;               // amostras desde o noteOn
        float relGain = 1.0f;
        bool releasing = false;         // soltou: fade curto ou sample de release
        bool sustainedPending = false;  // soltou com pedal pressionado: solta quando o pedal sobe
        bool releasePlaying = false;
        float fadeGain = 1.0f;
    };

    std::map<std::tuple<int, int, int>, std::vector<SamplePtr>> library; // (artic, centro, layer) -> RR
    std::mutex libraryMutex;

    SamplePtr pickSample(int midiNote, float vel01);
    SamplePtr pickRelease(int midiNote);
    static int layerForVelocity(float vel01);

    void handleNoteOn(int note, int velocity, int channel);
    void handleNoteOff(int note, int channel);
    void handlePedal(int channel, bool down);
    void startVoiceRelease(Voice& v);
    void renderSegment(juce::AudioBuffer<float>& buffer, int start, int numSamples);
    void finishLoading(int loaded);

    std::array<Voice, 24> voices;
    juce::dsp::Convolution convolver;
    std::atomic<int> lastAmpModel { -1 };
    double currentSR = 44100.0;
    float lpStateL = 0.0f, lpStateR = 0.0f;

    struct GuiEvent { int type; int note; int velocity; }; // type 1=on 2=off
    std::mutex guiMutex;
    std::vector<GuiEvent> guiQueue;

    mutable std::mutex rootMutex;
    juce::String sampleRoot;
    juce::String sampleFile;
    juce::String chosenRoot; // pasta-raiz escolhida pelo usuario (botao Bibliotecas...)
    std::thread loadThread;
    std::atomic<bool> shuttingDown { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BaixoEBPAudioProcessor)
};
