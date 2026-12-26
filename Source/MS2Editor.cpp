/*
 * MODULE-SXT (ANKS Labs) : l'interface qui pilote le moteur Surge, sur le modèle des machines ANKS Labs.
 * GPL-3.0-or-later.
 */
#include "MS2Editor.h"
#include <tuple>

namespace
{
using ParamGetter = std::function<Parameter*()>;

// Les noms des réglages de Surge, en français pour ceux qu'on voit le plus
juce::String frName (const juce::String& n)
{
    static const std::map<juce::String, juce::String> m = {
        { "Position", "POSITION" }, { "Morph", "MORPH" }, { "Warp", "WARP" }, { "Unison Detune", "DESACCORD" },
        { "Unison Voices", "VOIX" }, { "Cutoff", "CUTOFF" }, { "Resonance", "RESO" }, { "Attack", "ATTAQUE" },
        { "Decay", "DECAY" }, { "Sustain", "MAINTIEN" }, { "Release", "RELACHE" }, { "Rate", "VITESSE" },
        { "Amplitude", "QUANTITE" }, { "Deform", "FORME" }, { "Phase", "PHASE" }, { "Delay", "DELAI" },
        { "Hold", "TENUE" }, { "Drive", "DRIVE" }, { "Mix", "MIX" }, { "Feedback", "RETOUR" }, { "Width", "LARGEUR" },
        { "Pitch", "HAUTEUR" }, { "Volume", "VOLUME" }, { "Pan", "PAN" }, { "Shape", "FORME" }, { "Sync", "SYNC" },
        { "Pulse Width", "LARGEUR" }, { "Sub Mix", "SUB" }, { "Sub Width", "SUB LARG" }, { "Formant", "FORMANT" },
        { "Skew Vertical", "INCLINE V" }, { "Saturate", "SATURE" }, { "FM Depth", "FM" },
        { "Low Cut", "COUPE BAS" }, { "High Cut", "COUPE HAUT" }, { "Envelope Mod", "ENV" }, { "Keytrack", "CLAVIER" },
        { "Portamento", "GLIDE" }, { "Velocity > VCA Gain", "VELOCITE" }, { "Osc Drift", "DERIVE" },
        { "Frequency", "FREQUENCE" }, { "Gain", "GAIN" }, { "Bandwidth", "LARGEUR B" }, { "Time", "TEMPS" },
        { "Size", "TAILLE" }, { "Damping", "AMORTI" }, { "Pre-Delay", "PRE-DELAI" }, { "Depth", "PROFONDEUR" } };
    auto it = m.find (n);
    return it != m.end() ? it->second : n.toUpperCase().substring (0, 12);
}

struct SourceDef { int ms; const char* name; int role; };
const std::vector<SourceDef>& sources()
{
    static const std::vector<SourceDef> s = {
        { ms_lfo1, "LFO 1", 0 }, { ms_lfo2, "LFO 2", 0 }, { ms_lfo3, "LFO 3", 0 }, { ms_lfo4, "LFO 4", 0 },
        { ms_lfo5, "LFO 5", 0 }, { ms_lfo6, "LFO 6", 0 },
        { ms_slfo1, "S-LFO 1", 2 }, { ms_slfo2, "S-LFO 2", 2 }, { ms_slfo3, "S-LFO 3", 2 }, { ms_slfo4, "S-LFO 4", 2 },
        { ms_slfo5, "S-LFO 5", 2 }, { ms_slfo6, "S-LFO 6", 2 },
        { ms_ampeg, "ENV AMPLI", 1 }, { ms_filtereg, "ENV FILTRE", 1 }, { ms_velocity, "VELOCITE", 3 },
        { ms_keytrack, "NOTE", 3 }, { ms_modwheel, "MOLETTE", 3 }, { ms_aftertouch, "AFTERTOUCH", 3 },
        { ms_random_bipolar, "ALEA", 3 }, { ms_alternate_bipolar, "ALTERNE", 3 },
        { ms_ctrl1, "MACRO 1", 4 }, { ms_ctrl2, "MACRO 2", 4 }, { ms_ctrl3, "MACRO 3", 4 }, { ms_ctrl4, "MACRO 4", 4 },
        { ms_ctrl5, "MACRO 5", 4 }, { ms_ctrl6, "MACRO 6", 4 }, { ms_ctrl7, "MACRO 7", 4 }, { ms_ctrl8, "SEQ MOD", 5 } };
    return s;
}

enum Family { famOsc, famMix, famFilter, famEnv, famLfo, famFx, famPlay, famSources, famBank, famMine, numFamilies };
const char* familyNames[numFamilies] = { "OSC", "MIXEUR", "FILTRES", "ENV", "LFO", "EFFETS", "JEU", "SOURCES", "BANQUE", "MES PRESETS" };
const int familyRoles[numFamilies] = { 0, 3, 1, 2, 0, 5, 3, 4, 0, 4 };

// Un panneau ANKS Labs : coin coupé en haut à gauche, trait de couleur, titre, équerre en bas à droite
void drawPanel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title, juce::Colour colour, const juce::String& right = {})
{
    const auto r = area.toFloat();
    const float c = 10.0f;
    juce::Path p;
    p.startNewSubPath (r.getX() + c, r.getY());
    p.lineTo (r.getRight(), r.getY());
    p.lineTo (r.getRight(), r.getBottom());
    p.lineTo (r.getX(), r.getBottom());
    p.lineTo (r.getX(), r.getY() + c);
    p.closeSubPath();
    g.setColour (Pal::panel);
    g.fillPath (p);
    g.setColour (Pal::line);
    g.strokePath (p, juce::PathStrokeType (1.0f));
    g.setColour (colour);
    g.fillRect (r.getX() + c, r.getY(), 46.0f, 2.5f);
    g.drawLine (r.getRight() - 9.0f, r.getBottom() - 1.0f, r.getRight() - 1.0f, r.getBottom() - 1.0f, 1.5f);
    g.drawLine (r.getRight() - 1.0f, r.getBottom() - 9.0f, r.getRight() - 1.0f, r.getBottom() - 1.0f, 1.5f);
    g.setFont (Pal::mono (11.0f, true));
    g.drawText (title, area.getX() + 14, area.getY() + 5, area.getWidth() - 28, 18, juce::Justification::centredLeft, true);
    if (right.isNotEmpty())
    {
        g.setColour (Pal::dim);
        g.setFont (Pal::mono (10.0f));
        g.drawText (right, area.getX() + 14, area.getY() + 5, area.getWidth() - 28, 18, juce::Justification::centredRight, true);
    }
}
} // namespace

//==============================================================================
struct MS2Editor::Content : public juce::Component, public juce::DragAndDropContainer
{
    MS2Processor& proc;
    SurgeSynthesizer& synth;
    int armed = -1;                         // source « armée » : glisser un potard règle sa quantité de modulation

    explicit Content (MS2Processor& p) : proc (p), synth (*p.surge) { build(); }

    SurgeSceneStorage& sc() { return proc.scene (0); }

    // les sources du mixeur et leur interrupteur de coupure
    std::vector<std::tuple<Parameter*, Parameter*, const char*>> mixPairs()
    {
        auto& s = sc();
        return { { &s.level_o1, &s.mute_o1, "OSC 1" }, { &s.level_o2, &s.mute_o2, "OSC 2" }, { &s.level_o3, &s.mute_o3, "OSC 3" },
                 { &s.level_noise, &s.mute_noise, "BRUIT" }, { &s.level_ring_12, &s.mute_ring_12, "RING 1x2" },
                 { &s.level_ring_23, &s.mute_ring_23, "RING 2x3" } };
    }
    juce::String muteName (Parameter* m)
    {
        for (auto& [lvl, mute, name] : mixPairs()) if (mute == m) return name;
        return frName (m->get_name());
    }
    // toucher le niveau d'une source coupée la rallume (sinon on tourne le bouton pour rien)
    void unmuteFor (Parameter* p)
    {
        for (auto& [lvl, mute, name] : mixPairs())
            if (lvl == p && mute->val.b) proc.setParam01 (mute, 0.0f);
    }

    //==========================================================================
    // Potard lié à un réglage du moteur : nom en haut, valeur en bas, anneau de modulation
    //==========================================================================
    struct Knob : public juce::Component, public juce::DragAndDropTarget
    {
        Knob (Content& c, ParamGetter g, juce::String lbl, juce::Colour col) : owner (c), get (std::move (g)), label (std::move (lbl)), colour (col) {}

        Content& owner;
        ParamGetter get;
        juce::String label;
        juce::Colour colour;
        float shown = -1.0f, shownMod = 0.0f;
        bool hover = false, dragging = false;
        float dragStart = 0.0f;

        Parameter* param() const { return get ? get() : nullptr; }
        bool valid() const { auto* p = param(); return p != nullptr && p->ctrltype != ct_none; }
        float modTotal() const
        {
            auto* p = param();
            if (p == nullptr) return 0.0f;
            float t = 0.0f;
            for (auto& s : sources())
                if (owner.synth.isValidModulation (p->id, (modsources) s.ms))
                    t += owner.synth.getModDepth01 (p->id, (modsources) s.ms, 0, 0);
            return t;
        }
        void refresh()
        {
            if (! valid()) { if (shown != -2.0f) { shown = -2.0f; repaint(); } return; }
            const float v = owner.proc.getParam01 (param());
            const float m = modTotal();
            if (std::abs (v - shown) > 0.0005f || std::abs (m - shownMod) > 0.0005f)
            {
                shown = v; shownMod = m; repaint();
            }
        }
        bool armedHere() const { return owner.armed >= 0 && valid() && owner.synth.isValidModulation (param()->id, (modsources) owner.armed); }

        void paint (juce::Graphics& g) override
        {
            const bool ok = valid();
            auto r = getLocalBounds().toFloat();
            g.setFont (Pal::mono (10.0f, true));
            g.setColour (ok ? Pal::dim : Pal::line);
            g.drawFittedText (label, getLocalBounds().removeFromTop (16), juce::Justification::centred, 1, 0.75f);

            const float d = juce::jmin (r.getWidth() - 14.0f, r.getHeight() - 40.0f);
            const auto k = juce::Rectangle<float> (d, d).withCentre ({ r.getCentreX(), 18.0f + d * 0.5f });
            const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
            const float rad = d * 0.44f;
            juce::Path bg; bg.addCentredArc (k.getCentreX(), k.getCentreY(), rad, rad, 0.0f, a0, a1, true);
            g.setColour (Pal::line);
            g.strokePath (bg, juce::PathStrokeType (3.0f));
            g.setColour (Pal::panelHi);
            g.fillEllipse (k.reduced (d * 0.18f));
            g.setColour (Pal::line);
            g.drawEllipse (k.reduced (d * 0.18f), 1.0f);
            juce::String valueText;
            if (ok)
            {
                const float v = juce::jlimit (0.0f, 1.0f, owner.proc.getParam01 (param()));
                const float av = a0 + (a1 - a0) * v;
                juce::Path arc; arc.addCentredArc (k.getCentreX(), k.getCentreY(), rad, rad, 0.0f, a0, av, true);
                g.setColour (colour);
                g.strokePath (arc, juce::PathStrokeType (3.0f));
                const float m = modTotal();
                if (std::abs (m) > 0.001f)
                {
                    const float am = juce::jlimit (a0, a1, av + (a1 - a0) * m);
                    juce::Path ring; ring.addCentredArc (k.getCentreX(), k.getCentreY(), rad + 4.0f, rad + 4.0f, 0.0f, juce::jmin (av, am), juce::jmax (av, am), true);
                    g.setColour (Pal::violet.withAlpha (0.9f));
                    g.strokePath (ring, juce::PathStrokeType (2.0f));
                }
                g.setColour (Pal::text);
                const float px = k.getCentreX() + std::cos (av - juce::MathConstants<float>::halfPi) * rad * 0.62f;
                const float py = k.getCentreY() + std::sin (av - juce::MathConstants<float>::halfPi) * rad * 0.62f;
                g.drawLine (k.getCentreX() + (px - k.getCentreX()) * 0.35f, k.getCentreY() + (py - k.getCentreY()) * 0.35f, px, py, 2.2f);
                g.setColour (colour);
                g.fillEllipse (k.getCentreX() + std::cos (av - juce::MathConstants<float>::halfPi) * rad - 2.5f,
                               k.getCentreY() + std::sin (av - juce::MathConstants<float>::halfPi) * rad - 2.5f, 5.0f, 5.0f);
                valueText = armedHere()
                    ? "MOD " + juce::String (juce::roundToInt (owner.synth.getModDepth01 (param()->id, (modsources) owner.armed, 0, 0) * 100.0f)) + " %"
                    : juce::String (param()->get_display());
            }
            if (armedHere())
            {
                g.setColour (Pal::violet.withAlpha (0.35f));
                g.drawRect (r.reduced (1.0f), 1.0f);
            }
            g.setFont (Pal::mono (10.0f));
            g.setColour (ok ? (hover || dragging ? Pal::text : Pal::dim) : Pal::line);
            g.drawFittedText (valueText, getLocalBounds().removeFromBottom (16), juce::Justification::centred, 1, 0.7f);
        }
        void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (! valid()) return;
            if (e.mods.isPopupMenu()) { menu(); return; }
            owner.unmuteFor (param());
            dragging = true;
            dragStart = armedHere() ? owner.synth.getModDepth01 (param()->id, (modsources) owner.armed, 0, 0) : owner.proc.getParam01 (param());
            if (! armedHere()) owner.proc.beginGesture (param());
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! dragging || ! valid()) return;
            const float sens = e.mods.isShiftDown() ? 900.0f : 220.0f;
            const float v = dragStart - (float) e.getDistanceFromDragStartY() / sens + (float) e.getDistanceFromDragStartX() / (sens * 2.0f);
            if (armedHere())
                owner.synth.setModDepth01 (param()->id, (modsources) owner.armed, 0, 0, juce::jlimit (-1.0f, 1.0f, v));
            else
                owner.proc.setParam01 (param(), juce::jlimit (0.0f, 1.0f, v));
            refresh();
        }
        void mouseUp (const juce::MouseEvent&) override
        {
            if (dragging && ! armedHere() && valid()) owner.proc.endGesture (param());
            dragging = false;
            repaint();
        }
        void mouseDoubleClick (const juce::MouseEvent&) override
        {
            if (! valid()) return;
            if (armedHere())
                owner.synth.clearModulation (param()->id, (modsources) owner.armed, 0, 0, false);
            else
                owner.proc.setParam01 (param(), param()->get_default_value_f01());
            refresh();
        }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            if (! valid()) return;
            owner.unmuteFor (param());
            const float step = (e.mods.isShiftDown() ? 0.002f : 0.02f) * (w.deltaY > 0 ? 1.0f : -1.0f);
            owner.proc.setParam01 (param(), juce::jlimit (0.0f, 1.0f, owner.proc.getParam01 (param()) + step));
            refresh();
        }
        void menu()
        {
            auto* p = param();
            juce::PopupMenu m;
            m.addSectionHeader (juce::String (p->get_full_name()));
            m.addItem (1, "Valeur par defaut");
            juce::PopupMenu add;
            std::vector<int> srcIds;
            int id = 100;
            for (auto& s : sources())
                if (owner.synth.isValidModulation (p->id, (modsources) s.ms))
                {
                    const bool active = owner.synth.isActiveModulation (p->id, (modsources) s.ms, 0, 0);
                    if (active)
                    {
                        juce::PopupMenu sub;
                        for (int q : { -100, -50, -25, -10, 10, 25, 50, 100 })
                            sub.addItem (id * 100 + 50 + q / 5, (q > 0 ? "+" : "") + juce::String (q) + " %");
                        sub.addSeparator();
                        sub.addItem (id * 100 + 99, "Supprimer");
                        m.addSubMenu (juce::String (s.name) + "  " + juce::String (juce::roundToInt (owner.synth.getModDepth01 (p->id, (modsources) s.ms, 0, 0) * 100.0f)) + " %", sub);
                    }
                    else
                        add.addItem (id * 100 + 55, s.name);
                    srcIds.push_back (s.ms);
                    ++id;
                }
            m.addSeparator();
            m.addSubMenu ("Brancher une source (25 %)", add);
            juce::Component::SafePointer<Knob> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options(), [safe, srcIds] (int r)
            {
                if (safe == nullptr || r <= 0 || ! safe->valid()) return;
                auto* pp = safe->param();
                if (r == 1) { safe->owner.proc.setParam01 (pp, pp->get_default_value_f01()); return; }
                const int idx = r / 100 - 100, code = r % 100;
                if (! juce::isPositiveAndBelow (idx, (int) srcIds.size())) return;
                const auto ms = (modsources) srcIds[(size_t) idx];
                if (code == 99) safe->owner.synth.clearModulation (pp->id, ms, 0, 0, false);
                else safe->owner.synth.setModDepth01 (pp->id, ms, 0, 0, (float) ((code - 50) * 5) / 100.0f);
                safe->refresh();
            });
        }
        bool isInterestedInDragSource (const SourceDetails& d) override
        {
            return valid() && d.description.toString().startsWith ("src:")
                && owner.synth.isValidModulation (param()->id, (modsources) d.description.toString().substring (4).getIntValue());
        }
        void itemDropped (const SourceDetails& d) override
        {
            if (! valid()) return;
            const auto ms = (modsources) d.description.toString().substring (4).getIntValue();
            if (std::abs (owner.synth.getModDepth01 (param()->id, ms, 0, 0)) < 0.001f)
                owner.synth.setModDepth01 (param()->id, ms, 0, 0, 0.25f);
            refresh();
        }
    };

    //==========================================================================
    // Liste déroulante liée à un réglage entier du moteur (types d'oscillateur, de filtre, d'effet...)
    //==========================================================================
    struct ParamCombo : public juce::ComboBox
    {
        ParamCombo (Content& c, ParamGetter g, std::function<bool (int)> keep = {}) : owner (c), get (std::move (g)), keepFn (std::move (keep))
        {
            onChange = [this]
            {
                if (filling) return;
                auto* p = get();
                if (p == nullptr) return;
                const int v = getSelectedId() - 1000;
                owner.proc.setParam01 (p, p->valtype == vt_bool ? (float) v : p->value_to_normalized ((float) v));
            };
        }
        void fill()
        {
            auto* p = get();
            filling = true;
            clear (juce::dontSendNotification);
            if (p != nullptr && p->valtype == vt_bool && p->ctrltype == ct_bool_mute)
            {
                const auto n = owner.muteName (p);
                addItem (n + " : ACTIF", 1000);
                addItem (n + " : COUPE", 1001);
            }
            else if (p != nullptr && p->valtype == vt_bool)
            {
                addItem (frName (p->get_name()) + " : NON", 1000);
                addItem (frName (p->get_name()) + " : OUI", 1001);
            }
            if (p != nullptr && p->valtype == vt_int)
                for (int i = p->val_min.i; i <= p->val_max.i; ++i)
                    if (! keepFn || keepFn (i))
                        addItem (juce::String (p->get_display (true, p->value_to_normalized ((float) i))).toUpperCase(), 1000 + i);
            lastVal = -9999;
            filling = false;
            refresh();
        }
        void refresh()
        {
            auto* p = get();
            if (p == nullptr || p->valtype == vt_float) return;
            const int cur = p->valtype == vt_bool ? (p->val.b ? 1 : 0) : p->val.i;
            if (cur != lastVal)
            {
                lastVal = cur;
                filling = true;
                setSelectedId (1000 + lastVal, juce::dontSendNotification);
                filling = false;
            }
        }
        Content& owner;
        ParamGetter get;
        std::function<bool (int)> keepFn;
        int lastVal = -9999;
        bool filling = false;
    };

    //==========================================================================
    // Pastille de source : clic = armer (les potards règlent alors sa quantité), glisser = brancher
    //==========================================================================
    struct SourcePill : public juce::Component
    {
        SourcePill (Content& c, const SourceDef& d) : owner (c), def (d) {}
        Content& owner;
        SourceDef def;
        void paint (juce::Graphics& g) override
        {
            const bool on = owner.armed == def.ms;
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            const auto col = Pal::role (def.role);
            g.setColour (on ? col.withAlpha (0.45f) : Pal::panelHi);
            g.fillRect (r);
            g.setColour (col.withAlpha (on ? 1.0f : 0.55f));
            g.drawRect (r, 1.0f);
            g.fillRect (r.getX() + 5.0f, r.getY() + 5.0f, 5.0f, 5.0f);
            g.setColour (Pal::text);
            g.setFont (Pal::mono (11.0f, true));
            g.drawFittedText (def.name, getLocalBounds().reduced (4, 0), juce::Justification::centred, 1, 0.75f);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (e.getDistanceFromDragStart() > 6)
                if (auto* dc = juce::DragAndDropContainer::findParentDragContainerFor (this))
                    if (! dc->isDragAndDropActive())
                        dc->startDragging ("src:" + juce::String (def.ms), this);
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.getDistanceFromDragStart() > 6) return;
            owner.armed = owner.armed == def.ms ? -1 : def.ms;
            owner.repaint();
        }
    };

    //==========================================================================
    // Écran graphique : oscilloscope de la sortie, ou forme d'une enveloppe
    //==========================================================================
    struct Screen : public juce::Component
    {
        Screen (Content& c, int m, juce::String t, juce::Colour col, int env = 0) : owner (c), mode (m), title (std::move (t)), colour (col), envIndex (env) {}
        Content& owner;
        int mode;                 // 0 oscilloscope, 1 enveloppe
        juce::String title;
        juce::Colour colour;
        int envIndex;
        std::vector<float> buf;

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            g.setColour (Pal::bg);
            g.fillRect (r);
            g.setColour (Pal::grid.withAlpha (0.55f));
            for (int i = 1; i < 8; ++i) g.drawVerticalLine (juce::roundToInt (r.getWidth() * i / 8.0f), 0.0f, r.getHeight());
            for (int i = 1; i < 4; ++i) g.drawHorizontalLine (juce::roundToInt (r.getHeight() * i / 4.0f), 0.0f, r.getWidth());
            g.setColour (Pal::line);
            g.drawRect (r, 1.0f);
            juce::Path p;
            if (mode == 0)
            {
                const int n = (int) buf.size();
                for (int i = 0; i < n; ++i)
                {
                    const float x = r.getWidth() * (float) i / (float) juce::jmax (1, n - 1);
                    const float y = r.getCentreY() - juce::jlimit (-1.0f, 1.0f, buf[(size_t) i]) * r.getHeight() * 0.42f;
                    if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
                }
            }
            else
            {
                auto& e = owner.sc().adsr[envIndex];
                auto t = [this] (Parameter& q) { return 0.06f + 0.94f * owner.proc.getParam01 (&q); };
                const float a = t (e.a), d = t (e.d), rl = t (e.r), s = juce::jlimit (0.0f, 1.0f, e.s.val.f);
                const float total = a + d + 0.6f + rl;
                const float w = r.getWidth() - 16.0f, x0 = 8.0f, top = 12.0f, bot = r.getHeight() - 8.0f;
                auto X = [&] (float v) { return x0 + w * v / total; };
                auto Y = [&] (float lvl) { return bot - (bot - top) * lvl; };
                p.startNewSubPath (X (0), Y (0));
                p.lineTo (X (a), Y (1));
                p.quadraticTo (X (a + d * 0.25f), Y (s + (1 - s) * 0.15f), X (a + d), Y (s));
                p.lineTo (X (a + d + 0.6f), Y (s));
                p.quadraticTo (X (a + d + 0.6f + rl * 0.25f), Y (s * 0.15f), X (total), Y (0));
                juce::Path fill (p);
                fill.lineTo (X (total), Y (0));
                fill.closeSubPath();
                g.setColour (colour.withAlpha (0.12f));
                g.fillPath (fill);
            }
            g.setColour (colour.withAlpha (0.25f));
            g.strokePath (p, juce::PathStrokeType (4.0f));
            g.setColour (colour);
            g.strokePath (p, juce::PathStrokeType (1.6f));
            g.setColour (Pal::text);
            g.setFont (Pal::mono (10.5f, true));
            g.drawText (title, 8, 5, getWidth() - 16, 14, juce::Justification::centredLeft, true);
        }
        void tick()
        {
            if (mode == 1) { repaint(); return; }
            const int n = 512;
            buf.resize ((size_t) n);
            const int end = owner.proc.scopePos.load();
            const int size = MS2Processor::scopeSize;
            int start = (end - n - 1024 + size) & (size - 1);
            // départ sur un passage par zéro montant : la forme reste immobile
            for (int i = 0; i < 1024; ++i)
            {
                const int a = (start + i) & (size - 1), b = (start + i + 1) & (size - 1);
                if (owner.proc.scope[(size_t) a] <= 0.0f && owner.proc.scope[(size_t) b] > 0.0f) { start = b; break; }
            }
            float mx = 0.05f;
            for (int i = 0; i < n; ++i) mx = juce::jmax (mx, std::abs (owner.proc.scope[(size_t) ((start + i) & (size - 1))]));
            for (int i = 0; i < n; ++i) buf[(size_t) i] = owner.proc.scope[(size_t) ((start + i) & (size - 1))] / mx;
            repaint();
        }
    };

    //==========================================================================
    // Macro : potard sur une macro du moteur (MACRO 1..6)
    //==========================================================================
    struct MacroKnob : public juce::Component
    {
        MacroKnob (Content& c, int i) : owner (c), index (i) {}
        Content& owner;
        int index;
        float shown = -1.0f, dragStart = 0.0f;
        juce::RangedAudioParameter* prm() const { return owner.proc.macroParam (index); }
        void refresh()
        {
            if (auto* p = prm())
                if (std::abs (p->getValue() - shown) > 0.0005f) { shown = p->getValue(); repaint(); }
        }
        void paint (juce::Graphics& g) override
        {
            auto* p = prm();
            const float v = p ? p->getValue() : 0.0f;
            juce::String name (owner.proc.patch().CustomControllerLabel[index]);
            if (name.isEmpty() || name == "-") name = "MACRO " + juce::String (index + 1);
            g.setColour (Pal::dim);
            g.setFont (Pal::mono (10.0f, true));
            g.drawFittedText (name.toUpperCase(), getLocalBounds().removeFromTop (14), juce::Justification::centred, 1, 0.7f);
            const float d = (float) juce::jmin (getWidth() - 20, getHeight() - 30);
            const auto k = juce::Rectangle<float> (d, d).withCentre ({ getWidth() * 0.5f, 16.0f + d * 0.5f });
            const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f, av = a0 + (a1 - a0) * v;
            juce::Path bg; bg.addCentredArc (k.getCentreX(), k.getCentreY(), d * 0.45f, d * 0.45f, 0.0f, a0, a1, true);
            g.setColour (Pal::line);
            g.strokePath (bg, juce::PathStrokeType (2.5f));
            juce::Path arc; arc.addCentredArc (k.getCentreX(), k.getCentreY(), d * 0.45f, d * 0.45f, 0.0f, a0, av, true);
            g.setColour (Pal::violet);
            g.strokePath (arc, juce::PathStrokeType (2.5f));
            g.setColour (Pal::panelHi);
            g.fillEllipse (k.reduced (d * 0.2f));
            g.setColour (Pal::text);
            g.drawLine (k.getCentreX(), k.getCentreY(), k.getCentreX() + std::cos (av - juce::MathConstants<float>::halfPi) * d * 0.3f,
                        k.getCentreY() + std::sin (av - juce::MathConstants<float>::halfPi) * d * 0.3f, 2.0f);
            g.setColour (Pal::dim);
            g.setFont (Pal::mono (10.0f));
            g.drawText (juce::String (juce::roundToInt (v * 100.0f)) + "%", getLocalBounds().removeFromBottom (13), juce::Justification::centred);
        }
        void mouseDown (const juce::MouseEvent&) override { if (auto* p = prm()) { dragStart = p->getValue(); p->beginChangeGesture(); } }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (auto* p = prm())
                p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 220.0f)));
            refresh();
        }
        void mouseUp (const juce::MouseEvent&) override { if (auto* p = prm()) p->endChangeGesture(); }
        void mouseDoubleClick (const juce::MouseEvent&) override { if (auto* p = prm()) p->setValueNotifyingHost (0.0f); refresh(); }
    };

    //==========================================================================
    // Navigateur de la banque : familles, recherche, liste ; flèches haut / bas = écouter le suivant
    //==========================================================================
    struct Browser : public juce::Component, private juce::ListBoxModel
    {
        struct Entry { juce::String name, family, author; int global; juce::String userName; };

        explicit Browser (Content& c) : owner (c)
        {
            search.setTextToShowWhenEmpty ("rechercher un son...", Pal::dim);
            search.setFont (Pal::mono (13.0f));
            search.setColour (juce::TextEditor::backgroundColourId, Pal::bg);
            search.setColour (juce::TextEditor::outlineColourId, Pal::line);
            search.setColour (juce::TextEditor::textColourId, Pal::text);
            search.onTextChange = [this] { applyFilter(); };
            addAndMakeVisible (search);
            list.setModel (this);
            list.setRowHeight (24);
            list.setColour (juce::ListBox::backgroundColourId, Pal::bg);
            list.setColour (juce::ListBox::outlineColourId, Pal::line);
            list.setOutlineThickness (1);
            addAndMakeVisible (list);
            rebuild();
        }

        void rebuild()
        {
            all.clear();
            cats.clear();
            cats.add ("TOUS");
            for (int i = 0; i < MS2Processor::getNumFactoryPresets(); ++i)
                all.push_back ({ MS2Processor::getFactoryPresetName (i), "INIT", "", i, {} });
            const auto& lib = MS2Processor::library();
            const int nf = MS2Processor::getNumFactoryPresets();
            for (size_t i = 0; i < lib.size(); ++i)
            {
                all.push_back ({ lib[i].name, lib[i].family, lib[i].author, nf + (int) i, {} });
                cats.addIfNotAlreadyThere (lib[i].family);
            }
            for (auto& n : owner.proc.getPresetNames())
                all.push_back ({ n, "MES PRESETS", "", -1, n });
            cats.add ("MES PRESETS");
            catButtons.clear();
            for (auto& c : cats)
            {
                auto* b = catButtons.add (new LedButton());
                b->setButtonText (c);
                b->setClickingTogglesState (false);
                b->onClick = [this, c] { setCategory (c); };
                addAndMakeVisible (b);
            }
            setCategory (catFilter);
            resized();
        }
        void setCategory (const juce::String& c)
        {
            catFilter = cats.contains (c) ? c : "TOUS";
            for (int i = 0; i < catButtons.size(); ++i)
            {
                const bool on = cats[i] == catFilter;
                catButtons[i]->setToggleState (on, juce::dontSendNotification);
                catButtons[i]->setLed (on ? 1.0f : 0.15f, Pal::role (i % 6));
            }
            applyFilter();
        }
        void applyFilter()
        {
            shown.clear();
            const auto q = search.getText().trim();
            for (auto& e : all)
            {
                if (catFilter != "TOUS" && e.family != catFilter) continue;
                if (q.isNotEmpty() && ! e.name.containsIgnoreCase (q) && ! e.author.containsIgnoreCase (q) && ! e.family.containsIgnoreCase (q)) continue;
                shown.push_back (e);
            }
            list.updateContent();
            list.repaint();
            selectCurrent();
        }
        void selectCurrent()
        {
            const int cur = owner.proc.getFactoryIndex();
            const auto curName = owner.proc.getPresetDisplayName();
            for (int i = 0; i < (int) shown.size(); ++i)
                if ((cur >= 0 && shown[(size_t) i].global == cur) || (cur < 0 && shown[(size_t) i].global < 0 && shown[(size_t) i].userName == curName))
                {
                    picking = true;
                    list.selectRow (i, false, true);
                    list.scrollToEnsureRowIsOnscreen (i);
                    picking = false;
                    return;
                }
            picking = true;
            list.deselectAllRows();
            picking = false;
        }
        void resized() override
        {
            auto r = getLocalBounds();
            auto left = r.removeFromLeft (190);
            const int bh = juce::jmin (32, (left.getHeight() - 4) / juce::jmax (1, catButtons.size()));
            for (int i = 0; i < catButtons.size(); ++i)
                catButtons[i]->setBounds (left.getX(), left.getY() + i * bh, left.getWidth() - 8, bh - 4);
            search.setBounds (r.removeFromTop (28));
            r.removeFromTop (6);
            list.setBounds (r);
        }
        int getNumRows() override { return (int) shown.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
        {
            if (! juce::isPositiveAndBelow (row, (int) shown.size())) return;
            const auto& e = shown[(size_t) row];
            const int ci = juce::jmax (0, cats.indexOf (e.family));
            if (selected)
            {
                g.setColour (Pal::role (ci % 6).withAlpha (0.25f));
                g.fillRect (0, 0, w, h);
                g.setColour (Pal::role (ci % 6));
                g.fillRect (0, 0, 3, h);
            }
            else if (row % 2)
            {
                g.setColour (Pal::panel.withAlpha (0.6f));
                g.fillRect (0, 0, w, h);
            }
            g.setColour (Pal::role (ci % 6));
            g.fillRect (10, h / 2 - 3, 6, 6);
            g.setColour (Pal::text);
            g.setFont (Pal::mono (12.5f, true));
            g.drawText (e.name, 26, 0, w * 50 / 100 - 26, h, juce::Justification::centredLeft, true);
            g.setColour (Pal::dim);
            g.setFont (Pal::mono (11.0f));
            g.drawText (e.family, w * 50 / 100, 0, w * 28 / 100, h, juce::Justification::centredLeft, true);
            g.drawText (e.author, w * 78 / 100, 0, w * 22 / 100 - 8, h, juce::Justification::centredLeft, true);
        }
        void listBoxItemClicked (int row, const juce::MouseEvent&) override { pick (row); }
        void selectedRowsChanged (int row) override
        {
            // déplacement au clavier (flèches) : on écoute directement le son choisi
            if (! picking && row >= 0 && list.hasKeyboardFocus (true)) pick (row);
        }
        void pick (int row)
        {
            if (! juce::isPositiveAndBelow (row, (int) shown.size())) return;
            const auto e = shown[(size_t) row];
            picking = true;
            if (e.global >= 0) owner.proc.loadAnyPreset (e.global);
            else if (! owner.proc.loadPreset (e.userName)) owner.showFlash ("PRESET ILLISIBLE");
            picking = false;
            list.grabKeyboardFocus();
        }

        Content& owner;
        juce::TextEditor search;
        juce::ListBox list { "banque", nullptr };
        juce::OwnedArray<LedButton> catButtons;
        std::vector<Entry> all, shown;
        juce::StringArray cats;
        juce::String catFilter { "TOUS" };
        bool picking = false;
    };

    //==========================================================================
    // Construction
    //==========================================================================
    // composants qui restent (en-tête, familles, macros, sortie, séquenceur)
    juce::OwnedArray<juce::Component> fixed;
    juce::OwnedArray<Knob> fixedKnobs;
    juce::OwnedArray<MacroKnob> macroKnobs;
    // composants de la page affichée
    juce::OwnedArray<juce::Component> pageComps;
    std::vector<Knob*> pageKnobs;
    std::vector<ParamCombo*> pageCombos;
    std::vector<Screen*> screens;

    LedButton famButtons[numFamilies];
    juce::OwnedArray<juce::TextButton> tabButtons;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, bankBtn { "BANQUE" }, saveBtn { "SAVE" }, mutateBtn { "VARIER" }, keysBtn { "CLAVIER" };
    juce::TextButton seqOnBtn { "SEQUENCEUR OFF" }, recBtn { "REC" }, shiftL { "<<" }, shiftR { ">>" };
    juce::TextButton patBtn[8];
    juce::ComboBox barsBox, rateBox;
    juce::Slider gateSlider, tempoSlider;
    struct HueBar : public juce::Component
    {
        std::function<void (float)> onChange;
        float value = 0.52f;
        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat().reduced (1.0f);
            const auto bar = r.withTrimmedTop (r.getHeight() * 0.30f).withTrimmedBottom (r.getHeight() * 0.30f);
            juce::ColourGradient grad (juce::Colour::fromHSV (0.0f, 0.8f, 1.0f, 1.0f), r.getX(), 0.0f, juce::Colour::fromHSV (1.0f, 0.8f, 1.0f, 1.0f), r.getRight(), 0.0f, false);
            for (int i = 1; i < 6; ++i) grad.addColour ((double) i / 6.0, juce::Colour::fromHSV ((float) i / 6.0f, 0.8f, 1.0f, 1.0f));
            g.setGradientFill (grad);
            g.fillRect (bar);
            g.setColour (juce::Colours::white);
            g.fillRect (r.getX() + value * r.getWidth() - 1.5f, r.getY(), 3.0f, r.getHeight());
        }
        void set (int x) { value = juce::jlimit (0.0f, 1.0f, (float) x / (float) juce::jmax (1, getWidth())); repaint(); if (onChange) onChange (value); }
        void mouseDown (const juce::MouseEvent& e) override { set (e.x); }
        void mouseDrag (const juce::MouseEvent& e) override { set (e.x); }
    } hueBar;
    std::unique_ptr<StepGrid> stepGrid;
    std::unique_ptr<juce::MidiKeyboardComponent> keyboard;
    std::unique_ptr<Screen> headScope;
    Browser* browser = nullptr;

    int family = famOsc;
    int tab[numFamilies] {};
    int builtFamily = -1, builtTab = -1, builtRev = -1;
    int shownOscType = -1, shownFxType = -1, shownFilterType = -1;
    int lastRev = -1, lastPresetIdx = -99;
    juce::String lastPresetName;
    juce::String flash;
    double flashUntil = 0.0;
    float peakShown = 0.0f;

    // zones (coordonnées de base 1280 x 660)
    const juce::Rectangle<int> famPanel { 8, 58, 168, 420 }, screenA { 184, 86, 410, 392 }, screenB { 602, 86, 410, 392 },
                               wide { 184, 58, 828, 420 }, macroPanel { 1020, 58, 252, 222 }, outPanel { 1020, 288, 252, 190 },
                               seqPanel { 8, 486, 1264, 168 };
    juce::String titleA, titleB, titleWide;

    static constexpr int fxSlots[4] = { fxslot_ains1, fxslot_ains2, fxslot_global1, fxslot_global2 };

    juce::TextButton* fixedButton (juce::TextButton& b, juce::Rectangle<int> r, std::function<void()> fn)
    {
        addAndMakeVisible (b);
        b.setBounds (r);
        b.onClick = std::move (fn);
        return &b;
    }

    void build()
    {
        // --- en-tête
        fixedButton (prevBtn, { 214, 12, 26, 28 }, [this] { stepPreset (-1); });
        addAndMakeVisible (presetBox);
        presetBox.setBounds (244, 12, 236, 28);
        presetBox.onChange = [this] { presetBoxChanged(); };
        fixedButton (nextBtn, { 484, 12, 26, 28 }, [this] { stepPreset (1); });
        fixedButton (bankBtn, { 518, 12, 76, 28 }, [this] { setFamily (famBank); });
        fixedButton (saveBtn, { 598, 12, 56, 28 }, [this] { saveDialog(); });
        fixedButton (mutateBtn, { 658, 12, 70, 28 }, [this] { mutate (juce::ModifierKeys::currentModifiers.isShiftDown()); });
        fixedButton (keysBtn, { 732, 12, 80, 28 }, [this] { toggleKeyboard(); });
        headScope = std::make_unique<Screen> (*this, 0, "", Pal::cyan);
        addAndMakeVisible (*headScope);
        headScope->setBounds (820, 8, 192, 38);
        addAndMakeVisible (hueBar);
        hueBar.setBounds (1020, 12, 240, 28);
        hueBar.onChange = [this] (float h)
        {
            Pal::update (h);
            if (auto* ed = findParentComponentOfClass<MS2Editor>()) { ed->laf.refreshColours(); ed->repaint(); }
            builtRev = -1;           // reconstruit la page avec les nouvelles couleurs
            stepGrid->setAccent (Pal::teal);
            repaint();
        };
        fillPresetBox();

        // --- familles
        for (int i = 0; i < numFamilies; ++i)
        {
            famButtons[i].setButtonText (familyNames[i]);
            fixedButton (famButtons[i], { 14 + (i % 2) * 78, 86 + (i / 2) * 78, 74, 70 }, [this, i] { setFamily (i); });
        }

        // --- macros et sortie
        for (int m = 0; m < 6; ++m)
        {
            auto* k = macroKnobs.add (new MacroKnob (*this, m));
            addAndMakeVisible (k);
            k->setBounds (1030 + (m % 2) * 118, 84 + (m / 2) * 64, 112, 62);
        }
        {
            auto* k = fixedKnobs.add (new Knob (*this, [this] { return &proc.patch().volume; }, "VOLUME", Pal::cyan));
            addAndMakeVisible (k);
            k->setBounds (1036, 316, 150, 150);
        }

        // --- séquenceur (toujours visible)
        fixedButton (seqOnBtn, { 18, 512, 150, 26 }, [this] { proc.seq.on = ! proc.seq.on.load(); });
        addAndMakeVisible (barsBox);
        barsBox.setBounds (18, 544, 150, 24);
        for (int b = 1; b <= 4; ++b) barsBox.addItem (juce::String (b) + (b == 1 ? " mesure" : " mesures"), b);
        barsBox.onChange = [this] { proc.seq.bars = juce::jmax (1, barsBox.getSelectedId()); };
        addAndMakeVisible (rateBox);
        rateBox.setBounds (18, 572, 150, 24);
        rateBox.addItem ("1/8", 1); rateBox.addItem ("1/16", 2); rateBox.addItem ("1/32", 3);
        rateBox.onChange = [this] { proc.seq.rate = juce::jmax (0, rateBox.getSelectedId() - 1); };
        for (auto* s : { &gateSlider, &tempoSlider })
        {
            s->setSliderStyle (juce::Slider::LinearHorizontal);
            s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            addAndMakeVisible (*s);
        }
        gateSlider.setRange (5.0, 100.0, 1.0);
        gateSlider.setBounds (66, 600, 70, 22);
        gateSlider.onValueChange = [this] { proc.seq.gate = (float) gateSlider.getValue() / 100.0f; repaint (seqPanel); };
        tempoSlider.setRange (40.0, 240.0, 1.0);
        tempoSlider.setBounds (66, 626, 70, 22);
        tempoSlider.onValueChange = [this] { proc.seq.tempo = (float) tempoSlider.getValue(); repaint (seqPanel); };
        for (int p = 0; p < 8; ++p)
        {
            patBtn[p].setButtonText (juce::String (p + 1));
            fixedButton (patBtn[p], { 820 + p * 30, 490, 28, 20 }, [this, p] { proc.seq.data.selectPattern (p); });
        }
        fixedButton (shiftL, { 1066, 490, 34, 20 }, [this] { proc.seq.data.rotate (-1, proc.seq.bars.load() * 16); });
        fixedButton (shiftR, { 1102, 490, 34, 20 }, [this] { proc.seq.data.rotate (1, proc.seq.bars.load() * 16); });
        fixedButton (recBtn, { 1142, 490, 56, 20 }, [this] { proc.seq.rec = ! proc.seq.rec.load(); });
        stepGrid = std::make_unique<StepGrid> (proc.seq, Pal::teal);
        addAndMakeVisible (*stepGrid);
        stepGrid->setBounds (184, 514, 1076, 134);
        keyboard = std::make_unique<juce::MidiKeyboardComponent> (proc.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard);
        addChildComponent (*keyboard);
        keyboard->setBounds (184, 514, 1076, 134);
        keyboard->setAvailableRange (24, 108);
        keyboard->setLowestVisibleKey (36);

        setFamily (famOsc);
        refreshAll();
    }

    //==========================================================================
    // Pages
    //==========================================================================
    void setFamily (int f)
    {
        family = f;
        builtFamily = -1;
        rebuildPage();
    }

    void clearPage()
    {
        browser = nullptr;
        pageKnobs.clear();
        pageCombos.clear();
        screens.clear();
        pageComps.clear();
        tabButtons.clear();
    }

    void setTabs (const juce::StringArray& names)
    {
        const int n = names.size();
        if (n == 0) return;
        const int w = juce::jmin (130, (828 - (n - 1) * 3) / n);
        for (int i = 0; i < n; ++i)
        {
            auto* b = tabButtons.add (new juce::TextButton (names[i]));
            addAndMakeVisible (b);
            b->setBounds (184 + i * (w + 3), 58, w, 24);
            b->setClickingTogglesState (false);
            b->setToggleState (i == tab[family], juce::dontSendNotification);
            b->onClick = [this, i] { tab[family] = i; builtFamily = -1; rebuildPage(); };
        }
    }

    struct KnobDef { ParamGetter get; juce::String label; };

    // Remplit un écran : graphique (si la place le permet), listes (2 par ligne), potards (4 par ligne)
    void fillScreen (juce::Rectangle<int> area, std::vector<ParamGetter> combosIn, std::vector<std::function<bool (int)>> keeps,
                     std::vector<KnobDef> knobsIn, int role, int gfxMode, const juce::String& gfxTitle, int env = 0)
    {
        auto in = area.reduced (10).withTrimmedTop (22);
        const int comboRows = ((int) combosIn.size() + 1) / 2;
        const int knobRows = ((int) knobsIn.size() + 3) / 4;
        const bool gfx = gfxMode >= 0 && knobRows <= 1 && comboRows <= 2;
        if (gfx)
        {
            auto* s = new Screen (*this, gfxMode, gfxTitle, Pal::role (role), env);
            pageComps.add (s);
            addAndMakeVisible (s);
            s->setBounds (in.removeFromTop (juce::jmin (196, in.getHeight() - comboRows * 30 - 128 - 4)));
            screens.push_back (s);
            in.removeFromTop (6);
        }
        const int cw = (in.getWidth() - 6) / 2;
        for (size_t i = 0; i < combosIn.size(); ++i)
        {
            auto* c = new ParamCombo (*this, combosIn[i], i < keeps.size() ? keeps[i] : std::function<bool (int)> {});
            pageComps.add (c);
            addAndMakeVisible (c);
            c->setBounds (in.getX() + (int) (i % 2) * (cw + 6), in.getY() + (int) (i / 2) * 30, cw, 26);
            c->fill();
            pageCombos.push_back (c);
        }
        in.removeFromTop (comboRows * 30 + (comboRows > 0 ? 4 : 0));
        const int kw = in.getWidth() / 4;
        const int kh = juce::jmin (128, knobRows > 0 ? in.getHeight() / knobRows : 128);
        for (size_t i = 0; i < knobsIn.size() && i < 12; ++i)
        {
            auto* k = new Knob (*this, knobsIn[i].get, knobsIn[i].label, Pal::role (role));
            pageComps.add (k);
            addAndMakeVisible (k);
            k->setBounds (in.getX() + (int) (i % 4) * kw, in.getY() + (int) (i / 4) * kh, kw, kh);
            pageKnobs.push_back (k);
        }
    }

    void rebuildPage()
    {
        clearPage();
        builtFamily = family;
        builtTab = tab[family];
        builtRev = proc.uiRevision.load();
        for (int i = 0; i < numFamilies; ++i)
        {
            famButtons[i].setToggleState (i == family, juce::dontSendNotification);
            famButtons[i].setLed (i == family ? 1.0f : 0.25f, Pal::role (familyRoles[i]));
        }
        titleA = titleB = titleWide = {};
        auto& s = sc();
        const int role = familyRoles[family];

        switch (family)
        {
            case famOsc:
            {
                setTabs ({ "OSC 1", "OSC 2", "OSC 3" });
                const int o = tab[famOsc];
                auto& osc = s.osc[o];
                shownOscType = osc.type.val.i;
                std::vector<ParamGetter> combos { [&osc] { return &osc.type; } };
                std::vector<std::function<bool (int)>> keeps { [] (int t) { return t != ot_string && t != ot_audioinput; } };
                std::vector<KnobDef> knobs, rest;
                for (int k = 0; k < n_osc_params; ++k)
                {
                    auto* p = &osc.p[k];
                    if (p->ctrltype == ct_none) continue;
                    if (p->is_discrete_selection())
                    {
                        combos.push_back ([&osc, k] { return &osc.p[k]; });
                        keeps.push_back ([p] (int i)
                        {
                            if (p->ctrltype != ct_twist_engine) return true;
                            const auto n = juce::String (p->get_display (true, p->value_to_normalized ((float) i)));
                            return ! (n.containsIgnoreCase ("String") || n.containsIgnoreCase ("Modal"));   // pas de modélisation physique
                        });
                    }
                    else (knobs.size() < 4 ? knobs : rest).push_back ({ [&osc, k] { return &osc.p[k]; }, frName (p->get_name()) });
                }
                Parameter* lv[3] = { &s.level_o1, &s.level_o2, &s.level_o3 };
                Parameter* level = lv[o];
                rest.push_back ({ [&osc] { return &osc.octave; }, "OCTAVE" });
                rest.push_back ({ [&osc] { return &osc.pitch; }, "ACCORD" });
                rest.push_back ({ [level] { return level; }, "NIVEAU" });
                const juce::String typeName = juce::String (osc.type.get_display()).toUpperCase();
                titleA = "OSC " + juce::String (o + 1) + "   //   " + typeName;
                titleB = "OSC " + juce::String (o + 1) + "   //   HAUTEUR ET NIVEAU";
                fillScreen (screenA, combos, keeps, knobs, o == 0 ? 0 : o == 1 ? 4 : 5, 0, "SORTIE   oscilloscope");
                Parameter* mt[3] = { &s.mute_o1, &s.mute_o2, &s.mute_o3 };
                Parameter* mute = mt[o];
                fillScreen (screenB, { [mute] { return mute; }, [&osc] { return &osc.keytrack; }, [&osc] { return &osc.retrigger; } }, {}, rest, o == 0 ? 1 : o == 1 ? 3 : 0, 0, "SORTIE   oscilloscope");
                break;
            }
            case famMix:
                titleA = "MIXEUR   //   NIVEAUX";
                titleB = "MIXEUR   //   ANNEAU, FM, BRUIT";
                fillScreen (screenA, { [&s] { return &s.mute_o1; }, [&s] { return &s.mute_o2; }, [&s] { return &s.mute_o3; }, [&s] { return &s.mute_noise; } }, {},
                            { { [&s] { return &s.level_o1; }, "OSC 1" }, { [&s] { return &s.level_o2; }, "OSC 2" },
                              { [&s] { return &s.level_o3; }, "OSC 3" }, { [&s] { return &s.level_noise; }, "BRUIT" } }, 3, 0, "SORTIE   oscilloscope");
                fillScreen (screenB, { [&s] { return &s.mute_ring_12; }, [&s] { return &s.mute_ring_23; }, [&s] { return &s.fm_switch; } }, {},
                            { { [&s] { return &s.level_ring_12; }, "RING 1x2" }, { [&s] { return &s.level_ring_23; }, "RING 2x3" },
                              { [&s] { return &s.fm_depth; }, "FM" }, { [&s] { return &s.noise_colour; }, "COULEUR" } }, 4, 0, "SORTIE   oscilloscope");
                break;
            case famFilter:
            {
                setTabs ({ "FILTRE 1", "FILTRE 2" });
                const int f = tab[famFilter];
                shownFilterType = s.filterunit[f].type.val.i;
                titleA = "FILTRE " + juce::String (f + 1) + "   //   " + juce::String (s.filterunit[f].type.get_display()).toUpperCase();
                titleB = "BRANCHEMENT   //   SATURATION";
                fillScreen (screenA, { [&s, f] { return &s.filterunit[f].type; }, [&s, f] { return &s.filterunit[f].subtype; } }, {},
                            { { [&s, f] { return &s.filterunit[f].cutoff; }, "CUTOFF" }, { [&s, f] { return &s.filterunit[f].resonance; }, "RESO" },
                              { [&s, f] { return &s.filterunit[f].envmod; }, "ENV" }, { [&s, f] { return &s.filterunit[f].keytrack; }, "CLAVIER" } }, 1, 0, "SORTIE   oscilloscope");
                fillScreen (screenB, { [&s] { return &s.filterblock_configuration; }, [&s] { return &s.wsunit.type; } }, {},
                            { { [&s] { return &s.wsunit.drive; }, "DRIVE" }, { [&s] { return &s.filter_balance; }, "BALANCE" },
                              { [&s] { return &s.feedback; }, "RETOUR" } }, 2, 0, "SORTIE   oscilloscope");
                break;
            }
            case famEnv:
                for (int e = 0; e < 2; ++e)
                {
                    auto& en = s.adsr[e];
                    (e == 0 ? titleA : titleB) = e == 0 ? "ENVELOPPE   //   AMPLI (volume)" : "ENVELOPPE   //   FILTRE";
                    fillScreen (e == 0 ? screenA : screenB, { [&en] { return &en.mode; } }, {},
                                { { [&en] { return &en.a; }, "ATTAQUE" }, { [&en] { return &en.d; }, "DECAY" },
                                  { [&en] { return &en.s; }, "MAINTIEN" }, { [&en] { return &en.r; }, "RELACHE" } }, e == 0 ? 2 : 1, 1,
                                e == 0 ? "AMPLI" : "FILTRE", e);
                }
                break;
            case famLfo:
            {
                setTabs ({ "LFO 1", "LFO 2", "LFO 3", "LFO 4", "LFO 5", "LFO 6", "S-LFO 1", "S-LFO 2", "S-LFO 3", "S-LFO 4", "S-LFO 5", "S-LFO 6" });
                const int l = tab[famLfo];
                auto& lf = s.lfo[l];
                const juce::String nm = l < 6 ? "LFO " + juce::String (l + 1) : "S-LFO " + juce::String (l - 5);
                titleA = nm + "   //   " + juce::String (lf.shape.get_display()).toUpperCase();
                titleB = nm + "   //   SON ENVELOPPE";
                fillScreen (screenA, { [&lf] { return &lf.shape; }, [&lf] { return &lf.trigmode; }, [&lf] { return &lf.unipolar; } }, {},
                            { { [&lf] { return &lf.rate; }, "VITESSE" }, { [&lf] { return &lf.magnitude; }, "QUANTITE" },
                              { [&lf] { return &lf.deform; }, "FORME" }, { [&lf] { return &lf.start_phase; }, "PHASE" } }, 0, 0, "SORTIE   oscilloscope");
                fillScreen (screenB, {}, {},
                            { { [&lf] { return &lf.delay; }, "DELAI" }, { [&lf] { return &lf.attack; }, "ATTAQUE" }, { [&lf] { return &lf.hold; }, "TENUE" },
                              { [&lf] { return &lf.decay; }, "DECAY" }, { [&lf] { return &lf.sustain; }, "MAINTIEN" }, { [&lf] { return &lf.release; }, "RELACHE" } },
                            1, -1, {});
                break;
            }
            case famFx:
            {
                setTabs ({ "INSERT 1", "INSERT 2", "GLOBAL 1", "GLOBAL 2" });
                const int slot = fxSlots[tab[famFx]];
                auto& fx = proc.patch().fx[slot];
                shownFxType = fx.type.val.i;
                std::vector<ParamGetter> combosA { [&fx] { return &fx.type; } }, combosB;
                std::vector<std::function<bool (int)>> keeps { [] (int t) { return t != fxt_vocoder && t != fxt_audio_input; } };
                std::vector<KnobDef> knobsA, knobsB;
                for (int k = 0; k < n_fx_params; ++k)
                {
                    auto* p = &fx.p[k];
                    if (p->ctrltype == ct_none) continue;
                    if (p->is_discrete_selection()) (combosA.size() < 4 ? combosA : combosB).push_back ([&fx, k] { return &fx.p[k]; });
                    else (knobsA.size() < 4 ? knobsA : knobsB).push_back ({ [&fx, k] { return &fx.p[k]; }, frName (p->get_name()) });
                }
                const char* names[4] = { "INSERT 1", "INSERT 2", "GLOBAL 1", "GLOBAL 2" };
                titleA = juce::String (names[tab[famFx]]) + "   //   " + juce::String (fx.type.get_display()).toUpperCase();
                titleB = juce::String (names[tab[famFx]]) + "   //   SUITE DES REGLAGES";
                fillScreen (screenA, combosA, keeps, knobsA, 5, 0, "SORTIE   oscilloscope");
                fillScreen (screenB, combosB, {}, knobsB, 0, knobsB.empty() && combosB.empty() ? 0 : -1, "SORTIE   oscilloscope");
                break;
            }
            case famPlay:
                titleA = "JEU   //   POLYPHONIE ET GLISSE";
                titleB = "JEU   //   SORTIE DE LA SCENE";
                fillScreen (screenA, { [&s] { return &s.polymode; } }, {},
                            { { [&s] { return &s.portamento; }, "GLIDE" }, { [&s] { return &s.pbrange_up; }, "BEND" },
                              { [&s] { return &s.drift; }, "DERIVE" }, { [&s] { return &s.vca_velsense; }, "VELOCITE" } }, 3, 0, "SORTIE   oscilloscope");
                fillScreen (screenB, {}, {},
                            { { [&s] { return &s.pan; }, "PAN" }, { [&s] { return &s.width; }, "LARGEUR" },
                              { [&s] { return &s.pitch; }, "HAUTEUR" }, { [&s] { return &s.volume; }, "NIVEAU" } }, 4, 0, "SORTIE   oscilloscope");
                break;
            case famSources:
            {
                titleWide = "SOURCES DE MODULATION   //   glisser sur un potard = brancher   -   clic = armer, puis glisser un potard = quantite";
                int i = 0;
                for (auto& sdef : sources())
                {
                    auto* pl = new SourcePill (*this, sdef);
                    pageComps.add (pl);
                    addAndMakeVisible (pl);
                    pl->setBounds (198 + (i % 7) * 114, 98 + (i / 7) * 52, 108, 44);
                    ++i;
                }
                // quelques potards pour brancher sans changer de page
                auto& f0 = s.filterunit[0];
                std::vector<KnobDef> quick { { [&f0] { return &f0.cutoff; }, "CUTOFF 1" }, { [&f0] { return &f0.resonance; }, "RESO 1" },
                                             { [&s] { return &s.wsunit.drive; }, "DRIVE" }, { [&s] { return &s.osc[0].pitch; }, "ACCORD 1" },
                                             { [&s] { return &s.level_noise; }, "BRUIT" }, { [&s] { return &s.pan; }, "PAN" },
                                             { [&s] { return &s.width; }, "LARGEUR" }, { [&s] { return &s.level_o1; }, "OSC 1" } };
                for (size_t q = 0; q < quick.size(); ++q)
                {
                    auto* k = new Knob (*this, quick[q].get, quick[q].label, Pal::role ((int) q % 6));
                    pageComps.add (k);
                    addAndMakeVisible (k);
                    k->setBounds (198 + (int) q * 100, 318, 96, 120);
                    pageKnobs.push_back (k);
                }
                break;
            }
            case famBank:
            case famMine:
            {
                titleWide = family == famBank ? "BANQUE   //   clic = charger   -   fleches haut / bas = ecouter le son suivant"
                                              : "MES PRESETS   //   SAVE (en haut) pour enregistrer le son actuel";
                browser = new Browser (*this);
                pageComps.add (browser);
                addAndMakeVisible (browser);
                browser->setBounds (wide.reduced (12).withTrimmedTop (24));
                browser->setCategory (family == famMine ? "MES PRESETS" : browser->catFilter);
                if (family == famMine)
                {
                    auto* b = new juce::TextButton ("OUVRIR LE DOSSIER");
                    pageComps.add (b);
                    addAndMakeVisible (b);
                    b->setBounds (wide.getRight() - 170, wide.getY() + 4, 156, 20);
                    b->onClick = [] { auto d = MS2Processor::getPresetDirectory(); d.createDirectory(); d.startAsProcess(); };
                }
                browser->list.grabKeyboardFocus();
                break;
            }
            default: break;
        }
        juce::ignoreUnused (role);
        repaint();
    }

    //==========================================================================
    void refreshAll()
    {
        auto& s = sc();
        bool rebuild = proc.uiRevision.load() != builtRev && family != famBank && family != famMine;
        if (family == famOsc && s.osc[tab[famOsc]].type.val.i != shownOscType) rebuild = true;
        if (family == famFx && proc.patch().fx[fxSlots[tab[famFx]]].type.val.i != shownFxType) rebuild = true;
        if (family == famFilter && s.filterunit[tab[famFilter]].type.val.i != shownFilterType) rebuild = true;
        if (rebuild) rebuildPage();
        if ((family == famBank || family == famMine) && proc.uiRevision.load() != builtRev && browser != nullptr)
        {
            builtRev = proc.uiRevision.load();
            browser->selectCurrent();
        }

        for (auto* k : pageKnobs) k->refresh();
        for (auto* c : pageCombos) c->refresh();
        for (auto* k : fixedKnobs) k->refresh();
        for (auto* m : macroKnobs) m->refresh();
        for (auto* sc2 : screens) sc2->tick();
        headScope->tick();

        // nom du preset dans la liste d'en-tête
        if (proc.getFactoryIndex() != lastPresetIdx || proc.getPresetDisplayName() != lastPresetName)
        {
            lastPresetIdx = proc.getFactoryIndex();
            lastPresetName = proc.getPresetDisplayName();
            if (lastPresetIdx >= 0) presetBox.setSelectedId (1 + lastPresetIdx, juce::dontSendNotification);
            else presetBox.setText (lastPresetName, juce::dontSendNotification);
        }

        // séquenceur
        const bool on = proc.seq.on.load();
        seqOnBtn.setButtonText (on ? "SEQUENCEUR ON" : "SEQUENCEUR OFF");
        seqOnBtn.setToggleState (on, juce::dontSendNotification);
        recBtn.setToggleState (proc.seq.rec.load(), juce::dontSendNotification);
        barsBox.setSelectedId (proc.seq.bars.load(), juce::dontSendNotification);
        rateBox.setSelectedId (proc.seq.rate.load() + 1, juce::dontSendNotification);
        if (! gateSlider.isMouseButtonDown()) gateSlider.setValue (proc.seq.gate.load() * 100.0, juce::dontSendNotification);
        if (! tempoSlider.isMouseButtonDown()) tempoSlider.setValue (proc.seq.tempo.load(), juce::dontSendNotification);
        const int pat = proc.seq.data.currentPattern();
        for (int p = 0; p < 8; ++p) patBtn[p].setToggleState (p == pat, juce::dontSendNotification);
        if (stepGrid) stepGrid->refresh();

        // vumètre
        const float pk = proc.outPeak.exchange (0.0f);
        const float nv = juce::jmax (pk, peakShown * 0.85f);
        if (std::abs (nv - peakShown) > 0.003f) { peakShown = nv; repaint (outPanel); }
    }

    void timerTick()
    {
        refreshAll();
        if (flash.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() * 0.001 > flashUntil) { flash.clear(); repaint(); }
        switch (proc.navAction.exchange (0))
        {
            case 1: stepPreset (-1); break;
            case 2: stepPreset (1); break;
            case 3: mutate (false); break;
            case 4: mutate (true); break;
            default: break;
        }
    }

    void toggleKeyboard()
    {
        keyboard->setVisible (! keyboard->isVisible());
        stepGrid->setVisible (! keyboard->isVisible());
        keysBtn.setToggleState (keyboard->isVisible(), juce::dontSendNotification);
        if (keyboard->isVisible()) keyboard->grabKeyboardFocus();
    }

    //==========================================================================
    // Presets
    //==========================================================================
    void fillPresetBox()
    {
        presetBox.clear (juce::dontSendNotification);
        for (int i = 0; i < MS2Processor::getNumFactoryPresets(); ++i)
            presetBox.addItem (MS2Processor::getFactoryPresetName (i), 1 + i);
        const auto& lib = MS2Processor::library();
        const int nf = MS2Processor::getNumFactoryPresets();
        juce::String fam;
        for (size_t i = 0; i < lib.size(); ++i)
        {
            if (lib[i].family != fam)
            {
                fam = lib[i].family;
                presetBox.addSectionHeading (fam);
            }
            presetBox.addItem (lib[i].name, 1 + nf + (int) i);
        }
        const auto mine = proc.getPresetNames();
        if (! mine.isEmpty())
        {
            presetBox.addSectionHeading ("MES PRESETS");
            for (int i = 0; i < mine.size(); ++i)
                presetBox.addItem (mine[i], 50001 + i);
        }
        lastPresetIdx = -99;
    }
    void presetBoxChanged()
    {
        const int id = presetBox.getSelectedId();
        if (id <= 0) return;
        if (id > 50000)
        {
            const auto mine = proc.getPresetNames();
            if (juce::isPositiveAndBelow (id - 50001, mine.size()) && ! proc.loadPreset (mine[id - 50001]))
                showFlash ("PRESET ILLISIBLE");
            return;
        }
        proc.loadAnyPreset (id - 1);
    }
    void stepPreset (int d)
    {
        const int n = proc.getNumAllPresets();
        const int cur = proc.getFactoryIndex();
        proc.loadAnyPreset (cur < 0 ? (d > 0 ? 0 : n - 1) : (cur + d + n) % n);
    }
    void mutate (bool strong)
    {
        proc.mutate (strong ? 0.5f : 0.15f);
        showFlash (strong ? "VARIATION FORTE" : "VARIATION DOUCE");
    }
    void showFlash (const juce::String& s)
    {
        flash = s;
        flashUntil = juce::Time::getMillisecondCounterHiRes() * 0.001 + 2.0;
        repaint();
    }
    void saveDialog()
    {
        auto* w = new juce::AlertWindow ("Enregistrer le son", "Nom du preset :", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", proc.getPresetDisplayName().upToFirstOccurrenceOf (" *", false, false));
        w->addButton ("ENREGISTRER", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("ANNULER", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<Content> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
        {
            if (safe != nullptr && r == 1)
            {
                safe->showFlash (safe->proc.savePreset (w->getTextEditorContents ("name")) ? "PRESET ENREGISTRE" : "ENREGISTREMENT IMPOSSIBLE");
                safe->fillPresetBox();
                if (safe->browser != nullptr) safe->browser->rebuild();
            }
        }), true);
    }

    //==========================================================================
    void drawLogo (juce::Graphics& g)
    {
        const float cx = 32.0f, cy = 27.0f, rad = 19.0f;
        juce::Path hex;
        for (int k = 0; k < 6; ++k)
        {
            const float a = juce::MathConstants<float>::pi / 6.0f + (float) k * juce::MathConstants<float>::pi / 3.0f;
            const float x = cx + std::cos (a) * rad, y = cy + std::sin (a) * rad;
            if (k == 0) hex.startNewSubPath (x, y); else hex.lineTo (x, y);
        }
        hex.closeSubPath();
        g.setColour (Pal::cyan.withAlpha (0.12f));
        g.fillPath (hex);
        g.setColour (Pal::cyan.withAlpha (0.3f));
        g.strokePath (hex, juce::PathStrokeType (4.0f));
        g.setColour (Pal::cyan);
        g.strokePath (hex, juce::PathStrokeType (1.6f));
        juce::Path chev;
        chev.startNewSubPath (cx - rad * 0.32f, cy - rad * 0.38f);
        chev.lineTo (cx + rad * 0.28f, cy);
        chev.lineTo (cx - rad * 0.32f, cy + rad * 0.38f);
        g.setColour (Pal::cyan.brighter (0.4f));
        g.strokePath (chev, juce::PathStrokeType (2.2f));
        g.setColour (Pal::text);
        g.setFont (Pal::mono (20.0f, true));
        g.drawText ("MODULE-SXT", 60, 6, 150, 26, juce::Justification::centredLeft, false);
        g.setColour (Pal::dim);
        g.setFont (Pal::mono (8.5f));
        g.drawText (juce::String ("ANKS LABS  ") + MS2_VERSION_TEXT, 60, 30, 150, 14, juce::Justification::centredLeft, false);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Pal::bg);
        g.setColour (Pal::grid.withAlpha (0.16f));
        for (int x = 0; x < getWidth(); x += 24) g.drawVerticalLine (x, 0.0f, (float) getHeight());
        for (int y = 0; y < getHeight(); y += 24) g.drawHorizontalLine (y, 0.0f, (float) getWidth());

        g.setColour (Pal::panel);
        g.fillRect (0, 0, getWidth(), 54);
        g.setColour (Pal::cyan.withAlpha (0.5f));
        g.fillRect (0, 54, getWidth(), 2);
        drawLogo (g);

        drawPanel (g, famPanel, "FAMILLES", Pal::cyan);
        const auto col = Pal::role (familyRoles[family]);
        if (titleWide.isNotEmpty())
            drawPanel (g, wide, titleWide, col);
        else
        {
            drawPanel (g, screenA, titleA, col);
            drawPanel (g, screenB, titleB, Pal::role ((familyRoles[family] + 1) % 6));
        }
        drawPanel (g, macroPanel, "MACROS", Pal::violet, "sources : MACRO 1..6");
        drawPanel (g, outPanel, "SORTIE", Pal::cyan);
        drawPanel (g, seqPanel, "SEQUENCEUR", Pal::teal, proc.seq.on.load() ? "EN LECTURE" : "");

        // vumètre de sortie
        {
            const int segs = 16;
            const float db = juce::Decibels::gainToDecibels (peakShown, -60.0f);
            const float lvl = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
            for (int i = 0; i < segs; ++i)
            {
                const bool lit = (float) i / segs < lvl;
                const auto c = i >= segs - 2 ? juce::Colours::red.withAlpha (0.9f) : i >= segs - 5 ? Pal::violet : Pal::cyan;
                g.setColour (lit ? c : Pal::line.withAlpha (0.6f));
                g.fillRect (1204, 452 - i * 9, 52, 7);
            }
        }
        // libellés du séquenceur
        g.setColour (Pal::dim);
        g.setFont (Pal::mono (10.0f, true));
        g.drawText ("GATE", 18, 600, 46, 22, juce::Justification::centredLeft);
        g.drawText ("TEMPO", 18, 626, 46, 22, juce::Justification::centredLeft);
        g.setColour (Pal::text);
        g.setFont (Pal::mono (10.0f));
        g.drawText (juce::String (juce::roundToInt (proc.seq.gate.load() * 100)) + "%", 136, 600, 40, 22, juce::Justification::centredRight);
        g.drawText (juce::String (juce::roundToInt (proc.seq.tempo.load())), 136, 626, 40, 22, juce::Justification::centredRight);
        g.setColour (Pal::dim);
        g.drawText ("MOTIF", 770, 490, 46, 20, juce::Justification::centredRight);
        g.drawText ("voie MOD -> source SEQ MOD", 184, 490, 300, 20, juce::Justification::centredLeft);

        if (flash.isNotEmpty())
        {
            g.setColour (Pal::cyan);
            g.setFont (Pal::mono (11.0f, true));
            g.drawText (flash, 244, 41, 266, 13, juce::Justification::centred);
        }
    }
};

constexpr int MS2Editor::Content::fxSlots[4];

//==============================================================================
MS2Editor::MS2Editor (MS2Processor& p) : juce::AudioProcessorEditor (p), proc (p)
{
    Pal::update (0.52f);
    laf.refreshColours();
    setLookAndFeel (&laf);
    content = std::make_unique<Content> (p);
    addAndMakeVisible (*content);
    content->setBounds (0, 0, baseW, baseH);

    // taille de départ : la fenêtre tient dans l'écran (barre de titre et barre des tâches comprises)
    float s = 1.0f;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = d->userArea;
        s = juce::jmin (1.0f, (float) (area.getWidth() - 40) / (float) baseW, (float) (area.getHeight() - 90) / (float) baseH);
        s = juce::jmax (0.5f, s);
    }
    setResizable (true, true);
    setResizeLimits (baseW / 2, baseH / 2, baseW * 2, baseH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / (double) baseH);
    setScale (s);
    startTimerHz (30);
}

MS2Editor::~MS2Editor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void MS2Editor::setScale (float s)
{
    setSize (juce::roundToInt (baseW * s), juce::roundToInt (baseH * s));
}

void MS2Editor::showPageForSnapshot (int family)
{
    content->setFamily (family);
    content->refreshAll();
}

void MS2Editor::paint (juce::Graphics& g) { g.fillAll (Pal::bg); }
void MS2Editor::resized()
{
    if (content == nullptr) return;
    const float s = juce::jmin ((float) getWidth() / (float) baseW, (float) getHeight() / (float) baseH);
    content->setTransform (juce::AffineTransform::scale (s));
}
void MS2Editor::timerCallback() { content->timerTick(); }
