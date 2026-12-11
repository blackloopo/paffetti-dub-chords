#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Lang.h"
#include "BinaryData.h"

using APVTS = juce::AudioProcessorValueTreeState;

static bool orderFromString (const juce::String& str, std::array<int, PaffettiProcessor::numFx>& o);
static juce::String orderToString (const std::array<int, PaffettiProcessor::numFx>& o);

// ======================= voce =======================
void StabVoice::start (std::shared_ptr<SampleData> s, int n, float velocity, double hostRate, float tune,
                       const juce::ADSR::Parameters& env, const FilterFrame& ff)
{
    sample = std::move (s);
    note = n; sr = hostRate;
    // il tasto con la stessa nota della fondamentale, nell'ottava di C3 (60-71), suona l'accordo all'altezza originale
    int home = 60 + (sample->rootMidi % 12);
    inc = std::pow (2.0, (n - home + tune) / 12.0) * sample->sourceRate / hostRate;
    pos = 0;
    gain = 0.35f + 0.65f * velocity;
    this->env.kill();
    this->env.set (env.attack, env.decay, env.sustain, env.release, hostRate);
    this->env.noteOn();
    // ogni colpo ha il suo filtro: un piccolo scarto casuale e l'inviluppo che riparte
    randOff = (rnd.nextFloat() * 2.0f - 1.0f) * ff.randOct + (velocity - 0.75f) * 0.6f;
    fEnv = 1.0f;
    fEnvCoef = std::exp (-4.6f / (juce::jmax (0.01f, ff.envDecay) * (float) hostRate));
    driftPh = rnd.nextFloat(); driftRate = 0.08f + 0.07f * rnd.nextFloat(); walk = walkTarget = 0;
    for (int c = 0; c < 2; ++c) { f1[c].reset(); f2[c].reset(); }
    ctr = 0;
    active = true; keyDown = true;
}

void StabVoice::stop (bool allowTail)
{
    keyDown = false;
    if (allowTail) env.noteOff();
    else { env.kill(); active = false; sample.reset(); }
}

void StabVoice::render (float* L, float* R, int n, const FilterFrame& ff, int lfoOffset)
{
    if (! active || sample == nullptr) return;
    auto& b = sample->buffer;
    const float* sl = b.getReadPointer (0);
    const float* srp = b.getReadPointer (1);
    const int len = b.getNumSamples() - 3;
    const float fsr = (float) sr;
    for (int i = 0; i < n; ++i)
    {
        int ip = (int) pos;
        if (ip >= len) { active = false; break; }
        float f = (float) (pos - ip);
        auto herm = [f] (const float* d, int kk)
        {
            float y0 = d[juce::jmax (0, kk - 1)], y1 = d[kk], y2 = d[kk + 1], y3 = d[kk + 2];
            float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        };
        float e = env.next() * gain;
        // dissolvenza di sicurezza sugli ultimi 256 campioni del sample
        if (ip > len - 256) e *= (float) juce::jlimit (0.0, 1.0, (len - pos) / 256.0);
        float l = herm (sl, ip), r = herm (srp, ip);

        if (! ff.bypass && ff.perVoice)
        {
            fEnv *= fEnvCoef;
            if ((ctr++ & 15) == 0)
            {
                float lfo = ff.lfo != nullptr ? ff.lfo[lfoOffset + i] : 0.0f;
                float oct = ff.envOct * fEnv + ff.lfoOct * lfo + randOff;
                float fc = juce::jlimit (30.0f, fsr * 0.45f, ff.cutoff * std::pow (2.0f, oct));
                lastCutoff = fc;
                g = dub::SVF::gFor (fc, fsr);
                k = 2.0f - 1.92f * ff.reso;           // risonanza: k basso = picco alto
            }
            for (int c = 0; c < 2; ++c)
            {
                float x = c ? r : l;
                float y = f1[c].process (x, g, k, ff.mode);
                if (ff.mode == 0) y = f2[c].process (y, g, 1.414f, 0);   // passa-basso a 24 dB
                else if (ff.mode == 1) y *= 1.6f + 2.6f * ff.reso;      // il passa-banda stretto perde energia: guadagno di compensazione
                if (c) r = y; else l = y;
            }
        }
        L[i] += l * e;
        R[i] += r * e;

        double step = inc;
        if (ff.drift > 0.001f)
        {
            driftPh += driftRate / fsr; if (driftPh >= 1.0f) driftPh -= 1.0f;
            if ((ctr & 511) == 0) walkTarget = rnd.nextFloat() * 2.0f - 1.0f;
            walk += 0.00002f * (walkTarget - walk);
            float cents = ff.drift * (9.0f * std::sin (dub::twoPi * driftPh) + 6.0f * walk);
            step *= std::pow (2.0, cents / 1200.0);
        }
        pos += step;
        if (! env.isActive()) { active = false; break; }
    }
    if (! active) sample.reset();
}

// ======================= parametri =======================
APVTS::ParameterLayout PaffettiProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100)) + "%"; };
    auto ms  = [] (float v, int) { return v >= 1000 ? juce::String (v / 1000.0f, 2) + "s" : juce::String (juce::roundToInt (v)) + "ms"; };
    auto hz  = [] (float v, int) { return v >= 1000 ? juce::String (v / 1000.0f, 1) + "k" : juce::String (juce::roundToInt (v)); };
    auto db  = [] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + "dB"; };
    using P = juce::AudioParameterFloat; using C = juce::AudioParameterChoice; using B = juce::AudioParameterBool;
    using A = juce::AudioParameterFloatAttributes;
    auto add = [&] (auto p) { l.add (std::move (p)); };

    add (std::make_unique<P> (juce::ParameterID { "attack", 1 }, "Attack", juce::NormalisableRange<float> (0.1f, 300.0f, 0.0f, 0.35f), 1.0f, A().withStringFromValueFunction (ms)));
    add (std::make_unique<P> (juce::ParameterID { "decay", 1 }, "Decay", juce::NormalisableRange<float> (30.0f, 4000.0f, 0.0f, 0.4f), 4000.0f,
         A().withStringFromValueFunction ([] (float v, int) { return v >= 3990 ? juce::String ("FULL") : (v >= 1000 ? juce::String (v / 1000.0f, 2) + "s" : juce::String (juce::roundToInt (v)) + "ms"); })));
    add (std::make_unique<P> (juce::ParameterID { "release", 1 }, "Release", juce::NormalisableRange<float> (5.0f, 3000.0f, 0.0f, 0.4f), 250.0f, A().withStringFromValueFunction (ms)));
    add (std::make_unique<P> (juce::ParameterID { "cutoff", 1 }, "Filter", juce::NormalisableRange<float> (60.0f, 20000.0f, 0.0f, 0.25f), 700.0f, A().withStringFromValueFunction (hz)));
    add (std::make_unique<P> (juce::ParameterID { "reso", 1 }, "Reso", juce::NormalisableRange<float> (0.0f, 1.0f), 0.35f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<P> (juce::ParameterID { "tune", 1 }, "Tune", juce::NormalisableRange<float> (-24.0f, 24.0f, 1.0f), 0.0f,
         A().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String ((int) v) + "st"; })));
    add (std::make_unique<C> (juce::ParameterID { "poly", 1 }, "Poly", juce::StringArray { "1", "4", "8" }, 2));

    // DUB FILTER
    add (std::make_unique<C> (juce::ParameterID { "fltMode", 1 }, "Filter Mode", juce::StringArray { "LP", "BP", "HP" }, 1));
    add (std::make_unique<P> (juce::ParameterID { "fltEnv", 1 }, "Filter Env", juce::NormalisableRange<float> (0.0f, 1.0f), 0.45f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<P> (juce::ParameterID { "fltDecay", 1 }, "Filter Decay", juce::NormalisableRange<float> (20.0f, 2000.0f, 0.0f, 0.4f), 260.0f, A().withStringFromValueFunction (ms)));
    add (std::make_unique<B> (juce::ParameterID { "lfoSync", 1 }, "LFO Sync", true));
    add (std::make_unique<C> (juce::ParameterID { "lfoDiv", 1 }, "LFO Rate", filterLfoDivisions(), 5));
    add (std::make_unique<P> (juce::ParameterID { "lfoHz", 1 }, "LFO Hz", juce::NormalisableRange<float> (0.01f, 8.0f, 0.0f, 0.3f), 0.2f,
         A().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + "Hz"; })));
    add (std::make_unique<P> (juce::ParameterID { "lfoDepth", 1 }, "LFO Depth", juce::NormalisableRange<float> (0.0f, 1.0f), 0.4f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<C> (juce::ParameterID { "lfoShape", 1 }, "LFO Shape", juce::StringArray { "SIN", "TRI", "RMP", "S&H" }, 0));
    add (std::make_unique<P> (juce::ParameterID { "fltRand", 1 }, "Random", juce::NormalisableRange<float> (0.0f, 1.0f), 0.25f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<P> (juce::ParameterID { "drift", 1 }, "Drift", juce::NormalisableRange<float> (0.0f, 1.0f), 0.3f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<P> (juce::ParameterID { "dlySweep", 1 }, "Delay Sweep", juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<C> (juce::ParameterID { "dlySweepDiv", 1 }, "Sweep Rate", juce::StringArray { "2", "8", "32" }, 1));

    add (std::make_unique<B> (juce::ParameterID { "dlySync", 1 }, "Delay Sync", true));
    add (std::make_unique<C> (juce::ParameterID { "dlyDiv", 1 }, "Delay Time", delayDivisions(), 3));
    add (std::make_unique<P> (juce::ParameterID { "dlyMs", 1 }, "Delay ms", juce::NormalisableRange<float> (20.0f, 1500.0f, 0.0f, 0.5f), 375.0f, A().withStringFromValueFunction (ms)));
    add (std::make_unique<P> (juce::ParameterID { "dlyFeed", 1 }, "Delay Feedback", juce::NormalisableRange<float> (0.0f, 1.08f), 0.55f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<P> (juce::ParameterID { "dlyWow", 1 }, "Wow", juce::NormalisableRange<float> (0.0f, 1.0f), 0.3f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<P> (juce::ParameterID { "dlyTone", 1 }, "Delay Tone", juce::NormalisableRange<float> (400.0f, 9000.0f, 0.0f, 0.4f), 2600.0f, A().withStringFromValueFunction (hz)));
    add (std::make_unique<P> (juce::ParameterID { "dlyMix", 1 }, "Delay Mix", juce::NormalisableRange<float> (0.0f, 1.0f), 0.4f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<B> (juce::ParameterID { "dlyPing", 1 }, "Ping Pong", false));

    add (std::make_unique<B> (juce::ParameterID { "phSync", 1 }, "Phaser Sync", true));
    add (std::make_unique<C> (juce::ParameterID { "phDiv", 1 }, "Phaser Rate", lfoDivisions(), 3));
    add (std::make_unique<P> (juce::ParameterID { "phHz", 1 }, "Phaser Hz", juce::NormalisableRange<float> (0.02f, 6.0f, 0.0f, 0.35f), 0.25f,
         A().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + "Hz"; })));
    add (std::make_unique<P> (juce::ParameterID { "phDepth", 1 }, "Phaser Depth", juce::NormalisableRange<float> (0.0f, 1.0f), 0.6f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<P> (juce::ParameterID { "phFeed", 1 }, "Phaser Feedback", juce::NormalisableRange<float> (0.0f, 0.9f), 0.35f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<P> (juce::ParameterID { "phMix", 1 }, "Phaser Mix", juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<C> (juce::ParameterID { "phStages", 1 }, "Phaser Stages", juce::StringArray { "4 ST", "8 ST", "12 ST" }, 0));

    add (std::make_unique<B> (juce::ParameterID { "flSync", 1 }, "Flanger Sync", true));
    add (std::make_unique<C> (juce::ParameterID { "flDiv", 1 }, "Flanger Rate", lfoDivisions(), 4));
    add (std::make_unique<P> (juce::ParameterID { "flHz", 1 }, "Flanger Hz", juce::NormalisableRange<float> (0.02f, 6.0f, 0.0f, 0.35f), 0.15f,
         A().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + "Hz"; })));
    add (std::make_unique<P> (juce::ParameterID { "flDepth", 1 }, "Flanger Depth", juce::NormalisableRange<float> (0.0f, 1.0f), 0.45f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<P> (juce::ParameterID { "flFeed", 1 }, "Flanger Feedback", juce::NormalisableRange<float> (-0.95f, 0.95f), -0.3f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<P> (juce::ParameterID { "flMix", 1 }, "Flanger Mix", juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f, A().withStringFromValueFunction (pct)));

    add (std::make_unique<P> (juce::ParameterID { "spMix", 1 }, "Spring", juce::NormalisableRange<float> (0.0f, 1.0f), 0.2f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<P> (juce::ParameterID { "spDecay", 1 }, "Spring Decay", juce::NormalisableRange<float> (0.2f, 0.85f), 0.55f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<P> (juce::ParameterID { "sat", 1 }, "Saturation", juce::NormalisableRange<float> (0.0f, 1.0f), 0.25f, A().withStringFromValueFunction (pct)));
    add (std::make_unique<P> (juce::ParameterID { "hiss", 1 }, "Hiss", juce::NormalisableRange<float> (0.0f, 1.0f), 0.12f, A().withStringFromValueFunction (pct)));

    add (std::make_unique<P> (juce::ParameterID { "low", 1 }, "Low", juce::NormalisableRange<float> (-12.0f, 12.0f), 0.0f, A().withStringFromValueFunction (db)));
    add (std::make_unique<P> (juce::ParameterID { "high", 1 }, "High", juce::NormalisableRange<float> (-12.0f, 12.0f), 0.0f, A().withStringFromValueFunction (db)));
    add (std::make_unique<P> (juce::ParameterID { "volume", 1 }, "Volume", juce::NormalisableRange<float> (-36.0f, 6.0f), -3.0f, A().withStringFromValueFunction (db)));
    // aggiunto nella 0.4 (per questo il numero di versione 2): modello della molla
    add (std::make_unique<C> (juce::ParameterID { "spType", 2 }, "Spring Model", juce::StringArray { "TANK", "LONG", "MK1" }, 0));
    return l;
}

PaffettiProcessor::PaffettiProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int i = 0; i < numFx; ++i) fxOrder[(size_t) i] = i;

    // impostazioni globali: valgono per ogni progetto e ogni nuova istanza del plugin
    juce::PropertiesFile::Options opt;
    opt.applicationName = "Paffetti Dub Chords";
    opt.folderName = "Black Loops" + juce::String (juce::File::getSeparatorString()) + "Paffetti Dub Chords";
    opt.filenameSuffix = ".settings";
    opt.osxLibrarySubFolder = "Application Support";
    settings = std::make_unique<juce::PropertiesFile> (opt);
    lang::set (lang::fromCode (settings->getValue ("language", "en")));
    auto uf = settings->getValue ("userFolder");
    if (uf.isNotEmpty() && juce::File::isAbsolutePath (uf) && juce::File (uf).isDirectory())
        library.setUserFolder (juce::File (uf));

    loadPresetList();
    loadUserPresets();
    // si apre sulla prima categoria (MANGO) e sul primo stab
    auto& cats = library.getCategories();
    if (! cats.isEmpty())
    {
        auto entries = library.getEntries (cats[0].id);
        if (! entries.isEmpty()) selectSample (cats[0].id, entries[0].name);
    }
}

bool PaffettiProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void PaffettiProcessor::prepareToPlay (double rate, int block)
{
    sr = rate;
    work.setSize (2, block);
    lfoBuf.assign ((size_t) juce::jmax (block, 4096), 0.0f);
    sweepBuf.assign ((size_t) juce::jmax (block, 4096), 0.0f);
    phaser.prepare (rate); flanger.prepare (rate); tape.prepare (rate); spring.prepare (rate);
    tank.prepare (rate, 0); tankLong.prepare (rate, 1);
    springWasOn = false; lastSpringModel = -1;
    for (auto& f : lowShelf) f.reset();
    for (auto& f : highShelf) f.reset();
    lastLow = lastHigh = 999;
    volume.reset (rate, 0.05); volume.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("volume")->load()));
    for (auto& v : voices) v.stop (false);
}

juce::ADSR::Parameters PaffettiProcessor::currentEnv() const
{
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    float dec = g ("decay");
    juce::ADSR::Parameters p;
    p.attack = g ("attack") / 1000.0f;
    p.decay = dec >= 3990 ? 0.01f : dec / 1000.0f;
    p.sustain = dec >= 3990 ? 1.0f : 0.0f;
    p.release = g ("release") / 1000.0f;
    return p;
}

FilterFrame PaffettiProcessor::makeFrame()
{
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    FilterFrame f;
    f.mode = (int) g ("fltMode");
    f.cutoff = g ("cutoff");
    f.reso = g ("reso");
    f.envOct = g ("fltEnv") * 5.0f;
    f.envDecay = g ("fltDecay") / 1000.0f;
    f.lfoOct = g ("lfoDepth") * 3.0f;
    f.randOct = g ("fltRand") * 1.2f;
    f.drift = g ("drift");
    f.lfo = lfoBuf.data();
    // filtro tutto aperto e senza modulazioni: passa il sample com'è
    f.bypass = (f.mode == 0 && f.cutoff >= 19000.0f && f.envOct < 0.01f && f.lfoOct < 0.01f && f.reso < 0.05f);
    f.perVoice = fxOrder[0].load() == fxFilter;
    return f;
}

std::shared_ptr<SampleData> PaffettiProcessor::getCurrentSample() const
{
    const juce::SpinLock::ScopedLockType sl (sampleLock);
    return current;
}

void PaffettiProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
    {
        std::shared_ptr<SampleData> s;
        {
            const juce::SpinLock::ScopedTryLockType tl (sampleLock);
            if (tl.isLocked()) s = current;
        }
        if (s == nullptr) return;
        int polyIdx = (int) apvts.getRawParameterValue ("poly")->load();
        int poly = polyIdx == 0 ? 1 : (polyIdx == 1 ? 4 : 8);
        // stessa nota: chiude la precedente (con coda breve)
        for (auto& v : voices) if (v.isActive() && v.getNote() == m.getNoteNumber()) v.stop (true);
        int activeCount = 0;
        for (auto& v : voices) if (v.isActive() && v.isKeyDown()) ++activeCount;
        if (poly == 1) for (auto& v : voices) if (v.isActive() && v.isKeyDown()) v.stop (true);
        StabVoice* target = nullptr;
        for (auto& v : voices) if (! v.isActive()) { target = &v; break; }
        if (poly > 1 && activeCount >= poly)
        {
            // troppe note tenute: la più vecchia sfuma con il suo release
            StabVoice* oldestHeld = nullptr;
            for (auto& v : voices) if (v.isActive() && v.isKeyDown() && (oldestHeld == nullptr || v.age < oldestHeld->age)) oldestHeld = &v;
            if (oldestHeld != nullptr) oldestHeld->stop (true);
        }
        if (target == nullptr)
        {
            // tutte e 16 le voci occupate (raro): si prende quella più silenziosa/vecchia
            StabVoice* oldest = &voices[0];
            for (auto& v : voices) if (v.age < oldest->age) oldest = &v;
            oldest->stop (false); target = oldest;
        }
        busTriggerVel = m.getFloatVelocity();
        ++notesPlayed;
        busTrigger = true;
        target->age = ++voiceCounter;
        target->start (s, m.getNoteNumber(), m.getFloatVelocity(), sr, apvts.getRawParameterValue ("tune")->load(), currentEnv(), makeFrame());
        lastNote = m.getNoteNumber();
    }
    else if (m.isNoteOff())
    {
        for (auto& v : voices) if (v.isActive() && v.isKeyDown() && v.getNote() == m.getNoteNumber()) v.stop (true);
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        for (auto& v : voices) v.stop (m.isAllNotesOff());
    }
}

double PaffettiProcessor::divToBeats (const juce::String& d)
{
    if (d == "1/16") return 0.25;  if (d == "1/8T") return 1.0 / 3.0; if (d == "1/8") return 0.5;
    if (d == "3/16") return 0.75;  if (d == "1/4T") return 2.0 / 3.0; if (d == "1/4") return 1.0;
    if (d == "3/8") return 1.5;    if (d == "1/2") return 2.0;    if (d == "32 bar") return 128.0;
    if (d == "1 bar") return 4.0;  if (d == "2 bar") return 8.0; if (d == "4 bar") return 16.0;
    if (d == "8 bar") return 32.0; if (d == "16 bar") return 64.0;
    return 1.0;
}

void PaffettiProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer (midi, 0, n, true);

    // tempo e posizione dal progetto
    double bpm = 120.0, ppq = 0.0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto p = pos->getPpqPosition()) ppq = *p;
            playing = pos->getIsPlaying();
        }
    hostBpm = bpm;

    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    auto envNow = currentEnv();
    for (auto& v : voices) if (v.isActive()) v.setEnv (envNow);

    buffer.clear();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    if ((int) lfoBuf.size() < n) { lfoBuf.resize ((size_t) n); sweepBuf.resize ((size_t) n); }

    // LFO del DUB FILTER: a tempo (fase agganciata al progetto) o libero
    {
        bool sync = g ("lfoSync") > 0.5f;
        double beats = divToBeats (filterLfoDivisions()[(int) g ("lfoDiv")]);
        double hz = sync ? (bpm / 60.0) / beats : (double) g ("lfoHz");
        if (sync && playing) { double cyc = ppq / beats; filterLfo.phase = cyc - std::floor (cyc); }
        int shape = (int) g ("lfoShape");
        for (int i = 0; i < n; ++i)
        {
            double p = filterLfo.phase; float v;
            switch (shape)
            {
                case 1: v = p < 0.5 ? (float) (4 * p - 1) : (float) (3 - 4 * p); break;
                case 2: v = (float) (1 - 2 * p); break;
                case 3:
                {
                    double cyc = std::floor (filterLfo.phase * 4.0);   // random a gradini, 4 per ciclo
                    if (cyc != lastShCycle) { shValue = lfoRnd.nextFloat() * 2.0f - 1.0f; lastShCycle = cyc; }
                    v = shValue; break;
                }
                default: v = std::sin (dub::twoPi * (float) p);
            }
            lfoBuf[(size_t) i] = v;
            filterLfo.advance (hz, sr);
        }
        displayLfo = lfoBuf[(size_t) (n - 1)];
        // sweep del delay: LFO lento a tempo (2, 8 o 32 battute)
        static const double sweepBars[] = { 2.0, 8.0, 32.0 };
        double sb = sweepBars[(int) g ("dlySweepDiv")] * 4.0;
        if (playing) { double cyc = ppq / sb; sweepLfo.phase = cyc - std::floor (cyc); }
        for (int i = 0; i < n; ++i) { sweepBuf[(size_t) i] = std::sin (dub::twoPi * (float) sweepLfo.phase); sweepLfo.advance ((bpm / 60.0) / sb, sr); }
    }
    auto frame = makeFrame();

    // voci, spezzate sugli eventi MIDI
    int cursor = 0;
    for (const auto meta : midi)
    {
        int at = juce::jlimit (0, n, meta.samplePosition);
        for (auto& v : voices) v.render (L + cursor, R + cursor, at - cursor, frame, cursor);
        cursor = at;
        handleMidi (meta.getMessage());
    }
    for (auto& v : voices) v.render (L + cursor, R + cursor, n - cursor, frame, cursor);
    midi.clear();
    {
        float fcShow = frame.bypass ? 20000.0f : frame.cutoff * std::pow (2.0f, frame.lfoOct * lfoBuf[(size_t) (n - 1)]);
        juce::uint64 newest = 0;
        for (auto& v : voices) if (v.isActive() && v.age >= newest && ! frame.bypass) { newest = v.age; fcShow = v.lastCutoff; }
        displayCutoff = fcShow;
        // cursori per lo schermino: le 4 voci più recenti
        std::array<const StabVoice*, 4> top { nullptr, nullptr, nullptr, nullptr };
        for (auto& v : voices)
            if (v.isActive())
                for (int k = 0; k < 4; ++k)
                    if (top[(size_t) k] == nullptr || v.age > top[(size_t) k]->age)
                    { for (int j = 3; j > k; --j) top[(size_t) j] = top[(size_t) (j - 1)]; top[(size_t) k] = &v; break; }
        for (int k = 0; k < 4; ++k) playheads[k] = top[(size_t) k] != nullptr ? top[(size_t) k]->getProgress() : -1.0f;
    }

    auto lfoRate = [&] (const char* syncId, const char* divId, const char* hzId, juce::StringArray divs)
    {
        if (g (syncId) > 0.5f)
            return (bpm / 60.0) / divToBeats (divs[(int) g (divId)]);
        return (double) g (hzId);
    };
    auto syncPhase = [&] (dub::LFO& lfo, const char* syncId, const char* divId, juce::StringArray divs)
    {
        if (playing && g (syncId) > 0.5f)
        {
            double cyc = ppq / divToBeats (divs[(int) g (divId)]);
            lfo.phase = cyc - std::floor (cyc);
        }
    };

    // catena effetti nell'ordine scelto nel pannello ROUTING
    std::array<int, numFx> order;
    for (int i = 0; i < numFx; ++i) order[(size_t) i] = fxOrder[(size_t) i].load();
    if (busTrigger.exchange (false)) busFilter.trigger (frame, busTriggerVel, sr);

    for (int slot = 0; slot < numFx; ++slot)
    {
        switch (order[(size_t) slot])
        {
            case fxFilter:
                // il filtro per voce sta già nelle voci; più avanti nella catena lavora sul mix (e sulle ripetizioni)
                if (slot > 0 && ! frame.bypass)
                {
                    busFilter.process (L, R, n, frame, sr);
                    displayCutoff = busFilter.lastFc;
                }
                break;

            case fxPhaser:
                if (g ("phMix") > 0.001f)
                {
                    syncPhase (phaser.lfo, "phSync", "phDiv", lfoDivisions());
                    int st = (int) g ("phStages"); int stages = st == 0 ? 4 : (st == 1 ? 8 : 12);
                    phaser.process (L, R, n, stages, lfoRate ("phSync", "phDiv", "phHz", lfoDivisions()), g ("phDepth"), g ("phFeed"), g ("phMix"));
                }
                break;

            case fxFlanger:
                if (g ("flMix") > 0.001f)
                {
                    syncPhase (flanger.lfo, "flSync", "flDiv", lfoDivisions());
                    flanger.process (L, R, n, lfoRate ("flSync", "flDiv", "flHz", lfoDivisions()), g ("flDepth"), g ("flFeed"), g ("flMix"));
                }
                break;

            case fxDelay:
            {
                // tape delay: sempre in funzione (le code continuano anche abbassando il mix)
                double secs = g ("dlySync") > 0.5f ? divToBeats (delayDivisions()[(int) g ("dlyDiv")]) * 60.0 / bpm : g ("dlyMs") / 1000.0;
                tape.process (L, R, n, (float) (secs * sr), g ("dlyFeed"), g ("dlyWow"), g ("dlyTone"), g ("dlyMix"), g ("dlyPing") > 0.5f,
                              g ("dlySweep"), sweepBuf.data());
                break;
            }

            case fxSpring:
            {
                const bool on = g ("spMix") > 0.001f;
                const int model = (int) g ("spType");
                if (on)
                {
                    // molla appena accesa o modello cambiato: riparte pulita, senza code vecchie
                    if (! springWasOn || model != lastSpringModel)
                    {
                        if (model == springMk1) spring.reset(); else if (model == springLong) tankLong.reset(); else tank.reset();
                    }
                    if (model == springMk1)       spring.process (L, R, n, g ("spDecay"), g ("spMix"));
                    else if (model == springLong) tankLong.process (L, R, n, g ("spDecay"), g ("spMix"));
                    else                          tank.process (L, R, n, g ("spDecay"), g ("spMix"));
                }
                springWasOn = on; lastSpringModel = model;
                break;
            }

            case fxTape:
            {
                // saturazione nastro + fruscio
                float sat = g ("sat"), hs = g ("hiss");
                if (sat > 0.001f || hs > 0.001f)
                {
                    float drive = 1.0f + sat * 5.0f, norm = 1.0f / std::tanh (drive * 0.7f);
                    for (int i = 0; i < n; ++i)
                    {
                        if (sat > 0.001f)
                        {
                            L[i] = juce::jmap (sat, L[i], std::tanh (drive * 0.7f * L[i] + 0.04f * sat * L[i] * L[i]) * norm * 0.7f);
                            R[i] = juce::jmap (sat, R[i], std::tanh (drive * 0.7f * R[i] + 0.04f * sat * R[i] * R[i]) * norm * 0.7f);
                        }
                        if (hs > 0.001f) { L[i] += hiss[0].next() * hs * 0.006f; R[i] += hiss[1].next() * hs * 0.006f; }
                    }
                }
                break;
            }
            default: break;
        }
    }

    // EQ e volume
    float lo = g ("low"), hi = g ("high");
    if (lo != lastLow || hi != lastHigh)
    {
        auto lc = juce::dsp::IIR::Coefficients<float>::makeLowShelf (sr, 120.0, 0.7, juce::Decibels::decibelsToGain (lo));
        auto hc = juce::dsp::IIR::Coefficients<float>::makeHighShelf (sr, 5000.0, 0.7, juce::Decibels::decibelsToGain (hi));
        for (int c = 0; c < 2; ++c) { *lowShelf[c].coefficients = *lc; *highShelf[c].coefficients = *hc; }
        lastLow = lo; lastHigh = hi;
    }
    volume.setTargetValue (juce::Decibels::decibelsToGain (g ("volume")));
    float peak = 0;
    for (int i = 0; i < n; ++i)
    {
        float gv = volume.getNextValue();
        float l = L[i], r = R[i];
        if (lo != 0.0f) { l = lowShelf[0].processSample (l); r = lowShelf[1].processSample (r); }
        if (hi != 0.0f) { l = highShelf[0].processSample (l); r = highShelf[1].processSample (r); }
        l *= gv; r *= gv;
        if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0; }
        // limitatore morbido: sopra -2 dB arrotonda, non supera mai 0 dB
        auto soft = [] (float x) { float a = std::abs (x); if (a <= 0.8f) return x; float y = 0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f); return x < 0 ? -y : y; };
        l = soft (l); r = soft (r);
        L[i] = l; R[i] = r;
        peak = juce::jmax (peak, std::abs (l), std::abs (r));
    }
    meterPeak = juce::jmax (peak, meterPeak.load() * 0.9f);
}

// ======================= libreria =======================
bool PaffettiProcessor::selectSample (const juce::String& cat, const juce::String& name)
{
    auto* e = library.find (cat, name);
    if (e == nullptr) return false;
    return selectEntry (*e);
}

bool PaffettiProcessor::selectEntry (const LibraryEntry& entry)
{
    const juce::String cat = entry.category, name = entry.name;
    auto s = library.load (entry);
    if (s == nullptr) return false;
    selPath = cat == "MY" ? entry.file.getFullPathName() : juce::String();
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        if (current != nullptr) keepAlive.push_back (current);
        current = s;
    }
    // libera i sample vecchi non più usati dalle voci (rimangono solo gli ultimi)
    while (keepAlive.size() > 12) keepAlive.erase (keepAlive.begin());
    selCategory = cat; selName = name;
    if (! loadingPreset && presetIndex >= 0) presetModified = true;   // sample cambiato a mano dopo un preset
    ++sampleVersion;
    return true;
}

void PaffettiProcessor::loadPresetList()
{
    auto json = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::presets_json, BinaryData::presets_jsonSize));
    if (auto* arr = json.getProperty ("presets", {}).getArray())
        for (auto& v : *arr)
        {
            Preset p;
            p.id = v.getProperty ("id", {}).toString();
            p.name = v.getProperty ("name", {}).toString();
            p.category = v.getProperty ("cat", {}).toString();
            p.sample = v.getProperty ("sample", {}).toString();
            p.fxOrder = v.getProperty ("fxOrder", {}).toString();
            if (auto* obj = v.getProperty ("params", {}).getDynamicObject())
                p.params = obj->getProperties();
            presets.add (p);
        }
}

void PaffettiProcessor::loadPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size())) return;
    auto& p = presets.getReference (index);
    loadingPreset = true;
    // tutti i parametri tornano al valore iniziale, poi si applicano quelli del preset
    for (auto* prm : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            float v01 = r->getDefaultValue();
            if (p.params.contains (r->getParameterID()))
                v01 = r->convertTo0to1 ((float) (double) p.params[r->getParameterID()]);
            r->beginChangeGesture();
            r->setValueNotifyingHost (v01);
            r->endChangeGesture();
        }
    bool ok = selectSample (p.category, p.sample);
    if (! ok && p.category == "MY" && p.samplePath.isNotEmpty() && juce::File (p.samplePath).existsAsFile())
        selectEntry (Library::entryForFile (juce::File (p.samplePath)));
    // ogni preset porta il suo ordine effetti (quelli di fabbrica senza indicazione usano l'ordine standard)
    std::array<int, numFx> o = defaultFxOrder();
    if (p.fxOrder.isNotEmpty()) orderFromString (p.fxOrder, o);
    setFxOrder (o);
    presetIndex = index;
    presetModified = false;
    loadingPreset = false;
    ++sampleVersion;
}

void PaffettiProcessor::saveSetting (const juce::String& key, const juce::String& value)
{
    if (settings == nullptr) return;
    settings->reload();                 // un'altra istanza può aver scritto nel frattempo: non si perde niente
    settings->setValue (key, value);
    settings->saveIfNeeded();
}

void PaffettiProcessor::setUserFolder (const juce::File& f)
{
    library.setUserFolder (f);
    saveSetting ("userFolder", f.getFullPathName());
}

void PaffettiProcessor::setLanguage (int language)
{
    lang::set (language);
    saveSetting ("language", lang::code (lang::get()));
}

juce::String PaffettiProcessor::fxName (int b)
{
    switch (b)
    {
        case fxFilter: return "DUB FILTER";
        case fxPhaser: return "PHASER";
        case fxFlanger: return "FLANGER";
        case fxDelay: return "TAPE DELAY";
        case fxSpring: return "SPRING";
        case fxTape: return "TAPE SAT";
        default: return {};
    }
}

std::array<int, PaffettiProcessor::numFx> PaffettiProcessor::getFxOrder() const
{
    std::array<int, numFx> o;
    for (int i = 0; i < numFx; ++i) o[(size_t) i] = fxOrder[(size_t) i].load();
    return o;
}

static bool validOrder (const std::array<int, PaffettiProcessor::numFx>& o)
{
    std::array<bool, PaffettiProcessor::numFx> seen {};
    for (int v : o) { if (v < 0 || v >= PaffettiProcessor::numFx || seen[(size_t) v]) return false; seen[(size_t) v] = true; }
    return true;
}

static juce::String orderToString (const std::array<int, PaffettiProcessor::numFx>& o)
{
    juce::StringArray s; for (int v : o) s.add (juce::String (v)); return s.joinIntoString (",");
}

static bool orderFromString (const juce::String& str, std::array<int, PaffettiProcessor::numFx>& o)
{
    auto t = juce::StringArray::fromTokens (str, ",", "");
    if (t.size() != PaffettiProcessor::numFx) return false;
    for (int i = 0; i < PaffettiProcessor::numFx; ++i) o[(size_t) i] = t[i].getIntValue();
    return validOrder (o);
}

void PaffettiProcessor::setFxOrder (const std::array<int, numFx>& o)
{
    if (! validOrder (o)) return;
    bool filterMoved = (o[0] == fxFilter) != (fxOrder[0].load() == fxFilter);
    for (int i = 0; i < numFx; ++i) fxOrder[(size_t) i] = o[(size_t) i];
    if (filterMoved) busFilter.reset();
    if (! loadingPreset && presetIndex >= 0) presetModified = true;
}

juce::File PaffettiProcessor::getUserDataFolder() const
{
    auto f = settings != nullptr ? settings->getFile().getParentDirectory()
                                 : juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
    return f;
}

void PaffettiProcessor::loadUserPresets()
{
    // i preset di fabbrica restano in testa, quelli tuoi in fondo
    for (int i = presets.size(); --i >= 0;) if (presets[i].user) presets.remove (i);
    auto dir = getUserDataFolder().getChildFile ("Presets");
    auto files = dir.findChildFiles (juce::File::findFiles, false, "*.pdcpreset");
    files.sort();
    for (auto& f : files)
    {
        auto v = juce::JSON::parse (f);
        if (! v.isObject()) continue;
        Preset p;
        p.user = true; p.file = f;
        p.name = v.getProperty ("name", f.getFileNameWithoutExtension()).toString();
        p.category = v.getProperty ("cat", {}).toString();
        p.sample = v.getProperty ("sample", {}).toString();
        p.samplePath = v.getProperty ("samplePath", {}).toString();
        p.fxOrder = v.getProperty ("fxOrder", {}).toString();
        if (auto* obj = v.getProperty ("params", {}).getDynamicObject()) p.params = obj->getProperties();
        presets.add (p);
    }
}

bool PaffettiProcessor::saveUserPreset (const juce::String& rawName)
{
    auto name = rawName.trim().substring (0, 40);
    if (name.isEmpty()) return false;
    auto dir = getUserDataFolder().getChildFile ("Presets");
    if (! dir.createDirectory()) return false;
    juce::DynamicObject::Ptr obj = new juce::DynamicObject(), prm = new juce::DynamicObject();
    obj->setProperty ("name", name);
    obj->setProperty ("cat", selCategory);
    obj->setProperty ("sample", selName);
    if (selCategory == "MY") obj->setProperty ("samplePath", selPath);
    obj->setProperty ("fxOrder", orderToString (getFxOrder()));
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
            prm->setProperty (r->getParameterID(), (double) r->convertFrom0to1 (r->getValue()));
    obj->setProperty ("params", juce::var (prm.get()));
    auto safe = juce::File::createLegalFileName (name);
    auto f = dir.getChildFile (safe + ".pdcpreset");
    if (! f.replaceWithText (juce::JSON::toString (juce::var (obj.get())))) return false;
    loadUserPresets();
    for (int i = 0; i < presets.size(); ++i)
        if (presets[i].user && presets[i].file == f) { presetIndex = i; presetModified = false; }
    ++sampleVersion;
    return true;
}

bool PaffettiProcessor::deleteUserPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size()) || ! presets[index].user) return false;
    presets[index].file.deleteFile();
    if (presetIndex == index) presetIndex = -1;
    else if (presetIndex > index) --presetIndex;
    loadUserPresets();
    ++sampleVersion;
    return true;
}

void PaffettiProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("category", selCategory, nullptr);
    state.setProperty ("sample", selName, nullptr);
    state.setProperty ("userFolder", library.getUserFolder().getFullPathName(), nullptr);
    state.setProperty ("samplePath", selPath, nullptr);
    state.setProperty ("fxOrder", orderToString (getFxOrder()), nullptr);
    state.setProperty ("stateVersion", 4, nullptr);
    const bool hasPreset = juce::isPositiveAndBelow (presetIndex, presets.size());
    // il preset si ritrova dal suo identificativo (di fabbrica) o dal nome (i tuoi): i nomi a schermo possono cambiare
    state.setProperty ("presetId", hasPreset && ! presets[presetIndex].user ? presets[presetIndex].id : juce::String(), nullptr);
    state.setProperty ("presetName", hasPreset && presets[presetIndex].user ? presets[presetIndex].name : juce::String(), nullptr);
    state.setProperty ("preset", presetIndex, nullptr);
    state.setProperty ("presetModified", presetModified, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void PaffettiProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (! state.isValid()) return;
        auto uf = state.getProperty ("userFolder").toString();
        if (uf.isNotEmpty() && juce::File::isAbsolutePath (uf)) library.setUserFolder (juce::File (uf));
        auto cat = state.getProperty ("category").toString();
        auto nm = state.getProperty ("sample").toString();
        int pi = (int) state.getProperty ("preset", -1);
        bool pm = (bool) state.getProperty ("presetModified", false);
        // progetti salvati prima della 0.4: la molla resta quella di allora (MK1), così il suono è identico
        if (! state.hasProperty ("stateVersion"))
        {
            bool found = false;
            for (auto c : state) if (c.getProperty ("id").toString() == "spType") found = true;
            if (! found)
            {
                juce::ValueTree c ("PARAM");
                c.setProperty ("id", "spType", nullptr);
                c.setProperty ("value", (float) springMk1, nullptr);
                state.appendChild (c, nullptr);
            }
        }
        apvts.replaceState (state);
        loadingPreset = true;
        bool ok = cat.isNotEmpty() && selectSample (cat, nm);
        auto sp = state.getProperty ("samplePath").toString();
        if (! ok && cat == "MY" && sp.isNotEmpty() && juce::File (sp).existsAsFile())
            selectEntry (Library::entryForFile (juce::File (sp)));   // il tuo sample anche se hai cambiato cartella
        std::array<int, numFx> o = defaultFxOrder();
        auto os = state.getProperty ("fxOrder").toString();
        if (os.isNotEmpty()) orderFromString (os, o);
        setFxOrder (o);
        loadingPreset = false;
        // il preset si ritrova dall'identificativo o dal nome (l'elenco può cambiare tra una versione e l'altra);
        // i progetti vecchi hanno solo il numero, e i primi 90 preset non hanno cambiato posto
        auto pid = state.getProperty ("presetId").toString();
        auto pn = state.getProperty ("presetName").toString();
        if (pid.isNotEmpty())     { pi = -1; for (int i = 0; i < presets.size(); ++i) if (! presets[i].user && presets[i].id == pid) { pi = i; break; } }
        else if (pn.isNotEmpty()) { pi = -1; for (int i = 0; i < presets.size(); ++i) if (presets[i].user && presets[i].name == pn) { pi = i; break; } }
        presetIndex = juce::isPositiveAndBelow (pi, presets.size()) ? pi : -1;
        presetModified = pm;
    }
}

juce::AudioProcessorEditor* PaffettiProcessor::createEditor() { return new PaffettiEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PaffettiProcessor(); }
