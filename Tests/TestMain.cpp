// Banco di prova: suona il plugin offline e fotografa l'interfaccia (solo per verifica, non va nel plugin)
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/Lang.h"

struct FakePlayHead : juce::AudioPlayHead
{
    double bpm = 126, ppq = 0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing); return p;
    }
};

static void setP (PaffettiProcessor& p, const char* id, float v)
{
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    juce::File outDir (argc > 1 ? argv[1] : "/tmp/pdc_test");
    outDir.createDirectory();

    auto proc = std::make_unique<PaffettiProcessor>();
    auto& lib = proc->getLibrary();
    std::cout << "Cartella libreria: " << lib.getFactoryFolder().getFullPathName() << "\n";
    int total = 0;
    for (auto& c : lib.getCategories()) { auto n = lib.getEntries (c.id).size(); total += n; std::cout << "  " << c.id << " " << c.name << ": " << n << "\n"; }
    std::cout << "Totale stab: " << total << "\n";

    // riconoscimento tonalità dai nomi dei sample utente
    for (auto s : { "Cm7 stab", "my_F#min_chord", "Eb sus", "loop 01", "Bb9", "Dark A minor" })
        std::cout << "  radice di '" << s << "' = " << Library::parseRootFromName (s, -1) << "\n";

    // ogni stab della libreria deve caricarsi pieno
    {
        int ok = 0, ko = 0;
        for (auto& c : lib.getCategories())
            for (auto& e : lib.getEntries (c.id))
            {
                auto s = lib.load (e);
                if (s != nullptr && s->buffer.getMagnitude (0, 0, s->buffer.getNumSamples()) > 0.3f) ++ok;
                else { ++ko; std::cout << "  NON VALIDO: " << e.name << "\n"; }
            }
        std::cout << "Stab caricati correttamente: " << ok << ", non validi: " << ko << "\n";
    }

    const double sr = 48000; const int block = 256;
    FakePlayHead ph; proc->setPlayHead (&ph);
    proc->setPlayConfigDetails (0, 2, sr, block);
    proc->prepareToPlay (sr, block);

    // impostazione "Mango": passa-banda, LFO 4 battute, inviluppo, random, deriva, delay 3/16 con sweep
    setP (*proc, "fltMode", 1); setP (*proc, "cutoff", 750.0f); setP (*proc, "reso", 0.4f); setP (*proc, "fltEnv", 0.45f);
    setP (*proc, "fltDecay", 280.0f); setP (*proc, "lfoDiv", 5); setP (*proc, "lfoDepth", 0.45f); setP (*proc, "fltRand", 0.3f);
    setP (*proc, "drift", 0.35f); setP (*proc, "dlyDiv", 3); setP (*proc, "dlyFeed", 0.58f); setP (*proc, "dlyMix", 0.38f);
    setP (*proc, "dlySweep", 0.5f); setP (*proc, "dlySweepDiv", 0); setP (*proc, "spMix", 0.22f); setP (*proc, "hiss", 0.25f);
    setP (*proc, "release", 400.0f);

    const double spb = 60.0 / ph.bpm * sr;          // campioni per battito
    const int bars = 32;
    juce::AudioBuffer<float> out (2, (int) ((bars * 4 + 8) * spb));
    out.clear();
    juce::AudioBuffer<float> buf (2, block);
    struct Ev { double t; int note; bool on; };
    std::vector<Ev> evs;
    const int prog[] = { 66, 66, 64, 69 };          // F#m – F#m – E – A (registro di C3)
    for (int bar = 0; bar < bars; ++bar)
        for (double b : { 0.5, 1.5, 2.5, 3.5 })
        {
            double t = (bar * 4 + b) * spb;
            int nt = prog[(bar / 2) % 4];
            evs.push_back ({ t, nt, true });
            evs.push_back ({ t + spb * 0.25, nt, false });
        }
    std::sort (evs.begin(), evs.end(), [] (auto& a, auto& b) { return a.t < b.t; });

    const char* cats[] = { "MD", "BC", "BW", "MV" };
    size_t ei = 0; float maxPeak = 0; bool bad = false; int lastSection = -1;
    for (int pos = 0; pos + block <= out.getNumSamples(); pos += block)
    {
        int section = juce::jmin (3, (int) (pos / (spb * 4 * 8)));     // 8 battute per categoria
        if (section != lastSection)
        {
            auto ents = lib.getEntries (cats[section]);
            juce::String pick = ents[0].name;
            int seen = 0;
            for (auto& e : ents) if (e.name.contains ("m7") || e.name.contains ("m9")) { if (seen++ == section + 1) { pick = e.name; break; } }
            proc->selectSample (cats[section], pick);
            std::cout << "  battuta " << section * 8 + 1 << ": " << proc->getSelectedName() << "\n";
            lastSection = section;
        }
        juce::MidiBuffer midi;
        while (ei < evs.size() && evs[ei].t < pos + block)
        {
            int off = juce::jmax (0, (int) evs[ei].t - pos);
            midi.addEvent (evs[ei].on ? juce::MidiMessage::noteOn (1, evs[ei].note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, evs[ei].note), off);
            ++ei;
        }
        ph.ppq = pos / spb;
        buf.clear();
        proc->processBlock (buf, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, block);
        maxPeak = juce::jmax (maxPeak, buf.getMagnitude (0, block));
        for (int c = 0; c < 2; ++c) for (int i = 0; i < block; ++i) if (! std::isfinite (buf.getSample (c, i))) bad = true;
    }
    std::cout << "Picco: " << juce::Decibels::gainToDecibels (maxPeak) << " dB, valori non validi: " << (bad ? "SI" : "no") << "\n";

    // velocità: quanto tempo di CPU per 1 secondo di audio con tutti gli effetti accesi
    setP (*proc, "phMix", 0.5f); setP (*proc, "flMix", 0.5f);
    auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (int k = 0; k < (int) (sr / block) * 4; ++k)
    {
        juce::MidiBuffer midi;
        if (k % 40 == 0) { midi.addEvent (juce::MidiMessage::noteOn (1, 60 + (k / 40) % 5, (juce::uint8) 100), 0); midi.addEvent (juce::MidiMessage::noteOff (1, 60 + (k / 40) % 5), 100); }
        buf.clear(); proc->processBlock (buf, midi);
    }
    auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
    std::cout << "CPU: " << ms / 4.0 << " ms per secondo di audio (" << ms / 40.0 << "% di un core)\n";

    {
        juce::WavAudioFormat wav;
        auto f = outDir.getChildFile ("render.wav"); f.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
    }

    // stato salvato e ricaricato
    juce::MemoryBlock mb; proc->getStateInformation (mb);
    auto proc2 = std::make_unique<PaffettiProcessor>();
    proc2->setStateInformation (mb.getData(), (int) mb.getSize());
    std::cout << "Stato ripristinato: " << proc2->getSelectedCategory() << " / " << proc2->getSelectedName()
              << "  cutoff=" << proc2->apvts.getRawParameterValue ("cutoff")->load() << "\n";

    // ricerca click: note singole senza delay/molla/fruscio, cerca salti improvvisi nel segnale
    if (juce::SystemStats::getEnvironmentVariable ("PDC_CLICKTEST", {}).isNotEmpty())
    {
        const double spb = 60.0 / 126.0 * sr;
        auto& ps = proc->getPresets();
        int withClick = 0;
        for (int i = 0; i < ps.size(); ++i)
        {
            proc->prepareToPlay (sr, block);
            proc->loadPreset (i);
            setP (*proc, "dlyMix", 0); setP (*proc, "dlyFeed", 0); setP (*proc, "spMix", 0); setP (*proc, "hiss", 0);
            setP (*proc, "phMix", 0); setP (*proc, "flMix", 0);
            auto var = juce::SystemStats::getEnvironmentVariable ("PDC_CLICKVAR", {});
            if (var == "duro") { setP (*proc, "decay", 300.0f); setP (*proc, "release", 8.0f); }
            if (var == "mono") { setP (*proc, "poly", 0); setP (*proc, "release", 20.0f); }
            const int total = (int) (sr * 7 / block);
            std::vector<float> sig; sig.reserve ((size_t) (total * block));
            for (int b = 0; b < total; ++b)
            {
                juce::MidiBuffer midi;
                // stab in levare a 126 BPM per 5 secondi, come si suona davvero
                double t0 = b * (double) block, t1 = t0 + block;
                for (int h = 0; h < 22; ++h)
                {
                    double on = (h + 0.5) * spb * 0.5 + sr * 0.05, off = on + spb * 0.2;
                    int nt = 60 + ((h / 4) % 3) * 2 - 2;
                    if (on >= t0 && on < t1) midi.addEvent (juce::MidiMessage::noteOn (1, nt, (juce::uint8) 100), (int) (on - t0));
                    if (off >= t0 && off < t1) midi.addEvent (juce::MidiMessage::noteOff (1, nt), (int) (off - t0));
                }
                buf.clear(); proc->processBlock (buf, midi);
                for (int s = 0; s < block; ++s) sig.push_back (buf.getSample (0, s));
            }
            // salto = differenza seconda grande rispetto al livello locale
            float worst = 0; size_t at = 0;
            for (size_t n = 2; n < sig.size(); ++n)
            {
                float d2 = std::abs (sig[n] - 2 * sig[n - 1] + sig[n - 2]);
                float loc = 0; for (size_t k = n > 64 ? n - 64 : 0; k < n - 2; ++k) loc = juce::jmax (loc, std::abs (sig[k] - 2 * sig[k + 1] + sig[k + 2]));
                float ratio = d2 / (loc + 1e-4f);
                if (n > (size_t) (sr * 0.15) && d2 > 2e-6f && ratio > worst) { worst = ratio; at = n; }
            }
            bool click = worst > 8.0f;
            if (i == 50 || i == 52)   // salva il segnale di due preset per analizzarlo
            {
                juce::AudioBuffer<float> ab (1, (int) sig.size());
                for (size_t n = 0; n < sig.size(); ++n) ab.setSample (0, (int) n, sig[n]);
                juce::WavAudioFormat wav; auto f = outDir.getChildFile ("click" + juce::String (i) + ".wav"); f.deleteFile();
                std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), sr, 1, 32, {}, 0));
                w->writeFromAudioSampleBuffer (ab, 0, ab.getNumSamples());
                if (auto s = proc->getCurrentSample()) std::cout << "  durata sample " << s->buffer.getNumSamples() / s->sourceRate << " s\n";
            }
            if (click) ++withClick;
            if (click || i % 10 == 0)
                std::cout << "  " << ps[i].name << (click ? "  CLICK" : "  ok") << " (salto x" << juce::String (worst, 1)
                          << " a " << juce::String (at / sr, 3) << " s)\n";
        }
        std::cout << "Preset con click: " << withClick << " su " << ps.size() << "\n";
        return 0;
    }

    // calibrazione dei volumi: livello medio (RMS) di ogni preset con un giro di stab
    auto cal = juce::SystemStats::getEnvironmentVariable ("PDC_CALIBRATE", {});
    if (cal.isNotEmpty())
    {
        juce::DynamicObject::Ptr res = new juce::DynamicObject();
        auto& ps = proc->getPresets();
        for (int i = 0; i < ps.size(); ++i)
        {
            proc->loadPreset (i);
            proc->prepareToPlay (sr, block);          // azzera code di delay e molla
            proc->loadPreset (i);
            double sum = 0; long cnt = 0;
            const int total = (int) (sr * 10 / block);
            for (int b = 0; b < total; ++b)
            {
                juce::MidiBuffer midi;
                double t0 = b * (double) block, t1 = t0 + block;
                for (int h = 0; h < 16; ++h)
                {
                    double on = (h + 0.5) * spb * 1.25, off = on + spb * 0.25;
                    if (on >= t0 && on < t1) midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), (int) (on - t0));
                    if (off >= t0 && off < t1) midi.addEvent (juce::MidiMessage::noteOff (1, 60), (int) (off - t0));
                }
                // la posizione nel brano scorre veloce: in 10 secondi passano 32 battute, così ogni LFO a tempo
                // (anche quelli da 32 battute e il random a gradini) fa almeno un giro intero e si misura il livello medio
                ph.ppq = 128.0 * (double) b / (double) total;
                buf.clear(); proc->processBlock (buf, midi);
                for (int c = 0; c < 2; ++c) for (int s = 0; s < block; ++s) { double v = buf.getSample (c, s); sum += v * v; ++cnt; }
            }
            double rmsDb = 10.0 * std::log10 (sum / juce::jmax (1L, cnt) + 1e-12);
            res->setProperty (ps[i].id, rmsDb);
        }
        juce::File (cal).replaceWithText (juce::JSON::toString (juce::var (res.get())));
        std::cout << "Calibrazione scritta: " << cal << "\n";
    }

    // preset: tutti caricabili, sample presente, parametri applicati
    {
        int ok = 0, ko = 0;
        auto& ps = proc->getPresets();
        for (int i = 0; i < ps.size(); ++i)
        {
            proc->loadPreset (i);
            bool good = proc->getSelectedName() == ps[i].sample && proc->getSelectedCategory() == ps[i].category;
            if (ps[i].params.contains ("cutoff"))
                good = good && std::abs (proc->apvts.getRawParameterValue ("cutoff")->load() - (float) (double) ps[i].params["cutoff"]) < 2.0f;
            if (good) ++ok; else { ++ko; std::cout << "  PRESET NON VALIDO: " << ps[i].name << "\n"; }
        }
        std::cout << "Preset caricati correttamente: " << ok << " su " << ps.size() << ", non validi: " << ko << "\n";
        // un preset fa rumore? render breve di ognuno dei primi di categoria
        int silent = 0;
        for (int i = 0; i < ps.size(); i += 10)
        {
            proc->loadPreset (i);
            float pk = 0;
            for (int b = 0; b < 200; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 2) midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
                if (b == 60) midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
                buf.clear(); proc->processBlock (buf, midi); pk = juce::jmax (pk, buf.getMagnitude (0, block));
            }
            std::cout << "  " << ps[i].name << ": picco " << juce::String (juce::Decibels::gainToDecibels (pk), 1) << " dB\n";
            if (pk < 0.01f) ++silent;
        }
        std::cout << "Preset muti: " << silent << "\n";
    }

    // ---- v0.4: ordine effetti, filtro sul mix, preset utente, cartella globale ----
    {
        // stesso suono con filtro per voce e con filtro dopo il delay: devono essere diversi e senza valori non validi
        auto renderWith = [&] (const std::array<int, PaffettiProcessor::numFx>& ord)
        {
            proc->prepareToPlay (sr, block);
            proc->loadPreset (0);
            proc->setFxOrder (ord);
            setP (*proc, "dlyMix", 0.5f); setP (*proc, "dlyFeed", 0.6f);
            double sum = 0; bool bad2 = false;
            for (int b = 0; b < (int) (sr * 3 / block); ++b)
            {
                juce::MidiBuffer midi;
                if (b % 40 == 2) midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
                if (b % 40 == 12) midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
                buf.clear(); proc->processBlock (buf, midi);
                for (int s = 0; s < block; ++s) { float v = buf.getSample (0, s); if (! std::isfinite (v)) bad2 = true; sum += v * v; }
            }
            return std::make_pair (10.0 * std::log10 (sum + 1e-12), bad2);
        };
        auto a = renderWith (PaffettiProcessor::defaultFxOrder());
        auto b = renderWith ({ 1, 2, 3, 4, 0, 5 });
        auto c2 = renderWith ({ 5, 4, 3, 2, 1, 0 });
        std::cout << "Ordine effetti: standard " << juce::String (a.first, 1) << " dB, filtro dopo delay " << juce::String (b.first, 1)
                  << " dB, tutto al contrario " << juce::String (c2.first, 1) << " dB, valori non validi: "
                  << ((a.second || b.second || c2.second) ? "SI" : "no") << "\n";

        // salva un preset utente con un ordine diverso e lo ricarica
        proc->loadPreset (5);
        proc->setFxOrder ({ 1, 2, 3, 4, 0, 5 });
        setP (*proc, "cutoff", 1234.0f);
        bool saved = proc->saveUserPreset ("Prova Banco Test");
        int idx = -1; auto& ps = proc->getPresets();
        for (int i = 0; i < ps.size(); ++i) if (ps[i].user && ps[i].name == "Prova Banco Test") idx = i;
        proc->loadPreset (0);
        proc->loadPreset (idx);
        auto o = proc->getFxOrder();
        std::cout << "Preset utente: salvato=" << (int) saved << " trovato=" << (idx >= 0) << " cutoff=" << proc->apvts.getRawParameterValue ("cutoff")->load()
                  << " ordine=" << o[0] << o[1] << o[2] << o[3] << o[4] << o[5] << " cartella " << proc->getUserDataFolder().getFullPathName() << "\n";
        // una nuova istanza vede il preset salvato e la cartella dei tuoi sample
        auto userDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("pdc_miei");
        userDir.createDirectory();
        juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("pdc_test_chord.wav").deleteFile();
        {
            // un sample utente: copia di uno stab con un nome che contiene la tonalità
            auto s = proc->getCurrentSample();
            juce::WavAudioFormat wav; auto f = userDir.getChildFile ("Mio Accordo Dm7.wav"); f.deleteFile();
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), 44100.0, 2, 24, {}, 0));
            w->writeFromAudioSampleBuffer (s->buffer, 0, s->buffer.getNumSamples());
        }
        proc->setUserFolder (userDir);
        auto fresh = std::make_unique<PaffettiProcessor>();
        bool seesPreset = false; for (auto& p : fresh->getPresets()) if (p.user && p.name == "Prova Banco Test") seesPreset = true;
        std::cout << "Nuova istanza: vede il preset utente=" << (int) seesPreset << ", cartella sample=" << fresh->getLibrary().getUserFolder().getFullPathName()
                  << " (" << fresh->getLibrary().getEntries ("MY").size() << " sample)\n";
        // progetto salvato con un tuo sample e ordine personalizzato
        fresh->selectSample ("MY", "Mio Accordo Dm7");
        fresh->setFxOrder ({ 1, 0, 2, 3, 4, 5 });
        juce::MemoryBlock mb2; fresh->getStateInformation (mb2);
        auto again = std::make_unique<PaffettiProcessor>();
        again->setStateInformation (mb2.getData(), (int) mb2.getSize());
        auto o2 = again->getFxOrder();
        std::cout << "Progetto riaperto: " << again->getSelectedCategory() << " / " << again->getSelectedName() << " ordine " << o2[0] << o2[1] << o2[2] << o2[3] << o2[4] << o2[5] << "\n";
        proc->deleteUserPreset (idx);
        bool gone = true; for (auto& p : proc->getPresets()) if (p.user && p.name == "Prova Banco Test") gone = false;
        std::cout << "Preset utente eliminato: " << (int) gone << "\n";
    }

    // ---- v0.4: i tre modelli di molla, progetti vecchi su MK1, preset ritrovati dall'identificativo ----
    {
        auto renderSpring = [&] (int model)
        {
            proc->prepareToPlay (sr, block);
            proc->loadPreset (50);                     // un preset Riddim & Sound: molla in evidenza
            setP (*proc, "spType", (float) model); setP (*proc, "spMix", 0.7f); setP (*proc, "dlyMix", 0.0f); setP (*proc, "hiss", 0.0f);
            double sum = 0, tail = 0; bool bad2 = false; float pk = 0;
            const int total = (int) (sr * 4 / block);
            for (int b = 0; b < total; ++b)
            {
                juce::MidiBuffer midi;
                if (b == 2) midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
                if (b == 40) midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
                buf.clear(); proc->processBlock (buf, midi);
                for (int c = 0; c < 2; ++c) for (int k = 0; k < block; ++k)
                {
                    float v = buf.getSample (c, k); if (! std::isfinite (v)) bad2 = true;
                    sum += v * v; if (b > (int) (sr * 1.5 / block)) tail += v * v; pk = juce::jmax (pk, std::abs (v));
                }
            }
            std::cout << "  molla " << (model == 0 ? "TANK" : model == 1 ? "LONG" : "MK1 ") << ": energia " << juce::String (10.0 * std::log10 (sum + 1e-12), 1)
                      << " dB, coda dopo 1,5 s " << juce::String (10.0 * std::log10 (tail + 1e-12), 1) << " dB, picco " << juce::String (juce::Decibels::gainToDecibels (pk), 1)
                      << " dB" << (bad2 ? "  VALORI NON VALIDI" : "") << "\n";
        };
        std::cout << "Modelli di molla:\n";
        for (int m = 0; m < 3; ++m) renderSpring (m);

        // progetto "vecchio" (come lo salvava la 0.3.1: niente versione, niente modello di molla, preset solo come numero)
        proc->loadPreset (12);
        juce::MemoryBlock mbNew; proc->getStateInformation (mbNew);
        auto xml = juce::AudioProcessor::getXmlFromBinary (mbNew.getData(), (int) mbNew.getSize());
        auto st = juce::ValueTree::fromXml (*xml);
        st.removeProperty ("stateVersion", nullptr); st.removeProperty ("presetId", nullptr); st.removeProperty ("presetName", nullptr);
        st.removeProperty ("fxOrder", nullptr); st.removeProperty ("samplePath", nullptr);
        for (int i = st.getNumChildren(); --i >= 0;) if (st.getChild (i).getProperty ("id").toString() == "spType") st.removeChild (i, nullptr);
        juce::MemoryBlock mbOld; { auto x = st.createXml(); juce::AudioProcessor::copyXmlToBinary (*x, mbOld); }
        auto oldP = std::make_unique<PaffettiProcessor>();
        oldP->setStateInformation (mbOld.getData(), (int) mbOld.getSize());
        std::cout << "Progetto vecchio riaperto: " << oldP->getSelectedName() << ", preset n. " << oldP->getPresetIndex()
                  << ", molla = " << (int) oldP->apvts.getRawParameterValue ("spType")->load() << " (2 = MK1, quella di prima)\n";
        auto newP = std::make_unique<PaffettiProcessor>();
        newP->setStateInformation (mbNew.getData(), (int) mbNew.getSize());
        std::cout << "Progetto nuovo riaperto: " << newP->getSelectedName() << ", preset n. " << newP->getPresetIndex() << " ("
                  << (newP->getPresetIndex() >= 0 ? newP->getPresets()[newP->getPresetIndex()].id : juce::String ("-")) << "), molla = "
                  << (int) newP->apvts.getRawParameterValue ("spType")->load() << " (0 = TANK)\n";
    }

    // fotografia dell'interfaccia
    proc->selectSample ("MD", lib.getEntries ("MD")[0].name);
    if (auto s = proc->getCurrentSample())
        std::cout << "Sample in memoria: " << s->name << " " << s->buffer.getNumSamples() << " campioni, picco "
                  << s->buffer.getMagnitude (0, 0, s->buffer.getNumSamples()) << " a " << s->sourceRate << " Hz\n";
    proc->lastNote = 60;
    proc->keyboardState.noteOn (1, 60, 1.0f);
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditor());
        ed->setSize (PaffettiEditor::W, PaffettiEditor::H);
        // frecce: giù tre volte, poi destra (categoria successiva) e giù
        if (auto* pe = dynamic_cast<PaffettiEditor*> (ed.get()))
        {
            auto& panel = pe->getPanel();
            auto before = proc->getSelectedName();
            panel.keyPressed (juce::KeyPress (juce::KeyPress::downKey));
            panel.keyPressed (juce::KeyPress (juce::KeyPress::downKey));
            panel.keyPressed (juce::KeyPress (juce::KeyPress::downKey));
            std::cout << "Freccia giù x3: " << before << " -> " << proc->getSelectedName() << "\n";
            panel.keyPressed (juce::KeyPress (juce::KeyPress::upKey));
            std::cout << "Freccia su: -> " << proc->getSelectedName() << "\n";
            panel.keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
            panel.keyPressed (juce::KeyPress (juce::KeyPress::downKey));
            std::cout << "Destra + giù: -> " << proc->getSelectedCategory() << " / " << proc->getSelectedName() << "\n";
            panel.keyPressed (juce::KeyPress (juce::KeyPress::pageDownKey));
            std::cout << "Pagina giù (preset successivo): " << proc->getPresetIndex() << " " << proc->getSelectedName() << "\n";
            proc->loadPreset (91);   // per la foto: un preset Dubmuja (filtro dopo il delay)
            panel.keyPressed (juce::KeyPress (juce::KeyPress::downKey));
            std::cout << "Preset + giù: " << proc->getSelectedName() << " modificato=" << (int) proc->isPresetModified() << "\n";
        }

        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        auto f = outDir.getChildFile ("ui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat png; png.writeImageToStream (img, os);
        // controllo "finestra nera": percentuale di pixel quasi neri
        int dark = 0, tot = 0;
        for (int y = 0; y < img.getHeight(); y += 4) for (int x = 0; x < img.getWidth(); x += 4) { auto c = img.getPixelAt (x, y); ++tot; if (c.getBrightness() < 0.06f) ++dark; }
        std::cout << "Interfaccia: " << img.getWidth() << "x" << img.getHeight() << ", pixel neri " << (100 * dark / tot) << "%\n";
        // foto con il pannello ROUTING aperto
        if (auto* pe = dynamic_cast<PaffettiEditor*> (ed.get()))
        {
            pe->getPanel().toggleRouting();
            auto imgR = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream osr (outDir.getChildFile ("ui_routing.png")); juce::PNGImageFormat pr; pr.writeImageToStream (imgR, osr);
            pe->getPanel().toggleRouting();
            // gli easter egg: Dub Invaders e la modalità "insert coin"
            pe->getPanel().getScreen().startInvaders();
            auto imgI = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream osi (outDir.getChildFile ("ui_invaders.png")); pr.writeImageToStream (imgI, osi);
            pe->getPanel().getScreen().showAttract();
            auto imgA = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream osa (outDir.getChildFile ("ui_attract.png")); pr.writeImageToStream (imgA, osa);
            pe->getPanel().getScreen().stopShow();
        }
        // tutte le lingue: pannello principale e pannello ROUTING
        if (auto* pe = dynamic_cast<PaffettiEditor*> (ed.get()))
        {
            for (int l = 0; l < lang::count; ++l)
            {
                proc->setLanguage (l);
                pe->getPanel().applyLanguage();
                if (l == lang::DE) proc->selectSample ("MY", "nessuno");           // per vedere anche i testi lunghi
                if (l == lang::JA || l == lang::FR) pe->getPanel().getScreen().showCategory ("XX");   // categoria vuota: messaggio a schermo
                auto im = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                juce::FileOutputStream o1 (outDir.getChildFile ("ui_" + lang::code (l) + ".png")); juce::PNGImageFormat pf; pf.writeImageToStream (im, o1);
                pe->getPanel().toggleRouting();
                auto im2 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                juce::FileOutputStream o2 (outDir.getChildFile ("ui_routing_" + lang::code (l) + ".png")); pf.writeImageToStream (im2, o2);
                pe->getPanel().toggleRouting();
                pe->getPanel().getScreen().showCategory (proc->getSelectedCategory());
            }
            auto fresh2 = std::make_unique<PaffettiProcessor>();      // la lingua scelta vale per le istanze nuove
            std::cout << "Lingua salvata e riletta da una nuova istanza: " << lang::code (lang::get()) << "\n";
            proc->setLanguage (lang::EN);
            pe->getPanel().applyLanguage();
        }
        ed->setSize (PaffettiEditor::W * 3 / 4, PaffettiEditor::H * 3 / 4);
        auto img2 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::FileOutputStream os2 (outDir.getChildFile ("ui_small.png")); png.writeImageToStream (img2, os2);
    }
    proc->keyboardState.allNotesOff (1);
    proc->setPlayHead (nullptr);
    std::cout << "OK\n";
    return 0;
}
