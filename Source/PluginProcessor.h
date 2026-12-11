#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Library.h"
#include "DubFX.h"

// parametri del DUB FILTER condivisi dalle voci in un blocco
struct FilterFrame
{
    int mode = 0;            // 0 LP, 1 BP, 2 HP
    float cutoff = 20000, reso = 0, envOct = 0, envDecay = 0.2f, lfoOct = 0, randOct = 0, drift = 0;
    const float* lfo = nullptr;   // valore LFO per campione (-1..1)
    bool bypass = true;
    bool perVoice = true;         // false: il filtro sta più avanti nella catena (sul mix)
};

// filtro DUB sul mix, quando nell'ordine effetti non è il primo
struct BusFilter
{
    dub::SVF f1[2], f2[2];
    float env = 0, envCoef = 0.999f, randOff = 0, g = 1, k = 1.4f, lastFc = 20000;
    int ctr = 0;
    juce::Random rnd;
    void reset() { for (int c = 0; c < 2; ++c) { f1[c].reset(); f2[c].reset(); } env = 0; }
    void trigger (const FilterFrame& ff, float velocity, double sr)
    {
        env = 1.0f;
        envCoef = std::exp (-4.6f / (juce::jmax (0.01f, ff.envDecay) * (float) sr));
        randOff = (rnd.nextFloat() * 2.0f - 1.0f) * ff.randOct + (velocity - 0.75f) * 0.6f;
    }
    void process (float* L, float* R, int n, const FilterFrame& ff, double sr)
    {
        const float fsr = (float) sr;
        for (int i = 0; i < n; ++i)
        {
            env *= envCoef;
            if ((ctr++ & 15) == 0)
            {
                float lfo = ff.lfo != nullptr ? ff.lfo[i] : 0.0f;
                float fc = juce::jlimit (30.0f, fsr * 0.45f, ff.cutoff * std::pow (2.0f, ff.envOct * env + ff.lfoOct * lfo + randOff));
                lastFc = fc;
                g = dub::SVF::gFor (fc, fsr);
                k = 2.0f - 1.92f * ff.reso;
            }
            for (int c = 0; c < 2; ++c)
            {
                float* x = c ? R : L;
                float y = f1[c].process (x[i], g, k, ff.mode);
                if (ff.mode == 0) y = f2[c].process (y, g, 1.414f, 0);
                else if (ff.mode == 1) y *= 1.6f + 2.6f * ff.reso;
                x[i] = y;
            }
        }
    }
};

// inviluppo di volume senza scatti: attacco lineare, decay e release esponenziali dal livello attuale
struct SoftEnv
{
    int stage = 0;          // 0 fermo, 1 attacco, 2 decay/sustain, 3 release
    float v = 0, out = 0, smooth = 0.01f, aInc = 0.01f, dCoef = 0.999f, rCoef = 0.999f, sus = 1;
    void set (float a, float d, float s, float r, double sr)
    {
        smooth = 1.0f - std::exp (-1.0f / (float) (0.0015 * sr));   // levigatura di 1,5 ms sugli spigoli
        aInc = 1.0f / (float) (juce::jmax (0.0001f, a) * sr);
        dCoef = std::exp (-4.6f / (float) (juce::jmax (0.005f, d) * sr));
        rCoef = std::exp (-6.9f / (float) (juce::jmax (0.005f, r) * sr));
        sus = s;
    }
    void noteOn() { stage = 1; }                 // riparte dal livello attuale: niente salti
    void noteOff() { if (stage != 0) stage = 3; }
    void kill() { stage = 0; v = 0; out = 0; }
    bool isActive() const { return stage != 0 || out > 1.0e-5f; }
    inline float next()
    {
        switch (stage)
        {
            case 1: v += aInc; if (v >= 1.0f) { v = 1.0f; stage = 2; } break;
            case 2: v = sus + (v - sus) * dCoef; break;
            case 3: v *= rCoef; if (v < 1.0e-5f) { v = 0; stage = 0; } break;
            default: v = 0;
        }
        out += smooth * (v - out);
        return out;
    }
};

class StabVoice
{
public:
    void start (std::shared_ptr<SampleData> s, int note, float velocity, double hostRate, float tuneSemis,
                const juce::ADSR::Parameters& env, const FilterFrame& ff);
    void stop (bool allowTail);
    void render (float* L, float* R, int n, const FilterFrame& ff, int lfoOffset);
    bool isActive() const { return active; }
    int getNote() const { return note; }
    bool isKeyDown() const { return keyDown; }
    juce::uint64 age = 0;
    void setEnv (const juce::ADSR::Parameters& p) { env.set (p.attack, p.decay, p.sustain, p.release, sr); }
    float lastCutoff = 0;
    float getProgress() const { return (sample != nullptr && sample->buffer.getNumSamples() > 0) ? (float) (pos / sample->buffer.getNumSamples()) : 0.0f; }
    float getLevel() const { return env.out * gain; }

private:
    std::shared_ptr<SampleData> sample;
    double pos = 0, inc = 1, sr = 44100;
    float gain = 1, randOff = 0, fEnv = 0, fEnvCoef = 0.999f, driftPh = 0, driftRate = 0.11f, walk = 0, walkTarget = 0;
    int note = -1, ctr = 0;
    bool active = false, keyDown = false;
    SoftEnv env;
    dub::SVF f1[2], f2[2];
    float g = 1, k = 1.4f;
    juce::Random rnd;
};

class PaffettiProcessor : public juce::AudioProcessor
{
public:
    PaffettiProcessor();
    ~PaffettiProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Paffetti Dub Chords"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- libreria / selezione (thread dei messaggi) ----
    Library& getLibrary() { return library; }
    bool selectSample (const juce::String& categoryId, const juce::String& name);
    bool selectEntry (const LibraryEntry& e);
    juce::String getSelectedCategory() const { return selCategory; }
    juce::String getSelectedName() const { return selName; }
    std::shared_ptr<SampleData> getCurrentSample() const;
    void setUserFolder (const juce::File&);

    // ---- ordine degli effetti ----
    enum FxBlock { fxFilter = 0, fxPhaser, fxFlanger, fxDelay, fxSpring, fxTape, numFx };
    static juce::String fxName (int b);
    std::array<int, numFx> getFxOrder() const;
    void setFxOrder (const std::array<int, numFx>&);
    static std::array<int, numFx> defaultFxOrder() { return { 0, 1, 2, 3, 4, 5 }; }

    // ---- preset (thread dei messaggi) ----
    struct Preset { juce::String id, name, category, sample, samplePath, fxOrder; juce::NamedValueSet params; bool user = false; juce::File file; };
    const juce::Array<Preset>& getPresets() const { return presets; }
    void loadPreset (int index);
    int getPresetIndex() const { return presetIndex; }
    bool saveUserPreset (const juce::String& name);       // salva suono + manopole + ordine effetti
    bool deleteUserPreset (int index);
    juce::File getUserDataFolder() const;
    void setLanguage (int language);                      // lingua dell'interfaccia, salvata per tutti i progetti
    enum SpringModel { springTank = 0, springLong, springMk1 };
    bool isPresetModified() const { return presetModified; }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

    std::atomic<float> meterPeak { 0.0f };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<int> lastNote { -1 };
    std::atomic<int> sampleVersion { 0 };
    std::atomic<float> displayCutoff { 20000.0f }, displayLfo { 0.0f };
    std::atomic<float> playheads[4] = { -1.0f, -1.0f, -1.0f, -1.0f };   // posizione (0..1) delle voci più recenti, -1 = ferma
    std::atomic<int> notesPlayed { 0 };

    static juce::StringArray delayDivisions() { return { "1/16", "1/8T", "1/8", "3/16", "1/4T", "1/4", "3/8", "1/2" }; }
    static juce::StringArray lfoDivisions()   { return { "1/4", "1/2", "1 bar", "2 bar", "4 bar", "8 bar", "16 bar" }; }
    static juce::StringArray filterLfoDivisions() { return { "1/8", "1/4", "1/2", "1 bar", "2 bar", "4 bar", "8 bar", "16 bar", "32 bar" }; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleMidi (const juce::MidiMessage&);
    juce::ADSR::Parameters currentEnv() const;
    static double divToBeats (const juce::String& d);

    Library library;
    juce::Array<Preset> presets;
    int presetIndex = -1;
    bool presetModified = false, loadingPreset = false;
    void loadPresetList();
    void loadUserPresets();
    std::unique_ptr<juce::PropertiesFile> settings;   // impostazioni globali (cartella dei tuoi sample, lingua)
    void saveSetting (const juce::String& key, const juce::String& value);
    std::array<std::atomic<int>, numFx> fxOrder;
    BusFilter busFilter;
    std::atomic<bool> busTrigger { false };
    float busTriggerVel = 0.8f;
    juce::String selPath;
    juce::String selCategory { "MD" }, selName;
    mutable juce::SpinLock sampleLock;
    std::shared_ptr<SampleData> current;
    std::vector<std::shared_ptr<SampleData>> keepAlive;   // i sample vecchi non vengono distrutti nel thread audio

    static constexpr int maxVoices = 16;
    std::array<StabVoice, maxVoices> voices;
    juce::uint64 voiceCounter = 0;

    double sr = 44100.0;
    juce::AudioBuffer<float> work;
    std::vector<float> lfoBuf, sweepBuf;
    dub::LFO filterLfo, sweepLfo;
    float shValue = 0; double lastShCycle = -1;
    juce::Random lfoRnd;
    FilterFrame makeFrame();
    dub::Phaser phaser; dub::Flanger flanger; dub::TapeDelay tape; dub::Spring spring; dub::Hiss hiss[2];
    dub::SpringTank tank, tankLong;       // molla nuova: tre molle corte (TANK) o lunghe (LONG)
    bool springWasOn = false; int lastSpringModel = -1;
    juce::dsp::IIR::Filter<float> lowShelf[2], highShelf[2];
    juce::SmoothedValue<float> volume;
    float lastLow = 999, lastHigh = 999;
    double freeLfoPhase = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PaffettiProcessor)
};
