// MS2 (ANKS Labs) : outil de vérification hors plugin. GPL-3.0-or-later.
//   MS2Tool check            : rend chaque preset d'usine (2 notes) et signale niveau, silence, saturation, valeurs invalides
//   MS2Tool surge            : idem pour la bibliotheque de presets Surge (n'affiche que les sons a revoir)
//   MS2Tool snap <dossier>   : captures de la page cockpit
#include "MS2Processor.h"
#include "MS2Editor.h"
#include <thread>
#include <cstdio>

static int check (bool surge)
{
    MS2Processor proc;
    const double sr = 48000.0;
    const int block = 512;
    proc.setRateAndBufferSizeDetails (sr, block);
    proc.prepareToPlay (sr, block);
    int problems = 0;
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    const int nf = MS2Processor::getNumFactoryPresets();
    const auto& lib = MS2Processor::library();
    const int first = surge ? nf : 0, last = surge ? nf + (int) lib.size() : nf;
    if (surge) std::printf ("bibliotheque Surge : %s, %d sons\n", MS2Processor::librarySource().toRawUTF8(), (int) lib.size());
    for (int p = first; p < last; ++p)
    {
        proc.loadAnyPreset (p);
        juce::AudioBuffer<float> buf (2, block);
        // laisse le chargement se faire et le son précédent s'éteindre
        for (int b = 0; b < 40; ++b) { juce::MidiBuffer m; buf.clear(); proc.processBlock (buf, m); }
        double e = 0.0; float pk = 0.0f; bool bad = false;
        const int hold = (int) (2.0 * sr / block), tail = (int) (1.0 * sr / block);
        for (int b = 0; b < hold + tail; ++b)
        {
            juce::MidiBuffer midi;
            if (b == 0) { midi.addEvent (juce::MidiMessage::noteOn (1, 48, 0.8f), 0); midi.addEvent (juce::MidiMessage::noteOn (1, 55, 0.6f), 100); }
            if (b == hold) { midi.addEvent (juce::MidiMessage::noteOff (1, 48), 0); midi.addEvent (juce::MidiMessage::noteOff (1, 55), 0); }
            buf.clear();
            proc.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < block; ++i)
                {
                    const float v = buf.getSample (c, i);
                    if (! std::isfinite (v)) bad = true;
                    e += (double) v * v;
                    pk = std::max (pk, std::abs (v));
                }
        }
        const double rms = std::sqrt (e / ((hold + tail) * block * 2.0));
        const double db = 20.0 * std::log10 (rms + 1e-12);
        juce::String flag;
        if (bad) flag = "VALEURS INVALIDES";
        else if (rms < 1e-4) flag = "SILENCE";
        else if (pk > 1.0f) flag = "SATURE";
        else if (db > -10.0) flag = "FORT";
        else if (db < -32.0) flag = "FAIBLE";
        if (flag.isNotEmpty()) ++problems;
        const auto nm = p < nf ? MS2Processor::getFactoryPresetName (p) : lib[(size_t) (p - nf)].name;
        const auto cat = p < nf ? MS2Processor::getFactoryPresetCategory (p) : lib[(size_t) (p - nf)].family;
        if (flag.isNotEmpty() || ! surge)
            std::printf ("%4d %-28s %-12s pic %.3f  rms %6.1f dB  %s\n", p, nm.toRawUTF8(), cat.toRawUTF8(), pk, db, flag.toRawUTF8());
    }
    std::printf ("%d presets, %d a revoir, %.1f s\n", last - first, problems,
                 (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0);
    return 0;
}

static int snap (const juce::String& dir)
{
    juce::File out (dir);
    out.createDirectory();
    MS2Processor proc;
    if (! MS2Processor::library().empty()) proc.loadLibraryPreset (0);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* e = dynamic_cast<MS2Editor*> (ed.get());
    e->setScale (1.0f);
    const std::pair<int, const char*> pages[] = { { 0, "cockpit.png" }, { 2, "filtres.png" }, { 7, "sources.png" }, { 8, "banque.png" } };
    for (auto& pg : pages)
    {
        e->showPageForSnapshot (pg.first);
        auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f);
        juce::PNGImageFormat png;
        auto f = out.getChildFile (pg.second);
        f.deleteFile();
        juce::FileOutputStream os (f);
        png.writeImageToStream (img, os);
        std::printf ("%s %dx%d\n", f.getFileName().toRawUTF8(), img.getWidth(), img.getHeight());
    }
    auto shot = [&] (const char* name)
    {
        auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f);
        juce::PNGImageFormat png;
        auto f = out.getChildFile (name);
        f.deleteFile();
        juce::FileOutputStream os (f);
        png.writeImageToStream (img, os);
        std::printf ("%s %dx%d\n", name, img.getWidth(), img.getHeight());
    };
    e->showPageForSnapshot (0);
    e->showKinetaktForSnapshot (true);
    for (int i = 0; i < 3; ++i) e->tickForTest();
    shot ("kinetakt.png");
    e->showKinetaktForSnapshot (false);
    return 0;
}

// Kinétakt et macros : notes du synthé, boucle déclenchée par un pas, LFO d'une macro, sauvegarde
static int seqTest()
{
    MS2Processor proc;
    proc.setRateAndBufferSizeDetails (48000.0, 256);
    proc.prepareToPlay (48000.0, 256);
    if (! MS2Processor::library().empty()) proc.loadLibraryPreset (0);
    juce::AudioBuffer<float> buf (2, 256);
    juce::MidiBuffer midi;
    auto run = [&] (int blocks)
    {
        float peak = 0.0f;
        for (int b = 0; b < blocks; ++b) { midi.clear(); proc.processBlock (buf, midi); peak = juce::jmax (peak, buf.getMagnitude (0, 256)); }
        return peak;
    };
    int ok = 0, bad = 0;
    auto check = [&] (bool c, const char* what) { std::printf ("%s : %s\n", what, c ? "OK" : "PROBLEME"); (c ? ok : bad)++; };
    const auto steps = proc.synthStepsOn();
    int on = 0; for (bool b : steps) on += b ? 1 : 0;
    check (on > 0, "motif de depart dans la piste 16");
    check (run (40) < 0.001f, "a l'arret : silence");
    proc.seq.on = true;
    check (run (400) > 0.01f, "PLAY : le synthe joue les pas de Kinetakt");
    proc.seq.on = false;
    run (200);
    for (int i = 0; i < 64; ++i) if (steps[(size_t) i]) proc.synthStripToggle (i);
    proc.seq.on = true;
    check (run (400) < 0.001f, "piste 16 videe : silence");
    proc.seq.on = false;
    run (50);

    // une boucle (un clic de 20 ms) sur la piste 1, déclenchée par le pas 1
    {
        juce::File f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sxt-test-clic.wav");
        f.deleteFile();
        juce::AudioBuffer<float> clic (1, 48000);
        clic.clear();
        for (int i = 0; i < 960; ++i) clic.setSample (0, i, 0.5f * std::sin (i * 0.2f));
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), 48000.0, 1, 24, {}, 0));
        w->writeFromAudioSampleBuffer (clic, 0, clic.getNumSamples());
        w.reset();
        check (proc.loadTrackFile (0, f), "boucle chargee sur la piste 1");
        proc.kinetakt.trigToggle (0, 0);
        proc.synthCut = true;
        proc.seq.on = true;
        check (run (200) > 0.1f, "le pas 1 de la piste 1 declenche la boucle");
        proc.seq.on = false;
        proc.synthCut = false;
        run (50);
    }

    // macro 1 en LFO : la sortie bouge
    {
        auto m = proc.macroInfo (0).settings;
        m.mode = 1; m.sync = false; m.hz = 4; m.depth = 1;
        proc.setMacro (0, m);
        proc.macroParam (0)->setValueNotifyingHost (1.0f);        // en LFO, le potard = quantite
        float lo = 1, hi = 0;
        for (int i = 0; i < 40; ++i) { run (5); const float v = proc.macroInfo (0).output; lo = juce::jmin (lo, v); hi = juce::jmax (hi, v); }
        check (hi - lo > 0.3f, "macro 1 en LFO : la sortie bouge");
        m.mode = 0; m.low = 0.2; m.high = 0.4;
        proc.setMacro (0, m);
        proc.macroParam (0)->setValueNotifyingHost (1.0f);
        run (10);
        check (std::abs (proc.macroInfo (0).output - 0.4f) < 0.02f, "macro 1 manuelle : Max respecte");
    }

    // sauvegarde du projet
    {
        juce::MemoryBlock st;
        proc.getStateInformation (st);
        MS2Processor other;
        other.setStateInformation (st.getData(), (int) st.getSize());
        const auto& a = proc.kinetakt.modularProject(), & b = other.kinetakt.modularProject();
        check (b.patterns[(size_t) b.sequence].tracks[0].steps[0].trig == a.patterns[(size_t) a.sequence].tracks[0].steps[0].trig
               && b.patterns[(size_t) b.sequence].tracks[0].steps[0].trig, "projet rouvert : pas de Kinetakt");
        check (std::abs (other.macroInfo (0).settings.high - 0.4) < 0.001, "projet rouvert : reglages des macros");
    }
    std::printf ("%d OK, %d probleme(s)\n", ok, bad);
    return bad == 0 ? 0 : 1;
}

// Essai de solidité : le son tourne (séquenceur en marche) pendant qu'on change de son et de page très vite
static int stress()
{
    MS2Processor proc;
    proc.setRateAndBufferSizeDetails (48000.0, 256);
    proc.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* e = dynamic_cast<MS2Editor*> (ed.get());
    proc.seq.on = true;
    std::atomic<bool> run { true };
    std::atomic<int> blocks { 0 };
    std::thread audio ([&]
    {
        juce::AudioBuffer<float> buf (2, 256);
        juce::MidiBuffer midi;
        while (run.load())
        {
            midi.clear();
            proc.processBlock (buf, midi);
            ++blocks;
            std::this_thread::sleep_for (std::chrono::microseconds (2000));
        }
    });
    juce::Random rnd (7);
    const int n = proc.getNumAllPresets();
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    for (int i = 0; i < 600; ++i)
    {
        proc.loadAnyPreset (rnd.nextInt (n));
        if (i % 3 == 0) e->showPageForSnapshot (rnd.nextInt (10));
        for (int t = 0; t < 2; ++t) { e->tickForTest(); std::this_thread::sleep_for (std::chrono::milliseconds (1)); }
        if (i % 50 == 0) std::printf ("%d sons charges, %d blocs audio, sequenceur %s\n", i, blocks.load(), proc.seq.on.load() ? "ON" : "OFF");
    }
    run = false;
    audio.join();
    std::printf ("OK : 600 changements de son en %.1f s, %d blocs audio, sequenceur %s\n",
                 (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0, blocks.load(), proc.seq.on.load() ? "toujours ON" : "ARRETE");
    return 0;
}

// Essai du bounce : le séquenceur joue, on capture 1 mesure vers la piste 1, puis on écoute la piste seule
static int bounceTest()
{
    MS2Processor proc;
    proc.setRateAndBufferSizeDetails (48000.0, 256);
    proc.prepareToPlay (48000.0, 256);
    if (! MS2Processor::library().empty()) proc.loadLibraryPreset (0);
    juce::AudioBuffer<float> buf (2, 256);
    juce::MidiBuffer midi;
    auto run = [&] (int blocks, float& peak)
    {
        peak = 0.0f;
        for (int b = 0; b < blocks; ++b) { midi.clear(); proc.processBlock (buf, midi); peak = juce::jmax (peak, buf.getMagnitude (0, 256)); }
    };
    float pk = 0.0f;
    std::printf ("%s\n", proc.armBounce (1).toRawUTF8());
    proc.seq.on = true;
    run (200, pk);                                          // 1 mesure a 120 BPM = 2 s = 375 blocs
    std::printf ("pendant le bounce : %d %% , pic %.3f\n", juce::roundToInt (proc.loops.bProgress.load() * 100), pk);
    run (250, pk);
    std::printf ("%s\n", proc.pollBounce().toRawUTF8());
    const auto& t = proc.loops.tracks[0];
    std::printf ("piste 1 : %s, %d echantillons, %d mesure(s), fichier %s\n", t.name.toRawUTF8(), t.audio.getNumSamples(), t.bars, t.file.getFileName().toRawUTF8());
    proc.synthCut = true;
    run (400, pk);
    std::printf ("synthe coupe, piste seule : pic %.3f %s\n", pk, pk > 0.01f ? "OK" : "SILENCE");
    proc.loops.tracks[0].mute = true;
    run (20, pk);
    run (100, pk);
    std::printf ("piste muette : pic %.4f %s\n", pk, pk < 0.001f ? "OK" : "PROBLEME");
    proc.loops.tracks[0].mute = false;
    juce::MemoryBlock st;
    proc.getStateInformation (st);
    MS2Processor other;
    other.setStateInformation (st.getData(), (int) st.getSize());
    std::printf ("projet rouvert : piste 1 = %s (%d echantillons)\n", other.loops.tracks[0].name.toRawUTF8(), other.loops.tracks[0].audio.getNumSamples());
    return 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String mode = argc > 1 ? argv[1] : "check";
    if (mode == "stress") return stress();
    if (mode == "bounce") return bounceTest();
    if (mode == "seq") return seqTest();
    if (mode == "snap") return snap (argc > 2 ? argv[2] : "snaps");
    if (mode == "surge") return check (true);
    return check (false);
}
