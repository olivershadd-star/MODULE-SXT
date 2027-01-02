// MODULE-SXT pour la Maschine+ : voir SxtMaschine.h. GPL-3.0-or-later.
#include "SxtMaschine.h"
#include <map>

namespace sxt {
namespace {

// Les mots de Surge qui reviennent dans les noms et les valeurs. L'ordre compte : les expressions d'abord.
juce::String translated(juce::String text) {
    static const std::pair<const char*, const char*> words[]{
        {"Wavetable", "Table d'onde"},
        {"Waveshaper", "Saturation"},
        {"double whole note", "2/1"},
        {"whole notes", "mesures"},
        {"whole triplets", "mesures T"},
        {"whole note", "1/1"},
        {" note", ""},
        {" triplet", " T"},
        {" dotted", " ."},
        {" semitones", " st"},
        {" semitone", " st"},
        {" voices", ""},
        {" voice", ""},
        {" Voices", ""},
        {" octaves", " oct"},
        {"Single Trigger", "1 depart"},
        {"Fingered Portamento", "glisse lie"},
        {"Step Sequencer", "Pas a pas"},
        {"Keytrigger", "A la note"},
        {"Freerun", "Libre"},
        {"Forever", "Infini"},
        {"Sample & Hold", "Paliers"},
        {"Sample and Hold", "Paliers"},
        {"Envelope", "Enveloppe"},
        {"Sawtooth", "Scie"},
        {"Sine", "Sinus"},
        {"Square", "Carre"},
        {"Random", "Hasard"},
        {"Noise", "Bruit"},
        {"Channel Split", "Canal"},
        {"Key Split", "Clavier"},
        {"Single", "Une seule"},
        {"Dual", "Les deux"},
        {"All FX Off", "Aucun"},
        {"No Send and Global FX", "Sans envoi ni global"},
        {"No Send FX", "Sans envois"},
        {"All FX", "Tous"},
        {"Room Size", "Taille"},
        {"Room Shape", "Piece"},
        {"HF Damping", "Amorti"},
        {"Threshold", "Seuil"},
        {"Center", "Centre"},
        {"Frequency", "Freq."},
        {"Bandwidth", "Bande"},
        {"Resonance", "Reson."},
        {"Sharpness", "Finesse"},
        {"Soften", "Adouci"},
        {"Enhance", "Ajout"},
        {"Detune", "Desaccord"},
        {"Behavior", "Maniere"},
        {"Engine", "Moteur"},
        {"Shape", "Forme"},
        {"Response", "Reponse"},
        {"Decay", "Declin"},
        {"Amount", "Dose"},
        {"Offset", "Ecart"},
        {"Depth", "Profond."},
        {"Quality", "Qualite"},
        {"Position", "Place"},
        {"Speed", "Vitesse"},
        {"Rate", "Vit."},
        {"Tone", "Ton"},
        {"Waveform", "Onde"},
        {"Waveforms", "Ondes"},
        {"Count", "Nombre"},
        {"Spin", "Rotation"},
        {"Treble", "Aigu"},
        {"Bass", "Grave"},
        {"Wave", "Onde"},
        {"Extra", "Plus de"},
        {"Mix", "Mel."}};
    for (const auto& [english, french] : words)
        text = text.replace(english, french);
    return text;
}
// Les noms de Surge, en francais et courts : ils s'affichent devant la valeur des potards qui changent de role.
juce::String french(const char* surgeName) {
    static const std::map<juce::String, juce::String> names{{"Unison Detune", "Desaccord"},
                                                            {"Unison Voices", "Voix"},
                                                            {"Resonance", "Reson."},
                                                            {"Attack", "Attaque"},
                                                            {"Decay", "Declin"},
                                                            {"Sustain", "Maintien"},
                                                            {"Release", "Relache"},
                                                            {"Rate", "Vitesse"},
                                                            {"Delay", "Delai"},
                                                            {"Feedback", "Retour"},
                                                            {"Width", "Largeur"},
                                                            {"Pitch", "Hauteur"},
                                                            {"Shape", "Forme"},
                                                            {"Pulse Width", "Larg."},
                                                            {"Width 1", "Larg. 1"},
                                                            {"Width 2", "Larg. 2"},
                                                            {"Sub Mix", "Sub"},
                                                            {"Sub Width", "Larg. sub"},
                                                            {"Skew Vertical", "Incline"},
                                                            {"Skew Horizontal", "Penche"},
                                                            {"Saturate", "Sature"},
                                                            {"FM Depth", "FM"},
                                                            {"Low Cut", "C-bas"},
                                                            {"High Cut", "C-haut"},
                                                            {"Frequency", "Freq."},
                                                            {"Bandwidth", "Bande"},
                                                            {"Time", "Temps"},
                                                            {"Size", "Taille"},
                                                            {"Damping", "Amorti"},
                                                            {"Pre-Delay", "Pre-delai"},
                                                            {"Depth", "Profond."},
                                                            {"Decay Time", "Duree"},
                                                            {"Correlation", "Lien"},
                                                            {"Sync", "Synchro"},
                                                            {"Triangle", "Triangle"},
                                                            {"Sawtooth", "Scie"},
                                                            {"Pulse", "Carre"},
                                                            {"Mix", "Melange"},
                                                            {"Crossfeed", "Croise"},
                                                            {"Amplitude", "Dose"},
                                                            {"Left", "Gauche"},
                                                            {"Right", "Droite"}};
    const auto found = names.find(juce::String(surgeName));
    return (found != names.end() ? found->second : translated(surgeName)).substring(0, 12).trim();
}
// L'ecran de la Maschine : lettres simples seulement.
juce::String simple(const juce::String& text) {
    static const std::map<juce::String, juce::String> whole{
        {"On", "Oui"}, {"Off", "Coupe"}, {"Muted", "Coupe"}, {"Unmuted", "Actif"}};
    const auto found = whole.find(text);
    if (found != whole.end())
        return found->second;
    juce::String kept;
    for (const auto c : board::plain(text))
        if (c >= 32 && c < 127)
            kept += juce::String::charToString(c);
    return kept.trim();
}
int steps(const Parameter* p) {
    if (p->valtype == vt_bool)
        return 2;
    return p->valtype == vt_int ? p->val_max.i - p->val_min.i + 1 : 0;
}
int indexOf(const Parameter* p) {
    return p->valtype == vt_bool ? int(p->val.b) : p->val.i - p->val_min.i;
}
float normOf(const Parameter* p, int index) {
    return p->valtype == vt_bool ? float(index) : p->value_to_normalized(float(p->val_min.i + index));
}
bool usable(const Parameter* p) {
    return p != nullptr && p->ctrltype != ct_none;
}

constexpr int moverCount = 12;
constexpr modsources movers[moverCount]{ms_lfo1,  ms_lfo2,  ms_lfo3,  ms_lfo4,  ms_lfo5,  ms_lfo6,
                                        ms_slfo1, ms_slfo2, ms_slfo3, ms_slfo4, ms_slfo5, ms_slfo6};
constexpr const char* moverNames[]{"LFO 1",   "LFO 2",   "LFO 3",   "LFO 4",   "LFO 5",   "LFO 6",
                                   "S-LFO 1", "S-LFO 2", "S-LFO 3", "S-LFO 4", "S-LFO 5", "S-LFO 6"};
constexpr const char* aimNames[]{
    "Filtre 1", "Reson. 1", "Filtre 2", "Reson. 2", "Drive",    "Retour",   "Balance",  "FM",
    "Hauteur",  "Accord 1", "Accord 2", "Accord 3", "Osc 1 R1", "Osc 1 R2", "Osc 1 R3", "Osc 1 R4",
    "Osc 2 R1", "Osc 2 R2", "Osc 2 R3", "Osc 2 R4", "Osc 3 R1", "Osc 3 R2", "Osc 3 R3", "Osc 3 R4",
    "Niveau 1", "Niveau 2", "Niveau 3", "Bruit",    "Couleur",  "Pan",      "Largeur",  "Niveau"};
constexpr int aimCount = int(std::size(aimNames));
constexpr int slots[]{fxslot_ains1,   fxslot_ains2,   fxslot_ains3,   fxslot_ains4,
                      fxslot_send1,   fxslot_send2,   fxslot_send3,   fxslot_send4,
                      fxslot_global1, fxslot_global2, fxslot_global3, fxslot_global4,
                      fxslot_bins1,   fxslot_bins2,   fxslot_bins3,   fxslot_bins4};
constexpr const char* slotNames[]{"Insert A1", "Insert A2", "Insert A3", "Insert A4", "Envoi 1",  "Envoi 2",
                                  "Envoi 3",   "Envoi 4",   "Global 1",  "Global 2",  "Global 3", "Global 4",
                                  "Insert B1", "Insert B2", "Insert B3", "Insert B4"};
constexpr int slotCount = int(std::size(slots));
} // namespace

Maschine::Maschine() : board::Processor(false, "MODULE-SXT") {
    addSounds();
    addMacros();
    addOscillators();
    addMixer();
    addFilters();
    addEnvelopes();
    addMovers();
    addEffects();
}

float Maschine::read(Parameter* p) const {
    if (!usable(p))
        return 0;
    const int count = steps(p);
    // Quelques sons de Surge rangent une valeur hors de la course : la borner ici evite de la reecrire.
    return count > 0 ? board::place(indexOf(p), count) : juce::jlimit(0.f, 1.f, p->get_value_f01());
}

void Maschine::write(Parameter* p, float v) {
    if (!usable(p))
        return;
    const int count = steps(p);
    if (p->can_deactivate() && p->deactivated)
        p->deactivated = false; // tourner un reglage eteint le rallume
    auto& synth = engine.synth();
    synth.setParameter01(synth.idForParameter(p), count > 0 ? normOf(p, board::choice(v, count)) : v, true);
}

juce::String Maschine::show(Parameter* p, float v) {
    if (!usable(p))
        return "-";
    const int count = steps(p);
    const auto text =
        simple(translated(p->get_display(true, count > 0 ? normOf(p, board::choice(v, count)) : v)));
    return text.isEmpty() ? juce::String(v, 2) : text;
}

// role : le potard change de metier selon le type choisi, son vrai nom passe devant la valeur.
void Maschine::pot(const char* id, const char* name, Find find, bool role) {
    add({id, name, 0, [this, find] { return read(find()); }, [this, find](float v) { write(find(), v); },
         [this, find, role](float v) {
             const juce::ScopedLock reader(engine.reading());
             auto* p = find();
             const auto text = show(p, v);
             return role && usable(p) ? french(p->get_name()) + " " + text : text;
         }});
}

// Une liste ou certains choix de Surge ne servent pas ici.
void Maschine::choice(const char* id, const char* name, Find find, std::vector<int> offered) {
    const int count = int(offered.size());
    add({id, name, count,
         [=] {
             const auto at = std::find(offered.begin(), offered.end(), find()->val.i);
             return at == offered.end() ? 0.f : board::place(int(at - offered.begin()), count);
         },
         [=](float v) {
             auto* p = find();
             auto& synth = engine.synth();
             const int value = offered[size_t(board::choice(v, count))];
             if (value != p->val.i)
                 synth.setParameter01(synth.idForParameter(p), p->value_to_normalized(float(value)), true);
         },
         [=](float v) {
             const juce::ScopedLock reader(engine.reading());
             auto* p = find();
             const float norm = p->value_to_normalized(float(offered[size_t(board::choice(v, count))]));
             return simple(translated(p->get_display(true, norm)));
         }});
}

// Un niveau et son interrupteur : a zero la source est coupee, tourner la rallume.
void Maschine::level(const char* id, const char* name, Find amount, Find mute) {
    add({id, name, 0, [=] { return mute()->val.b ? 0.f : read(amount()); },
         [=](float v) {
             write(mute(), v > 0 ? 0.f : 1.f);
             if (v > 0)
                 write(amount(), v);
         },
         [=](float v) {
             const juce::ScopedLock reader(engine.reading());
             return v <= 0 ? juce::String("Coupe") : show(amount(), v);
         }});
}

void Maschine::addSounds() {
    const int families = int(soundBank().size());
    add({"famille", "Famille", families, [this, families] { return board::place(engine.family(), families); },
         [this, families](float v) {
             const int next = board::choice(v, families);
             if (next != engine.family())
                 engine.request(next, 0);
         },
         [families](float v) {
             return soundBank()[size_t(board::choice(v, families))].name;
         }});
    const auto count = [this] {
        return int(soundBank()[size_t(engine.family())].sounds.size());
    };
    add({"son", "Son", 0, [this, count] { return board::place(engine.sound(), count()); },
         [this, count](float v) { engine.request(engine.family(), board::choice(v, count())); },
         [this, count](float v) {
             return simple(
                 soundBank()[size_t(engine.family())].sounds[size_t(board::choice(v, count()))].name);
         }});
    pot("volume", "Volume", [this] { return &engine.patch().volume; });
    pot("frequence", "Frequence", [this] { return &scene().filterunit[0].cutoff; });
    pot("resonance", "Resonance", [this] { return &scene().filterunit[0].resonance; });
    pot("drive", "Drive", [this] { return &scene().wsunit.drive; });
    pot("attaque", "Attaque", [this] { return &scene().adsr[0].a; });
    pot("relache", "Relache", [this] { return &scene().adsr[0].r; });
}

void Maschine::addMacros() {
    static const char* const ids[]{"macro1", "macro2", "macro3", "macro4",
                                   "macro5", "macro6", "macro7", "macro8"};
    static const char* const names[]{"Macro 1", "Macro 2", "Macro 3", "Macro 4",
                                     "Macro 5", "Macro 6", "Macro 7", "Macro 8"};
    for (int m = 0; m < 8; ++m)
        add({ids[m], names[m], 0, [this, m] { return engine.synth().getMacroParameterTarget01(m); },
             [this, m](float v) { engine.synth().setMacroParameter01(m, v); },
             [this, m](float v) {
                 const juce::ScopedLock reader(engine.reading());
                 const auto label = simple(juce::String(engine.patch().CustomControllerLabel[m]));
                 const auto amount = juce::String(juce::roundToInt(v * 100)) + " %";
                 return label.isEmpty() || label == "-" ? amount : label.substring(0, 14) + " " + amount;
             }});
}

// Trois pages : un oscillateur par page, son type puis ses sept reglages.
void Maschine::addOscillators() {
    static const char* const ids[3][8]{{"a_type", "a1", "a2", "a3", "a4", "a5", "a6", "a7"},
                                       {"b_type", "b1", "b2", "b3", "b4", "b5", "b6", "b7"},
                                       {"c_type", "c1", "c2", "c3", "c4", "c5", "c6", "c7"}};
    static const char* const names[3][8]{
        {"Osc 1", "Osc 1 R1", "Osc 1 R2", "Osc 1 R3", "Osc 1 R4", "Osc 1 R5", "Osc 1 R6", "Osc 1 R7"},
        {"Osc 2", "Osc 2 R1", "Osc 2 R2", "Osc 2 R3", "Osc 2 R4", "Osc 2 R5", "Osc 2 R6", "Osc 2 R7"},
        {"Osc 3", "Osc 3 R1", "Osc 3 R2", "Osc 3 R3", "Osc 3 R4", "Osc 3 R5", "Osc 3 R6", "Osc 3 R7"}};
    // Comme sous Windows : ni entree audio, ni corde.
    const std::vector<int> types{ot_classic, ot_modern, ot_wavetable, ot_window, ot_sine,
                                 ot_FM2,     ot_FM3,    ot_shnoise,   ot_alias,  ot_twist};
    for (int o = 0; o < 3; ++o) {
        choice(ids[o][0], names[o][0], [this, o] { return &scene().osc[o].type; }, types);
        for (int k = 0; k < n_osc_params; ++k)
            pot(ids[o][k + 1], names[o][k + 1], [this, o, k] { return &scene().osc[o].p[k]; }, true);
    }
}

void Maschine::addMixer() {
    pot("octave1", "Octave 1", [this] { return &scene().osc[0].octave; });
    pot("octave2", "Octave 2", [this] { return &scene().osc[1].octave; });
    pot("octave3", "Octave 3", [this] { return &scene().osc[2].octave; });
    pot("accord1", "Accord 1", [this] { return &scene().osc[0].pitch; });
    pot("accord2", "Accord 2", [this] { return &scene().osc[1].pitch; });
    pot("accord3", "Accord 3", [this] { return &scene().osc[2].pitch; });
    pot("hauteur", "Hauteur", [this] { return &scene().pitch; });
    pot("derive", "Derive", [this] { return &scene().drift; });
    level("niveau1", "Niveau 1", [this] { return &scene().level_o1; }, [this] { return &scene().mute_o1; });
    level("niveau2", "Niveau 2", [this] { return &scene().level_o2; }, [this] { return &scene().mute_o2; });
    level("niveau3", "Niveau 3", [this] { return &scene().level_o3; }, [this] { return &scene().mute_o3; });
    level("bruit", "Bruit", [this] { return &scene().level_noise; }, [this] { return &scene().mute_noise; });
    level(
        "ring12", "Ring 1x2", [this] { return &scene().level_ring_12; },
        [this] { return &scene().mute_ring_12; });
    level(
        "ring23", "Ring 2x3", [this] { return &scene().level_ring_23; },
        [this] { return &scene().mute_ring_23; });
    pot("couleur", "Couleur", [this] { return &scene().noise_colour; });
    pot("fm", "FM", [this] { return &scene().fm_depth; });
}

void Maschine::addFilters() {
    pot("f1_type", "Filtre 1", [this] { return &scene().filterunit[0].type; });
    pot("f1_var", "Variante 1", [this] { return &scene().filterunit[0].subtype; });
    pot("f1_env", "Env 1", [this] { return &scene().filterunit[0].envmod; });
    pot("f1_note", "Clavier 1", [this] { return &scene().filterunit[0].keytrack; });
    pot("f2_type", "Filtre 2", [this] { return &scene().filterunit[1].type; });
    pot("f2_var", "Variante 2", [this] { return &scene().filterunit[1].subtype; });
    pot("f2_freq", "Freq. 2", [this] { return &scene().filterunit[1].cutoff; });
    pot("f2_reso", "Reson. 2", [this] { return &scene().filterunit[1].resonance; });
    pot("f2_env", "Env 2", [this] { return &scene().filterunit[1].envmod; });
    pot("f2_note", "Clavier 2", [this] { return &scene().filterunit[1].keytrack; });
    pot("branche", "Branchem.", [this] { return &scene().filterblock_configuration; });
    pot("balance", "Balance", [this] { return &scene().filter_balance; });
    pot("retour", "Retour", [this] { return &scene().feedback; });
    pot("satur", "Satur.", [this] { return &scene().wsunit.type; });
    pot("fm_mode", "Trajet FM", [this] { return &scene().fm_switch; });
    pot("pan", "Pan", [this] { return &scene().pan; });
}

void Maschine::addEnvelopes() {
    pot("declin", "Declin", [this] { return &scene().adsr[0].d; });
    pot("maintien", "Maintien", [this] { return &scene().adsr[0].s; });
    pot("fe_a", "Filt. att.", [this] { return &scene().adsr[1].a; });
    pot("fe_d", "Filt. dec.", [this] { return &scene().adsr[1].d; });
    pot("fe_s", "Filt. main", [this] { return &scene().adsr[1].s; });
    pot("fe_r", "Filt. rel.", [this] { return &scene().adsr[1].r; });
    pot("velocite", "Velocite", [this] { return &scene().vca_velsense; });
    pot("glisse", "Glisse", [this] { return &scene().portamento; });
    pot("jeu", "Jeu", [this] { return &scene().polymode; });
    pot("voix", "Voix max", [this] { return &engine.patch().polylimit; });
    pot("largeur", "Largeur", [this] { return &scene().width; });
    pot("niveau", "Niv. scene", [this] { return &scene().volume; });
    add({"bend", "Bend", 0, [this] { return read(&scene().pbrange_up); },
         [this](float v) {
             write(&scene().pbrange_up, v);
             write(&scene().pbrange_dn, v);
         },
         [this](float v) {
             const juce::ScopedLock reader(engine.reading());
             return show(&scene().pbrange_up, v);
         }});
    pot("scenes", "Scenes", [this] { return &engine.patch().scenemode; });
    add({"partie", "Je regle", 2, [this] { return float(part.load()); },
         [this](float v) { part = board::choice(v, 2); },
         [](float v) {
             return juce::String(v > .5f ? "Scene B" : "Scene A");
         }});
    pot("effets", "Effets", [this] { return &engine.patch().fx_bypass; });
}

Parameter* Maschine::target() {
    auto& s = scene();
    Parameter* const all[]{&s.filterunit[0].cutoff,
                           &s.filterunit[0].resonance,
                           &s.filterunit[1].cutoff,
                           &s.filterunit[1].resonance,
                           &s.wsunit.drive,
                           &s.feedback,
                           &s.filter_balance,
                           &s.fm_depth,
                           &s.pitch,
                           &s.osc[0].pitch,
                           &s.osc[1].pitch,
                           &s.osc[2].pitch,
                           &s.osc[0].p[0],
                           &s.osc[0].p[1],
                           &s.osc[0].p[2],
                           &s.osc[0].p[3],
                           &s.osc[1].p[0],
                           &s.osc[1].p[1],
                           &s.osc[1].p[2],
                           &s.osc[1].p[3],
                           &s.osc[2].p[0],
                           &s.osc[2].p[1],
                           &s.osc[2].p[2],
                           &s.osc[2].p[3],
                           &s.level_o1,
                           &s.level_o2,
                           &s.level_o3,
                           &s.level_noise,
                           &s.noise_colour,
                           &s.pan,
                           &s.width,
                           &s.volume};
    static_assert(std::size(all) == size_t(aimCount));
    return all[aim];
}

float Maschine::route() {
    auto* p = target();
    auto& synth = engine.synth();
    if (!usable(p) || !synth.isValidModulation(p->id, movers[mover]))
        return 0;
    return synth.getModDepth01(p->id, movers[mover], part, 0);
}

void Maschine::setRoute(float depth) {
    auto* p = target();
    auto& synth = engine.synth();
    if (!usable(p) || !synth.isValidModulation(p->id, movers[mover]))
        return;
    if (std::abs(depth) < .005f)
        synth.clearModulation(p->id, movers[mover], part, 0, false);
    else
        synth.setModDepth01(p->id, movers[mover], part, 0, depth);
}

// Deux pages pour les douze LFO : le premier potard dit lequel on regle.
void Maschine::addMovers() {
    add({"lfo", "Quel LFO", moverCount, [this] { return board::place(mover, moverCount); },
         [this](float v) { mover = board::choice(v, moverCount); },
         [](float v) {
             return juce::String(moverNames[board::choice(v, moverCount)]);
         }});
    const auto lfo = [this]() -> LFOStorage& {
        return scene().lfo[mover];
    };
    pot("l_forme", "Forme", [=] { return &lfo().shape; });
    pot("l_vitesse", "Vitesse", [=] { return &lfo().rate; });
    pot("l_dose", "Dose", [=] { return &lfo().magnitude; });
    add({"l_cible", "Cible", aimCount, [this] { return board::place(aim, aimCount); },
         [this](float v) { aim = board::choice(v, aimCount); },
         [](float v) {
             return juce::String(aimNames[board::choice(v, aimCount)]);
         }});
    add({"l_vers", "Vers cible", 0, [this] { return .5f + .5f * juce::jlimit(-1.f, 1.f, route()); },
         [this](float v) { setRoute(2 * v - 1); },
         [](float v) {
             const int depth = juce::roundToInt(200 * v - 100);
             return depth == 0 ? juce::String("Rien") : (depth > 0 ? "+" : "") + juce::String(depth) + " %";
         }});
    pot("l_deforme", "Deforme", [=] { return &lfo().deform; });
    pot("l_phase", "Phase", [=] { return &lfo().start_phase; });
    pot("l_depart", "Depart LFO", [=] { return &lfo().trigmode; });
    pot("l_uni", "Unipolaire", [=] { return &lfo().unipolar; });
    pot("l_delai", "LFO delai", [=] { return &lfo().delay; });
    pot("l_a", "LFO att.", [=] { return &lfo().attack; });
    pot("l_h", "LFO tenue", [=] { return &lfo().hold; });
    pot("l_d", "LFO declin", [=] { return &lfo().decay; });
    pot("l_s", "LFO maint.", [=] { return &lfo().sustain; });
    pot("l_r", "LFO rel.", [=] { return &lfo().release; });
}

// Deux pages pour les seize emplacements d'effets de Surge.
void Maschine::addEffects() {
    add({"emplac", "Emplac.", slotCount, [this] { return board::place(slot, slotCount); },
         [this](float v) { slot = board::choice(v, slotCount); },
         [](float v) {
             return juce::String(slotNames[board::choice(v, slotCount)]);
         }});
    std::vector<int> types;
    for (int t = 0; t < n_fx_types; ++t)
        if (t != fxt_vocoder && t != fxt_audio_input)
            types.push_back(t);
    choice("effet", "Effet", [this] { return &engine.patch().fx[slots[slot]].type; }, types);
    static const char* const ids[]{"x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12"};
    static const char* const names[]{"Effet R1", "Effet R2",  "Effet R3",  "Effet R4",
                                     "Effet R5", "Effet R6",  "Effet R7",  "Effet R8",
                                     "Effet R9", "Effet R10", "Effet R11", "Effet R12"};
    for (int k = 0; k < n_fx_params; ++k)
        pot(ids[k], names[k], [this, k] { return &engine.patch().fx[slots[slot]].p[k]; }, true);
    pot("envoi1", "Vers env.1", [this] { return &scene().send_level[0]; });
    pot("envoi2", "Vers env.2", [this] { return &scene().send_level[1]; });
}

void Maschine::prepareToPlay(double rate, int) {
    engine.prepare(rate);
}

void Maschine::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    const juce::ScopedNoDenormals noDenormals;
    if (audio.getNumChannels() < 2 || audio.getNumSamples() == 0)
        return;
    const auto now = clock();
    engine.process(audio, midi, {now.tempo, now.quarters, now.playing && getPlayHead() != nullptr}, [this] {
        if (seenLoads != engine.loads()) { // un nouveau son : on regle la scene qu'il joue
            seenLoads = engine.loads();
            const auto& patch = engine.patch();
            if (patch.scenemode.val.i == sm_single)
                part = juce::jlimit(0, 1, patch.scene_active.val.i);
        }
        sync();
    });
}

void Maschine::getStateInformation(juce::MemoryBlock& data) {
    juce::XmlElement xml("SXTMASCHINE");
    const auto& group = soundBank()[size_t(engine.family())];
    xml.setAttribute("famille", group.name);
    xml.setAttribute("son", group.sounds[size_t(engine.sound())].name);
    xml.setAttribute("partie", part.load());
    xml.setAttribute("lfo", mover.load());
    xml.setAttribute("cible", aim.load());
    xml.setAttribute("emplac", slot.load());
    // Un son encore en route vers le moteur sera recharge par son nom.
    if (!engine.loading())
        xml.createNewChildElement("SURGE")->addTextElement(engine.save().toBase64Encoding());
    copyXmlToBinary(xml, data);
}

void Maschine::setStateInformation(const void* data, int size) {
    const auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName("SXTMASCHINE"))
        return;
    const auto& bank = soundBank();
    int family = 0, sound = 0;
    for (size_t f = 0; f < bank.size(); ++f)
        for (size_t s = 0; s < bank[f].sounds.size(); ++s)
            if (bank[f].name == xml->getStringAttribute("famille") &&
                bank[f].sounds[s].name == xml->getStringAttribute("son")) {
                family = int(f);
                sound = int(s);
            }
    juce::MemoryBlock raw;
    const auto* saved = xml->getChildByName("SURGE");
    const bool whole =
        saved != nullptr && raw.fromBase64Encoding(saved->getAllSubText()) && raw.getSize() > 64;
    engine.load(whole ? raw : bank[size_t(family)].sounds[size_t(sound)].raw, family, sound);
    const auto pick = [&xml](const char* name, int count) {
        return juce::jlimit(0, count - 1, xml->getIntAttribute(name));
    };
    part = pick("partie", 2);
    seenLoads = engine.loads();
    mover = pick("lfo", moverCount);
    aim = pick("cible", aimCount);
    slot = pick("emplac", slotCount);
    reload();
}

} // namespace sxt

#ifndef SXT_TEST
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new sxt::Maschine;
}
#endif
