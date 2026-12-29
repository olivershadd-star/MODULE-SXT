/*
 * MODULE-SXT (ANKS Labs) : l'interface qui pilote le moteur Surge, sur le modèle des machines ANKS Labs.
 * GPL-3.0-or-later.
 */
#include "MS2Editor.h"
#include "MS2DrawEditor.h"
#include "JucePainter.h"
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
        { ms_ctrl5, "MACRO 5", 4 }, { ms_ctrl6, "MACRO 6", 4 }, { ms_ctrl7, "MACRO 7", 4 }, { ms_ctrl8, "MACRO 8", 4 } };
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
// KINETAKT (repris de MODULAR) : la vue complète du séquenceur, dans MODULE-SXT
//==============================================================================
class SxtKinetaktHost final : public trig::Host
{
public:
    int popup (const std::vector<trig::MenuItem>& items) override
    {
        juce::PopupMenu menu;
        for (size_t i = 0; i < items.size(); ++i)
        {
            const auto& item = items[i];
            if (item.separator) menu.addSeparator();
            else menu.addItem (int (i + 1), juce::String::fromUTF8 (item.label.c_str()), item.enabled, item.checked);
        }
        return menu.show() - 1;
    }
    std::string openPath (const std::string& title, const std::string& kind) override
    {
        juce::FileChooser chooser (juce::String::fromUTF8 (title.c_str()), folder(), kind == "wav" ? "*.wav;*.aif;*.aiff;*.flac" : "*.modular;*.anks;*.trig;*");
        return chooser.browseForFileToOpen() ? chooser.getResult().getFullPathName().toStdString() : "";
    }
    std::string savePath (const std::string& title, const std::string&, const std::string& name) override
    {
        folder().createDirectory();
        juce::FileChooser chooser (juce::String::fromUTF8 (title.c_str()), folder().getChildFile (juce::String::fromUTF8 (name.c_str())), "*.modular");
        return chooser.browseForFileToSave (true) ? chooser.getResult().getFullPathName().toStdString() : "";
    }
    bool confirm (const std::string& text) override
    {
        return juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "MODULE-SXT", juce::String::fromUTF8 (text.c_str()));
    }
    void setTitle (const std::string&) override {}
    std::vector<std::string> audioOutputs() override { return { "Sortie de MODULE-SXT" }; }
    int audioOutput() override { return 0; }
    void selectAudioOutput (int) override {}
    std::vector<std::string> midiInputs() override { return { "Entree MIDI de MODULE-SXT" }; }
    int midiInput() override { return 0; }
    void selectMidiInput (int) override {}
    std::vector<std::string> midiOutputs() override { return {}; }
    int midiOutput() override { return -1; }
    void selectMidiOutput (int) override {}
    void stopAudio() override {}
    void startAudio() override {}
    void quit() override {}
    bool isPlugin() const override { return false; }   // MODULE-SXT a son propre PLAY / tempo
    static juce::File folder() { return MS2Processor::getBounceDirectory().getParentDirectory().getChildFile ("Kinetakt"); }
};

class SxtKinetaktView final : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    std::function<void()> onBack;
    explicit SxtKinetaktView (MS2Processor& p)
        : processor (p), ui (p.kinetakt, host, SxtKinetaktHost::folder().getFullPathName().toStdString())
    {
        setComponentID ("kinetakt_view");
        setWantsKeyboardFocus (true);
        ui.selectedTrack = 15;
        p.kinetakt.selectTrack (15);
        addAndMakeVisible (back);
        back.onClick = [this] { if (onBack) onBack(); };
        addAndMakeVisible (sync);
        sync.setTooltip ("Boucle choisie : la caler au tempo (sinon elle garde sa vitesse d'origine)");
        sync.onClick = [this]
        {
            if (ui.selectedTrack >= 8) return;
            auto edit = processor.kinetakt.modularProject().edits[(size_t) ui.selectedTrack];
            edit.loopSync = sync.getToggleState();
            processor.kinetakt.setEdit (ui.selectedTrack, edit);
        };
        startTimerHz (30);
    }
    void selectTrack (int t) { ui.selectedTrack = t; processor.kinetakt.selectTrack (t); repaint(); }
    int selectedTrack() const { return ui.selectedTrack; }
    void resized() override
    {
        sync.setBounds (getWidth() - 300, 4, 160, 22);
        back.setBounds (getWidth() - 132, 4, 124, 22);
        scale = std::min (getWidth() / 1600.0f, (getHeight() - 30) / 900.0f);
        drawing = { float (getWidth()) * 0.5f - 800 * scale, 30.0f, 1600 * scale, 900 * scale };
    }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff111114));
        g.setColour (juce::Colour (0xffded6c7));
        g.setFont (Pal::mono (12.0f, true));
        g.drawText ("KINETAKT  //  PISTES 1-8 = BOUCLES   PISTE 16 = SYNTHE   //  SONG = ARRANGEMENT", 10, 4, getWidth() - 320, 22, juce::Justification::centredLeft);
        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::scale (scale).translated (drawing.getX(), drawing.getY()));
        JucePainter painter (g);
        ui.paint (painter);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        const auto p = local (e.position);
        ui.mouseDown (p.x, p.y, e.mods.isRightButtonDown() ? 1 : 0, modifiers (e.mods));
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override { mouseMove (e); }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto p = local (e.position);
        ui.mouseMove (p.x, p.y, modifiers (e.mods));
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const auto p = local (e.position);
        ui.mouseUp (p.x, p.y, e.mods.isRightButtonDown() ? 1 : 0);
        repaint();
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& d) override
    {
        const auto p = local (e.position);
        ui.wheel (p.x, p.y, d.deltaY > 0 ? 1 : -1, modifiers (e.mods));
        repaint();
    }
    bool isInterestedInFileDrag (const juce::StringArray& f) override
    {
        return f.size() == 1 && (f[0].endsWithIgnoreCase (".wav") || f[0].endsWithIgnoreCase (".aif") || f[0].endsWithIgnoreCase (".aiff") || f[0].endsWithIgnoreCase (".flac"));
    }
    void filesDropped (const juce::StringArray& f, int x, int y) override
    {
        if (! isInterestedInFileDrag (f)) return;
        const auto p = local ({ float (x), float (y) });
        ui.dropFile (p.x, p.y, f[0].toStdString());
        repaint();
    }
    bool keyPressed (const juce::KeyPress& key) override
    {
        int code = key.getKeyCode();
        if (code == juce::KeyPress::leftKey) code = trig::KeyLeft;
        if (code == juce::KeyPress::rightKey) code = trig::KeyRight;
        if (code == juce::KeyPress::upKey) code = trig::KeyUp;
        if (code == juce::KeyPress::downKey) code = trig::KeyDown;
        if (code == juce::KeyPress::deleteKey) code = trig::KeyDelete;
        ui.key (code, true, modifiers (key.getModifiers()));
        ui.key (code, false, modifiers (key.getModifiers()));
        repaint();
        return true;
    }
    // appelé même quand la vue est cachée : contrôleurs MIDI, LIVE REC
    void service()
    {
        unsigned controller = 0;
        while (processor.sequenceController (controller)) ui.midiIn (controller);
        if (processor.kinetaktRecordChanged.exchange (false)) ui.liveRecorded.store (true);
    }
    bool tickForTest() { return ui.tick(); }

private:
    MS2Processor& processor;
    SxtKinetaktHost host;
    trig::TrigUI ui;
    juce::TextButton back { "RETOUR SYNTHE" };
    juce::ToggleButton sync { "Boucle au tempo" };
    juce::Rectangle<float> drawing;
    float scale = 1;
    static int modifiers (const juce::ModifierKeys& m) { return (m.isShiftDown() ? trig::ModShift : 0) | (m.isCtrlDown() ? trig::ModControl : 0); }
    juce::Point<int> local (juce::Point<float> p) const { return { int ((p.x - drawing.getX()) / scale), int ((p.y - drawing.getY()) / scale) }; }
    void timerCallback() override
    {
        service();
        if (! isShowing()) return;
        processor.kinetaktSummaryPage.store (ui.stepPage);
        processor.kinetaktLiveTrack.store (ui.selectedTrack);
        processor.kinetaktPadMode.store (ui.livePads.load());
        processor.kinetaktLiveRecord.store (ui.liveRecord.load());
        sync.setEnabled (ui.selectedTrack < 8);
        if (ui.selectedTrack < 8)
            sync.setToggleState (processor.kinetakt.modularProject().edits[(size_t) ui.selectedTrack].loopSync, juce::dontSendNotification);
        if (ui.tick()) repaint();
    }
};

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
    // Réglette plate : une barre qui se remplit, le texte au milieu
    //==========================================================================
    struct BarSlider : public juce::Slider
    {
        BarSlider()
        {
            setSliderStyle (juce::Slider::LinearHorizontal);
            setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            setMouseDragSensitivity (300);
        }
        juce::Colour accent = Pal::teal;
        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat();
            g.setColour (Pal::bg);
            g.fillRect (r);
            const float p = (float) valueToProportionOfLength (getValue());
            g.setColour (accent.withAlpha (isEnabled() ? 0.32f : 0.1f));
            g.fillRect (r.withWidth (r.getWidth() * p));
            g.setColour (accent.withAlpha (isEnabled() ? 1.0f : 0.3f));
            g.fillRect (r.getX() + juce::jmax (0.0f, r.getWidth() * p - 2.0f), r.getY(), 2.0f, r.getHeight());
            g.setColour (Pal::line);
            g.drawRect (r, 1.0f);
            g.setColour (isEnabled() ? Pal::text : Pal::dim);
            g.setFont (Pal::mono (10.5f, true));
            g.drawFittedText (getTextFromValue (getValue()), getLocalBounds().reduced (4, 0), juce::Justification::centred, 1, 0.7f);
        }
    };

    //==========================================================================
    // Une piste d'accompagnement : nom (clic = charger un WAV), longueur, M, S, niveau, X
    //==========================================================================
    struct TrackRow : public juce::Component
    {
        TrackRow (Content& c, int i) : owner (c), index (i)
        {
            addAndMakeVisible (name);
            name.onClick = [this] { nameClicked(); };
            addAndMakeVisible (bars);
            for (int b : { 1, 2, 4, 8, 16 }) bars.addItem (juce::String (b) + " m", b);
            bars.onChange = [this]
            {
                const juce::ScopedLock sl (owner.proc.engineLock);
                track().bars = juce::jmax (1, bars.getSelectedId());
            };
            for (auto* b : { &mute, &solo })
            {
                addAndMakeVisible (*b);
                b->setClickingTogglesState (true);
            }
            mute.onClick = [this] { track().mute = mute.getToggleState(); };
            solo.onClick = [this] { track().solo = solo.getToggleState(); };
            addAndMakeVisible (clear);
            clear.onClick = [this] { owner.proc.clearTrack (index); };
            addAndMakeVisible (level);
            level.setRange (0.0, 1.0);
            level.accent = Pal::role (i % 6);
            level.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (juce::Decibels::gainToDecibels ((float) (v / 0.8) * (float) (v / 0.8), -60.0f))) + " dB"; };
            level.setDoubleClickReturnValue (true, 0.8);
            level.onValueChange = [this] { track().level = (float) level.getValue(); };
        }
        LoopTrack& track() { return owner.proc.loops.tracks[(size_t) index]; }
        void resized() override
        {
            int x = 20;
            name.setBounds (x, 3, 112, getHeight() - 6); x += 114;
            bars.setBounds (x, 3, 52, getHeight() - 6); x += 54;
            mute.setBounds (x, 3, 22, getHeight() - 6); x += 23;
            solo.setBounds (x, 3, 22, getHeight() - 6); x += 24;
            level.setBounds (x, 3, getWidth() - x - 22, getHeight() - 6);
            clear.setBounds (getWidth() - 20, 3, 20, getHeight() - 6);
        }
        void refresh()
        {
            auto& t = track();
            const bool has = t.has();
            const bool reserved = owner.proc.loops.bTarget.load() == index;
            name.setButtonText (reserved ? "BOUNCE..." : has ? t.name : "vide - charger");
            name.setColour (juce::TextButton::textColourOffId, has ? Pal::text : Pal::dim);
            bars.setSelectedId (t.bars, juce::dontSendNotification);
            mute.setToggleState (t.mute, juce::dontSendNotification);
            solo.setToggleState (t.solo, juce::dontSendNotification);
            if (! level.isMouseButtonDown()) level.setValue (t.level, juce::dontSendNotification);
            for (auto* c : std::initializer_list<juce::Component*> { &bars, &mute, &solo, &level, &clear }) c->setEnabled (has);
            repaint();
        }
        void paint (juce::Graphics& g) override
        {
            auto& t = track();
            const bool playing = t.has() && owner.proc.seq.on.load() && ! t.mute;
            g.setColour (Pal::role (index % 6).withAlpha (t.has() ? 1.0f : 0.35f));
            g.setFont (Pal::mono (11.0f, true));
            g.drawText (juce::String (index + 1), 0, 0, 12, getHeight(), juce::Justification::centred);
            if (playing) g.fillEllipse (12.0f, getHeight() * 0.5f - 2.5f, 5.0f, 5.0f);
        }
        void nameClicked()
        {
            auto& t = track();
            if (! t.has()) { owner.chooseTrackFile (index); return; }
            juce::PopupMenu m;
            m.addSectionHeader (t.name);
            m.addItem (1, "Charger un autre WAV...");
            m.addItem (2, "Montrer le fichier");
            m.addItem (3, "Vider la piste");
            juce::Component::SafePointer<TrackRow> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&name), [safe] (int r)
            {
                if (safe == nullptr) return;
                if (r == 1) safe->owner.chooseTrackFile (safe->index);
                if (r == 2 && safe->track().file.existsAsFile()) safe->track().file.revealToUser();
                if (r == 3) safe->owner.proc.clearTrack (safe->index);
            });
        }
        Content& owner;
        int index;
        juce::TextButton name, mute { "M" }, solo { "S" }, clear { "X" };
        juce::ComboBox bars;
        BarSlider level;
    };

    //==========================================================================
    // MACROS (repris de MODULAR) : réglages d'une macro (le bouton « ... »)
    //==========================================================================
    struct MacroSettings : public juce::Component
    {
        MacroSettings (Content& c, int i) : owner (c), index (i)
        {
            auto m = owner.proc.macroInfo (i).settings;
            mode.addItemList ({ "Manuel / geste en boucle", "LFO", "Dessin" }, 1);
            mode.setSelectedId (m.mode + 1, juce::dontSendNotification);
            shape.addItemList ({ "Sinus", "Triangle", "Dent de scie", "Carre" }, 1);
            shape.setSelectedId (m.shape + 1, juce::dontSendNotification);
            sync.setButtonText ("LFO cale sur le tempo");
            sync.setToggleState (m.sync, juce::dontSendNotification);
            for (auto* cb : { &mode, &shape }) { addAndMakeVisible (*cb); cb->onChange = [this] { save(); }; }
            addAndMakeVisible (sync);
            sync.onClick = [this] { save(); };
            const char* names[] = { "Mode", "Forme du LFO", "Minimum", "Maximum", "Amplitude du LFO", "Cycle du LFO (mesures)", "LFO libre (Hz)" };
            for (int n = 0; n < 7; ++n)
            {
                addAndMakeVisible (labels[(size_t) n]);
                labels[(size_t) n].setText (names[n], juce::dontSendNotification);
                labels[(size_t) n].setFont (Pal::mono (11.0f));
            }
            const double values[] = { m.low, m.high, m.depth, m.cycles, m.hz };
            for (int n = 0; n < 5; ++n)
            {
                auto& s = bars[(size_t) n];
                s.setRange (n == 3 ? 0.0625 : n == 4 ? 0.01 : 0.0, n == 3 ? 16.0 : n == 4 ? 20.0 : 1.0, n == 3 ? 0.0625 : n < 3 ? 0.001 : 0.01);
                s.setValue (values[n], juce::dontSendNotification);
                s.accent = n < 2 ? Pal::violet : Pal::cyan;
                s.textFromValueFunction = [n] (double v)
                {
                    if (n < 3) return juce::String (juce::roundToInt (v * 100.0)) + " %";
                    if (n == 3) return juce::String (v, v < 1.0 ? 3 : 2) + " mes";
                    return juce::String (v, 2) + " Hz";
                };
                s.onValueChange = [this] { save(); };
                addAndMakeVisible (s);
            }
            setSize (380, 296);
        }
        void save()
        {
            auto m = owner.proc.macroInfo (index).settings;
            m.mode = mode.getSelectedId() - 1;
            m.shape = shape.getSelectedId() - 1;
            m.sync = sync.getToggleState();
            m.low = bars[0].getValue();
            m.high = bars[1].getValue();
            m.depth = bars[2].getValue();
            m.cycles = bars[3].getValue();
            m.hz = bars[4].getValue();
            owner.proc.setMacro (index, m);
        }
        void resized() override
        {
            labels[0].setBounds (10, 10, 150, 24); mode.setBounds (164, 10, 206, 24);
            labels[1].setBounds (10, 42, 150, 24); shape.setBounds (164, 42, 206, 24);
            sync.setBounds (10, 74, 360, 24);
            for (int n = 0; n < 5; ++n)
            {
                labels[(size_t) n + 2].setBounds (10, 108 + n * 36, 150, 26);
                bars[(size_t) n].setBounds (164, 108 + n * 36, 206, 26);
            }
        }
        void paint (juce::Graphics& g) override { g.fillAll (Pal::panel); }
        Content& owner;
        int index;
        juce::ComboBox mode, shape;
        juce::ToggleButton sync;
        std::array<juce::Label, 7> labels;
        std::array<BarSlider, 5> bars;
    };

    //==========================================================================
    // Une carte de macro : potard (position manuelle), ASSIGNER, REC, EFFACER, MIDI, dessin, réglages
    //==========================================================================
    struct MacroCard : public juce::Component, public juce::SettableTooltipClient
    {
        MacroCard (Content& c, int i) : owner (c), index (i)
        {
            for (auto* b : { &assign, &rec, &clear, &learn, &draw, &details })
                addAndMakeVisible (*b);
            assign.setTooltip ("Armer la macro, puis tourner les potards du synthe : chaque potard tourne = quantite de modulation");
            assign.onClick = [this]
            {
                const int ms = ms_ctrl1 + index;
                owner.armed = owner.armed == ms ? -1 : ms;
                owner.repaint();
            };
            rec.setTooltip ("Enregistrer un geste : au prochain passage, ce que tu fais au potard pendant 1 mesure tourne en boucle");
            rec.onClick = [this] { owner.proc.recordMacro (index); };
            clear.setTooltip ("Effacer le geste / revenir au manuel");
            clear.onClick = [this] { owner.proc.clearMacro (index); };
            learn.setTooltip ("Clic : apprendre un CC (tourne un bouton de ton controleur). Maj+clic : oublier le CC");
            learn.onClick = [this]
            {
                if (juce::ModifierKeys::getCurrentModifiers().isShiftDown())
                {
                    auto m = owner.proc.macroInfo (index).settings;
                    m.cc = -1;
                    owner.proc.setMacro (index, m);
                }
                else owner.proc.learnMacro (index);
            };
            draw.setButtonText (juce::CharPointer_UTF8 ("\xe2\x9c\x8e"));
            draw.setTooltip ("Dessiner la macro (escaliers, courbes, points)");
            draw.onClick = [this] { owner.openDrawing (index); };
            details.setTooltip ("Mode (manuel, LFO, dessin), Min / Max, vitesse du LFO");
            details.onClick = [this]
            {
                auto box = std::make_unique<MacroSettings> (owner, index);
                juce::CallOutBox::launchAsynchronously (std::move (box), owner.getLocalArea (&details, details.getLocalBounds()), &owner);
            };
        }
        juce::Rectangle<float> knobArea() const { return { 2.0f, 16.0f, 54.0f, 48.0f }; }
        void resized() override
        {
            const int x = 58, w = getWidth() - x - 3, h2 = (w - 2) / 2;
            draw.setBounds (getWidth() - 49, 1, 22, 14);
            details.setBounds (getWidth() - 25, 1, 22, 14);
            assign.setBounds (x, 17, w, 15);
            rec.setBounds (x, 34, h2, 15);
            clear.setBounds (x + h2 + 2, 34, w - h2 - 2, 15);
            learn.setBounds (x, 51, h2, 15);
        }
        void refresh (bool slow)
        {
            const auto info = owner.proc.macroInfo (index);
            const auto& m = info.settings;
            assign.setToggleState (owner.armed == ms_ctrl1 + index, juce::dontSendNotification);
            assign.setButtonText (owner.armed == ms_ctrl1 + index ? "ARMEE" : "ASSIGNER");
            rec.setToggleState (m.record || m.recording, juce::dontSendNotification);
            learn.setToggleState (owner.proc.learningMacro() == index, juce::dontSendNotification);
            learn.setButtonText (owner.proc.learningMacro() == index ? "CC ?" : m.cc >= 0 ? "CC " + juce::String (m.cc) : "MIDI");
            draw.setToggleState (m.mode == 2, juce::dontSendNotification);
            if (slow)
            {
                name = owner.proc.macroName (index);
                targets = owner.proc.macroTargetsText (index);
                setTooltip (targets);
            }
            const auto st = m.mode == 2 ? juce::String ("DESSIN") : m.mode == 1 ? juce::String ("LFO") : m.recording ? juce::String ("REC")
                          : m.hasCurve ? juce::String ("BOUCLE") : juce::String ("MANUEL");
            if (std::abs (info.manual - shownManual) > 0.002f || std::abs (info.output - shownOut) > 0.002f || st != status || slow)
            {
                shownManual = info.manual; shownOut = info.output; status = st;
                repaint();
            }
        }
        void paint (juce::Graphics& g) override
        {
            const auto info = owner.proc.macroInfo (index);
            const bool armedHere = owner.armed == ms_ctrl1 + index;
            const auto col = Pal::violet;
            g.setColour (armedHere ? col.withAlpha (0.18f) : Pal::panelHi.withAlpha (0.6f));
            g.fillRect (getLocalBounds());
            g.setColour (armedHere ? col : Pal::line);
            g.drawRect (getLocalBounds());
            g.setColour (Pal::text);
            g.setFont (Pal::mono (10.0f, true));
            g.drawFittedText (juce::String (index + 1) + "  " + name, 4, 1, getWidth() - 56, 14, juce::Justification::centredLeft, 1, 0.7f);

            // potard : arc = position manuelle, point = sortie réelle (geste, LFO, dessin)
            const auto k = knobArea();
            const float d = juce::jmin (k.getWidth(), k.getHeight() - 10.0f);
            const auto kc = juce::Point<float> (k.getCentreX(), k.getY() + d * 0.5f + 1.0f);
            const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
            const float av = a0 + (a1 - a0) * info.manual, ao = a0 + (a1 - a0) * info.output;
            juce::Path bg; bg.addCentredArc (kc.x, kc.y, d * 0.42f, d * 0.42f, 0.0f, a0, a1, true);
            g.setColour (Pal::line);
            g.strokePath (bg, juce::PathStrokeType (2.5f));
            juce::Path arc; arc.addCentredArc (kc.x, kc.y, d * 0.42f, d * 0.42f, 0.0f, a0, av, true);
            g.setColour (col);
            g.strokePath (arc, juce::PathStrokeType (2.5f));
            g.setColour (Pal::panel);
            g.fillEllipse (juce::Rectangle<float> (d * 0.56f, d * 0.56f).withCentre (kc));
            g.setColour (Pal::text);
            g.drawLine (kc.x, kc.y, kc.x + std::cos (av - juce::MathConstants<float>::halfPi) * d * 0.26f,
                        kc.y + std::sin (av - juce::MathConstants<float>::halfPi) * d * 0.26f, 1.8f);
            g.setColour (Pal::cyan);
            g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ kc.x + std::cos (ao - juce::MathConstants<float>::halfPi) * d * 0.42f,
                                                                               kc.y + std::sin (ao - juce::MathConstants<float>::halfPi) * d * 0.42f }));
            g.setColour (Pal::dim);
            g.setFont (Pal::mono (9.0f));
            g.drawText (juce::String (juce::roundToInt (info.output * 100.0f)) + "%", (int) k.getX(), (int) k.getBottom() - 10, (int) k.getWidth(), 10, juce::Justification::centred);

            // aperçu de la courbe (geste, dessin) et état
            const auto& m = info.settings;
            auto pr = juce::Rectangle<float> ((float) learn.getRight() + 2.0f, 51.0f, (float) getWidth() - learn.getRight() - 5.0f, 15.0f);
            g.setColour (Pal::bg);
            g.fillRect (pr);
            juce::Path curve;
            for (int n = 0; n < 32; ++n)
            {
                const float v = m.mode == 2 ? (float) m.drawing.at (n / 31.0) : m.hasCurve ? m.curve[(size_t) (n * 16)] : info.output;
                const float x = pr.getX() + n * pr.getWidth() / 31.0f, y = pr.getBottom() - 1.0f - juce::jlimit (0.0f, 1.0f, v) * (pr.getHeight() - 2.0f);
                if (n == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
            }
            g.setColour (Pal::cyan.withAlpha (0.9f));
            g.strokePath (curve, juce::PathStrokeType (1.0f));
            g.setColour (Pal::dim);
            g.setFont (Pal::mono (8.5f));
            g.drawFittedText (status + "  " + targets, 4, getHeight() - 12, getWidth() - 8, 11, juce::Justification::centredLeft, 1, 0.6f);
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (! knobArea().contains (e.position)) return;
            if (auto* p = owner.proc.macroParam (index)) { dragStart = p->getValue(); p->beginChangeGesture(); dragging = true; }
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! dragging) return;
            if (auto* p = owner.proc.macroParam (index))
                p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 200.0f)));
        }
        void mouseUp (const juce::MouseEvent&) override
        {
            if (dragging) if (auto* p = owner.proc.macroParam (index)) p->endChangeGesture();
            dragging = false;
        }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            if (knobArea().contains (e.position)) if (auto* p = owner.proc.macroParam (index)) p->setValueNotifyingHost (0.0f);
        }
        Content& owner;
        int index;
        juce::TextButton assign { "ASSIGNER" }, rec { "REC" }, clear { "EFFACER" }, learn { "MIDI" }, draw, details { "..." };
        juce::String name, targets, status;
        float shownManual = -1.0f, shownOut = -1.0f, dragStart = 0.0f;
        bool dragging = false;
    };

    //==========================================================================
    // Le bandeau du bas : la piste 16 (synthé) de Kinétakt, une page de 16 pas
    //==========================================================================
    struct SynthStrip : public juce::Component
    {
        explicit SynthStrip (Content& c) : owner (c) {}
        Content& owner;
        int page = 0, hover = -1, dragStep = -1, dragNote = 60, dragVel = 100;
        bool dragMoved = false, dragVelocity = false;
        juce::uint64 shownHash = 0;

        const lab::TrigTrack& track() const
        {
            const auto& p = owner.proc.kinetakt.modularProject();
            return p.patterns[(size_t) juce::jlimit (0, 15, p.sequence)].tracks[15];
        }
        int cellAt (int x) const { return juce::jlimit (0, 15, x * 16 / juce::jmax (1, getWidth())); }
        juce::Rectangle<float> cell (int i) const
        {
            const float w = (float) getWidth() / 16.0f;
            return { i * w + 2.0f, 0.0f, w - 4.0f, (float) getHeight() };
        }
        void paint (juce::Graphics& g) override
        {
            const auto& tr = track();
            const int len = juce::jmax (1, (int) tr.length);
            const int head = owner.proc.seq.on.load() ? owner.proc.kinetaktHeads[15].load() : -1;
            for (int i = 0; i < 16; ++i)
            {
                const int s = page * 16 + i;
                const auto& st = tr.steps[(size_t) s];
                const bool inside = s < len;
                auto r = cell (i);
                const auto col = Pal::teal;
                g.setColour (i % 4 == 0 ? Pal::panelHi : Pal::panelHi.withAlpha (0.55f));
                g.fillRect (r);
                if (st.trig)
                {
                    g.setColour (col.withAlpha (inside ? 0.55f : 0.18f));
                    g.fillRect (r.withTrimmedTop (r.getHeight() * (1.0f - st.velocity / 127.0f)));
                }
                g.setColour (s == head ? Pal::cyan : i == hover ? Pal::text.withAlpha (0.6f) : Pal::line);
                g.drawRect (r, s == head ? 2.0f : 1.0f);
                g.setColour (inside ? Pal::dim : Pal::line);
                g.setFont (Pal::mono (9.0f));
                g.drawText (juce::String (s + 1), r.withHeight (14.0f).reduced (4.0f, 0.0f), juce::Justification::centredLeft);
                if (st.trig)
                {
                    const int note = st.note >= 0 ? st.note : tr.defaultNote;
                    g.setColour (Pal::text);
                    g.setFont (Pal::mono (12.0f, true));
                    g.drawText (juce::MidiMessage::getMidiNoteName (note, true, true, 4), r.withTrimmedTop (18.0f).withHeight (18.0f), juce::Justification::centred);
                    g.setColour (Pal::dim);
                    g.setFont (Pal::mono (9.0f));
                    g.drawText ("VEL " + juce::String ((int) st.velocity), r.withTrimmedTop (38.0f).withHeight (12.0f), juce::Justification::centred);
                    juce::String extra;
                    if (st.lockCount > 0) extra << "P-LOCK ";
                    if (st.condition != lab::TrigCondNone || st.probability < 100) extra << "COND ";
                    if (st.retrig > 1) extra << "x" << (int) st.retrig;
                    if (extra.isNotEmpty())
                    {
                        g.setColour (Pal::violet);
                        g.drawText (extra.trim(), r.withTrimmedTop (52.0f).withHeight (12.0f), juce::Justification::centred);
                    }
                }
                else if (st.lockCount > 0)
                {
                    g.setColour (Pal::violet);
                    g.setFont (Pal::mono (9.0f));
                    g.drawText ("P-LOCK", r.withTrimmedTop (24.0f).withHeight (12.0f), juce::Justification::centred);
                }
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            dragStep = page * 16 + cellAt (e.x);
            dragMoved = false;
            dragVelocity = e.mods.isShiftDown() || e.mods.isPopupMenu();
            const auto& st = track().steps[(size_t) dragStep];
            dragNote = st.note >= 0 ? st.note : track().defaultNote;
            dragVel = st.velocity;
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (dragStep < 0 || ! track().steps[(size_t) dragStep].trig || std::abs (e.getDistanceFromDragStartY()) < 4) return;
            dragMoved = true;
            if (dragVelocity) owner.proc.synthStripNote (dragStep, dragNote, juce::jlimit (1, 127, dragVel - e.getDistanceFromDragStartY()));
            else owner.proc.synthStripNote (dragStep, juce::jlimit (0, 127, dragNote - e.getDistanceFromDragStartY() / 6), dragVel);
            repaint();
        }
        void mouseUp (const juce::MouseEvent&) override
        {
            if (dragStep >= 0 && ! dragMoved) owner.proc.synthStripToggle (dragStep);
            dragStep = -1;
            repaint();
        }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            const int s = page * 16 + cellAt (e.x);
            const auto& st = track().steps[(size_t) s];
            if (! st.trig) return;
            const int note = st.note >= 0 ? st.note : track().defaultNote;
            owner.proc.synthStripNote (s, note + (w.deltaY > 0 ? 1 : -1) * (e.mods.isShiftDown() ? 12 : 1), st.velocity);
            repaint();
        }
        void mouseMove (const juce::MouseEvent& e) override { const int h = cellAt (e.x); if (h != hover) { hover = h; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void refresh()
        {
            const auto& tr = track();
            juce::uint64 h = (juce::uint64) page * 131u + (juce::uint64) tr.length + (juce::uint64) (owner.proc.kinetaktHeads[15].load() + 7) * 7919u;
            for (int i = 0; i < 16; ++i)
            {
                const auto& st = tr.steps[(size_t) (page * 16 + i)];
                h = h * 1099511628211ull + (juce::uint64) (st.trig ? 1 : 0) + (juce::uint64) (st.note + 2) * 3u + (juce::uint64) st.velocity * 389u + st.lockCount * 17u;
            }
            if (h != shownHash) { shownHash = h; repaint(); }
        }
    };

    //==========================================================================
    // Construction
    //==========================================================================
    juce::OwnedArray<juce::Component> pageComps;            // composants de la page affichée
    std::vector<Knob*> pageKnobs;
    std::vector<ParamCombo*> pageCombos;
    std::vector<Screen*> screens;
    std::vector<MacroKnob*> pageMacros;
    struct PanelDef { juce::Rectangle<int> r; juce::String title; juce::Colour col; };
    std::vector<PanelDef> panels;

    juce::OwnedArray<juce::TextButton> famTabs, subTabs;
    juce::OwnedArray<TrackRow> trackRows;
    juce::ComboBox presetBox, bounceBars;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, bankBtn { "BANQUE" }, saveBtn { "SAVE" }, mutateBtn { "VARIER" },
                     playBtn { "PLAY" }, cutBtn { "COUPER SYNTHE" }, bounceBtn { "BOUNCE" }, folderBtn { "DOSSIER" },
                     keysBtn { "CLAVIER" }, ktBtn { "KINETAKT" }, stripKtBtn { "OUVRIR KINETAKT" }, liveBtn { "LIVE REC" };
    juce::TextButton pageBtn[4];
    BarSlider tempoSlider, volSlider, loopLevel;
    std::array<std::unique_ptr<MacroCard>, 8> macroCards;
    std::unique_ptr<SynthStrip> strip;
    std::unique_ptr<SxtKinetaktView> ktView;
    std::unique_ptr<MacroDrawPanel> drawView;
    int slowTick = 0;
    juce::TooltipWindow tips { this, 700 };
    std::unique_ptr<juce::MidiKeyboardComponent> keyboard;
    std::unique_ptr<Screen> headScope;
    std::unique_ptr<juce::FileChooser> chooser;
    Browser* browser = nullptr;

    int family = famOsc;
    int tab[numFamilies] {};
    int builtRev = -1, lastTracksRev = -1;
    int shownOscType[3] { -1, -1, -1 }, shownFxType = -1, shownFilterType[2] { -1, -1 };
    int lastPresetIdx = -99;
    juce::String lastPresetName, flash, bounceMsg, stripInfo;
    double flashUntil = 0.0;
    float peakShown = 0.0f;

    // zones (coordonnées de base 1280 x 720)
    const juce::Rectangle<int> trackPanel { 8, 52, 316, 398 }, synthArea { 332, 80, 940, 370 },
                               macroPanel { 8, 456, 1264, 100 }, stripPanel { 8, 562, 1264, 152 };

    static constexpr int fxSlots[4] = { fxslot_ains1, fxslot_ains2, fxslot_global1, fxslot_global2 };

    void place (juce::Component& c, juce::Rectangle<int> r) { addAndMakeVisible (c); c.setBounds (r); }
    void button (juce::TextButton& b, juce::Rectangle<int> r, std::function<void()> fn) { place (b, r); b.onClick = std::move (fn); }
    void bar (BarSlider& s, juce::Rectangle<int> r, double lo, double hi, double step, juce::Colour c = Pal::teal)
    {
        s.setRange (lo, hi, step);
        s.accent = c;
        place (s, r);
    }

    void build()
    {
        // --- en-tête
        button (prevBtn, { 200, 10, 24, 26 }, [this] { stepPreset (-1); });
        place (presetBox, { 228, 10, 200, 26 });
        presetBox.onChange = [this] { presetBoxChanged(); };
        button (nextBtn, { 432, 10, 24, 26 }, [this] { stepPreset (1); });
        button (bankBtn, { 460, 10, 66, 26 }, [this] { setFamily (famBank); showKinetakt (false); });
        button (saveBtn, { 530, 10, 48, 26 }, [this] { saveDialog(); });
        button (mutateBtn, { 582, 10, 62, 26 }, [this] { mutate (juce::ModifierKeys::currentModifiers.isShiftDown()); });
        button (ktBtn, { 652, 10, 86, 26 }, [this] { showKinetakt (! ktView->isVisible()); });
        button (playBtn, { 744, 10, 56, 26 }, [this] { proc.seq.on = ! proc.seq.on.load(); });
        bar (tempoSlider, { 804, 10, 82, 26 }, 40.0, 240.0, 1.0, Pal::cyan);
        tempoSlider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v)) + " BPM"; };
        tempoSlider.onValueChange = [this] { proc.seq.tempo = (float) tempoSlider.getValue(); };
        button (cutBtn, { 892, 10, 108, 26 }, [this] { proc.synthCut = ! proc.synthCut.load(); });
        headScope = std::make_unique<Screen> (*this, 0, "", Pal::cyan);
        place (*headScope, { 1006, 8, 106, 30 });
        bar (volSlider, { 1118, 10, 104, 26 }, 0.0, 1.0, 0.0, Pal::cyan);
        volSlider.textFromValueFunction = [this] (double) { return "VOL " + juce::String (proc.patch().volume.get_display()); };
        volSlider.onValueChange = [this] { proc.setParam01 (&proc.patch().volume, (float) volSlider.getValue()); };
        volSlider.setDoubleClickReturnValue (true, proc.patch().volume.get_default_value_f01());
        fillPresetBox();

        // --- familles (onglets au-dessus du synthé)
        const int fw = 940 / numFamilies;
        for (int i = 0; i < numFamilies; ++i)
        {
            auto* b = famTabs.add (new juce::TextButton (familyNames[i]));
            button (*b, { 332 + i * fw, 52, fw - 3, 24 }, [this, i] { setFamily (i); });
        }

        // --- pistes d'accompagnement
        for (int i = 0; i < MS2Loops::numTracks; ++i)
        {
            auto* r = trackRows.add (new TrackRow (*this, i));
            place (*r, { 16, 78 + i * 34, 300, 34 });
        }
        button (bounceBtn, { 16, 358, 92, 26 }, [this] { bounceMsg = proc.armBounce (juce::jmax (1, bounceBars.getSelectedId())); repaint (trackPanel); });
        place (bounceBars, { 112, 358, 96, 26 });
        for (int b : { 1, 2, 4, 8 }) bounceBars.addItem (juce::String (b) + " MES", b);
        bounceBars.setSelectedId (2, juce::dontSendNotification);
        button (folderBtn, { 212, 358, 104, 26 }, [] { auto d = MS2Processor::getBounceDirectory(); d.createDirectory(); d.startAsProcess(); });
        bar (loopLevel, { 16, 416, 300, 24 }, 0.0, 1.0, 0.0, Pal::violet);
        loopLevel.textFromValueFunction = [this] (double v) { return "NIVEAU DES PISTES  " + juce::String (juce::roundToInt (juce::Decibels::gainToDecibels ((float) (v / 0.8) * (float) (v / 0.8), -60.0f))) + " dB"; };
        loopLevel.setDoubleClickReturnValue (true, 0.8);
        loopLevel.onValueChange = [this] { proc.loops.masterLevel = (float) loopLevel.getValue(); };

        // --- les 8 macros
        for (int i = 0; i < 8; ++i)
        {
            macroCards[(size_t) i] = std::make_unique<MacroCard> (*this, i);
            place (*macroCards[(size_t) i], { 16 + i * 156, 476, 152, 76 });
        }

        // --- bandeau Kinétakt : piste 16 (synthé)
        button (stripKtBtn, { 16, 584, 140, 22 }, [this] { showKinetakt (true); });
        for (int p = 0; p < 4; ++p)
        {
            pageBtn[p].setButtonText ("PAGE " + juce::String (p + 1));
            button (pageBtn[p], { 164 + p * 70, 584, 66, 22 }, [this, p] { strip->page = p; strip->repaint(); });
        }
        button (liveBtn, { 448, 584, 86, 22 }, [this] { proc.kinetaktLiveRecord = ! proc.kinetaktLiveRecord.load(); });
        liveBtn.setTooltip ("LIVE REC : avec PLAY, ce que tu joues au clavier MIDI s'enregistre dans la piste");
        button (keysBtn, { 540, 584, 86, 22 }, [this] { toggleKeyboard(); });
        strip = std::make_unique<SynthStrip> (*this);
        place (*strip, { 14, 612, 1252, 96 });
        keyboard = std::make_unique<juce::MidiKeyboardComponent> (proc.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard);
        addChildComponent (*keyboard);
        keyboard->setBounds (14, 612, 1252, 96);
        keyboard->setAvailableRange (24, 108);
        keyboard->setLowestVisibleKey (36);

        // --- vues par-dessus : Kinétakt complet, dessin d'une macro
        ktView = std::make_unique<SxtKinetaktView> (proc);
        addChildComponent (*ktView);
        ktView->setBounds (0, 47, 1280, 673);
        ktView->onBack = [this] { showKinetakt (false); };
        drawView = std::make_unique<MacroDrawPanel> (proc);
        addChildComponent (*drawView);
        drawView->setBounds (40, 60, 1200, 650);

        setFamily (famOsc);
        refreshAll();
    }

    void showKinetakt (bool show)
    {
        ktView->setVisible (show);
        ktBtn.setToggleState (show, juce::dontSendNotification);
        if (show) { drawView->setVisible (false); ktView->toFront (true); ktView->grabKeyboardFocus(); }
        else proc.kinetaktLiveTrack.store (15);
    }
    void openDrawing (int macro)
    {
        drawView->open (macro);
    }

    void chooseTrackFile (int index)
    {
        chooser = std::make_unique<juce::FileChooser> ("Charger une boucle (piste " + juce::String (index + 1) + ")",
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac");
        juce::Component::SafePointer<Content> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, index] (const juce::FileChooser& fc)
        {
            if (safe == nullptr || fc.getResult() == juce::File()) return;
            if (! safe->proc.loadTrackFile (index, fc.getResult())) safe->showFlash ("FICHIER ILLISIBLE");
        });
    }

    //==========================================================================
    // Pages du synthé
    //==========================================================================
    void setFamily (int f)
    {
        family = f;
        rebuildPage();
    }

    void clearPage()
    {
        browser = nullptr;
        pageKnobs.clear();
        pageCombos.clear();
        screens.clear();
        pageMacros.clear();
        panels.clear();
        pageComps.clear();
        subTabs.clear();
    }

    // onglets secondaires (LFO 1..12, effets) : retourne la zone restante
    juce::Rectangle<int> setSubTabs (const juce::StringArray& names)
    {
        const int n = names.size();
        const int w = (940 - (n - 1) * 3) / n;
        for (int i = 0; i < n; ++i)
        {
            auto* b = subTabs.add (new juce::TextButton (names[i]));
            button (*b, { 332 + i * (w + 3), 80, w, 20 }, [this, i] { tab[family] = i; rebuildPage(); });
            b->setToggleState (i == tab[family], juce::dontSendNotification);
        }
        return synthArea.withTrimmedTop (24);
    }

    struct KnobDef { ParamGetter get; juce::String label; };

    // Remplit un panneau : titre, graphique (s'il reste de la place), listes, potards (petits, en grille)
    void fillPanel (juce::Rectangle<int> area, const juce::String& title, std::vector<ParamGetter> combosIn,
                    std::vector<std::function<bool (int)>> keeps, std::vector<KnobDef> knobsIn, int role,
                    int gfxMode = -1, const juce::String& gfxTitle = {}, int env = 0)
    {
        panels.push_back ({ area, title, Pal::role (role) });
        auto in = area.reduced (8).withTrimmedTop (18);
        const int ccols = juce::jlimit (1, 3, in.getWidth() / 140);
        const int comboRows = ((int) combosIn.size() + ccols - 1) / ccols;
        const int kcols = juce::jmax (1, in.getWidth() / 72);
        const int knobRows = ((int) knobsIn.size() + kcols - 1) / kcols;
        const int kh = 84;
        const int need = comboRows * 26 + knobRows * kh + (comboRows > 0 ? 4 : 0);
        if (gfxMode >= 0 && in.getHeight() - need - 6 >= 60)
        {
            auto* s = new Screen (*this, gfxMode, gfxTitle, Pal::role (role), env);
            pageComps.add (s);
            place (*s, in.removeFromTop (juce::jmin (160, in.getHeight() - need - 6)));
            screens.push_back (s);
            in.removeFromTop (6);
        }
        const int cw = (in.getWidth() - (ccols - 1) * 4) / ccols;
        for (size_t i = 0; i < combosIn.size(); ++i)
        {
            auto* c = new ParamCombo (*this, combosIn[i], i < keeps.size() ? keeps[i] : std::function<bool (int)> {});
            pageComps.add (c);
            place (*c, { in.getX() + (int) (i % (size_t) ccols) * (cw + 4), in.getY() + (int) (i / (size_t) ccols) * 26, cw, 22 });
            c->fill();
            pageCombos.push_back (c);
        }
        in.removeFromTop (comboRows * 26 + (comboRows > 0 ? 4 : 0));
        const int kw = in.getWidth() / kcols;
        for (size_t i = 0; i < knobsIn.size(); ++i)
        {
            auto* k = new Knob (*this, knobsIn[i].get, knobsIn[i].label, Pal::role (role));
            pageComps.add (k);
            place (*k, { in.getX() + (int) (i % (size_t) kcols) * kw, in.getY() + (int) (i / (size_t) kcols) * kh, kw, kh });
            pageKnobs.push_back (k);
        }
    }

    // les trois réglages d'un oscillateur
    void oscPanel (juce::Rectangle<int> area, int o)
    {
        auto& s = sc();
        auto& osc = s.osc[o];
        shownOscType[o] = osc.type.val.i;
        Parameter* mt[3] = { &s.mute_o1, &s.mute_o2, &s.mute_o3 };
        Parameter* lv[3] = { &s.level_o1, &s.level_o2, &s.level_o3 };
        Parameter* mute = mt[o];
        Parameter* level = lv[o];
        std::vector<ParamGetter> combos { [&osc] { return &osc.type; }, [mute] { return mute; } };
        std::vector<std::function<bool (int)>> keeps { [] (int t) { return t != ot_string && t != ot_audioinput; }, {} };
        std::vector<KnobDef> knobs;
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
            else knobs.push_back ({ [&osc, k] { return &osc.p[k]; }, frName (p->get_name()) });
        }
        knobs.push_back ({ [&osc] { return &osc.octave; }, "OCTAVE" });
        knobs.push_back ({ [&osc] { return &osc.pitch; }, "ACCORD" });
        knobs.push_back ({ [level] { return level; }, "NIVEAU" });
        combos.push_back ([&osc] { return &osc.keytrack; });
        combos.push_back ([&osc] { return &osc.retrigger; });
        fillPanel (area, "OSC " + juce::String (o + 1) + "   //   " + juce::String (osc.type.get_display()).toUpperCase(),
                   combos, keeps, knobs, o == 0 ? 0 : o == 1 ? 4 : 5);
    }

    void rebuildPage()
    {
        clearPage();
        builtRev = proc.uiRevision.load();
        for (int i = 0; i < famTabs.size(); ++i) famTabs[i]->setToggleState (i == family, juce::dontSendNotification);
        auto& s = sc();
        const auto A = synthArea;
        auto cols = [] (juce::Rectangle<int> r, int n, int i) { const int w = (r.getWidth() - (n - 1) * 8) / n; return juce::Rectangle<int> (r.getX() + i * (w + 8), r.getY(), w, r.getHeight()); };

        switch (family)
        {
            case famOsc:
                for (int o = 0; o < 3; ++o) oscPanel (cols (A, 3, o), o);
                break;
            case famMix:
                fillPanel (cols (A, 2, 0), "MIXEUR   //   SOURCES  (ACTIF / COUPE  et  niveaux)",
                           { [&s] { return &s.mute_o1; }, [&s] { return &s.mute_o2; }, [&s] { return &s.mute_o3; },
                             [&s] { return &s.mute_noise; }, [&s] { return &s.mute_ring_12; }, [&s] { return &s.mute_ring_23; } }, {},
                           { { [&s] { return &s.level_o1; }, "OSC 1" }, { [&s] { return &s.level_o2; }, "OSC 2" }, { [&s] { return &s.level_o3; }, "OSC 3" },
                             { [&s] { return &s.level_noise; }, "BRUIT" }, { [&s] { return &s.level_ring_12; }, "RING 1x2" },
                             { [&s] { return &s.level_ring_23; }, "RING 2x3" }, { [&s] { return &s.noise_colour; }, "COULEUR" } }, 3, 0, "SORTIE   oscilloscope");
                fillPanel (cols (A, 2, 1), "MIXEUR   //   FM ENTRE OSCILLATEURS", { [&s] { return &s.fm_switch; } }, {},
                           { { [&s] { return &s.fm_depth; }, "FM" } }, 4, 0, "SORTIE   oscilloscope");
                break;
            case famFilter:
                for (int f = 0; f < 2; ++f)
                {
                    auto& fu = s.filterunit[f];
                    shownFilterType[f] = fu.type.val.i;
                    fillPanel (cols (A, 3, f), "FILTRE " + juce::String (f + 1) + "   //   " + juce::String (fu.type.get_display()).toUpperCase(),
                               { [&fu] { return &fu.type; }, [&fu] { return &fu.subtype; } }, {},
                               { { [&fu] { return &fu.cutoff; }, "CUTOFF" }, { [&fu] { return &fu.resonance; }, "RESO" },
                                 { [&fu] { return &fu.envmod; }, "ENV" }, { [&fu] { return &fu.keytrack; }, "CLAVIER" } }, 1, 0, "SORTIE   oscilloscope");
                }
                fillPanel (cols (A, 3, 2), "BRANCHEMENT   //   SATURATION",
                           { [&s] { return &s.filterblock_configuration; }, [&s] { return &s.wsunit.type; } }, {},
                           { { [&s] { return &s.wsunit.drive; }, "DRIVE" }, { [&s] { return &s.filter_balance; }, "BALANCE" },
                             { [&s] { return &s.feedback; }, "RETOUR" } }, 2, 0, "SORTIE   oscilloscope");
                break;
            case famEnv:
                for (int e = 0; e < 2; ++e)
                {
                    auto& en = s.adsr[e];
                    fillPanel (cols (A, 2, e), e == 0 ? "ENVELOPPE   //   AMPLI (volume)" : "ENVELOPPE   //   FILTRE", { [&en] { return &en.mode; } }, {},
                               { { [&en] { return &en.a; }, "ATTAQUE" }, { [&en] { return &en.d; }, "DECAY" },
                                 { [&en] { return &en.s; }, "MAINTIEN" }, { [&en] { return &en.r; }, "RELACHE" } }, e == 0 ? 2 : 1, 1, e == 0 ? "AMPLI" : "FILTRE", e);
                }
                break;
            case famLfo:
            {
                const auto R = setSubTabs ({ "LFO 1", "LFO 2", "LFO 3", "LFO 4", "LFO 5", "LFO 6", "S-LFO 1", "S-LFO 2", "S-LFO 3", "S-LFO 4", "S-LFO 5", "S-LFO 6" });
                const int l = tab[famLfo];
                auto& lf = s.lfo[l];
                const juce::String nm = l < 6 ? "LFO " + juce::String (l + 1) : "S-LFO " + juce::String (l - 5);
                fillPanel (cols (R, 2, 0), nm + "   //   " + juce::String (lf.shape.get_display()).toUpperCase(),
                           { [&lf] { return &lf.shape; }, [&lf] { return &lf.trigmode; }, [&lf] { return &lf.unipolar; } }, {},
                           { { [&lf] { return &lf.rate; }, "VITESSE" }, { [&lf] { return &lf.magnitude; }, "QUANTITE" },
                             { [&lf] { return &lf.deform; }, "FORME" }, { [&lf] { return &lf.start_phase; }, "PHASE" } }, 0, 0, "SORTIE   oscilloscope");
                fillPanel (cols (R, 2, 1), nm + "   //   SON ENVELOPPE", {}, {},
                           { { [&lf] { return &lf.delay; }, "DELAI" }, { [&lf] { return &lf.attack; }, "ATTAQUE" }, { [&lf] { return &lf.hold; }, "TENUE" },
                             { [&lf] { return &lf.decay; }, "DECAY" }, { [&lf] { return &lf.sustain; }, "MAINTIEN" }, { [&lf] { return &lf.release; }, "RELACHE" } }, 1);
                break;
            }
            case famFx:
            {
                const auto R = setSubTabs ({ "INSERT 1", "INSERT 2", "GLOBAL 1", "GLOBAL 2" });
                const int slot = fxSlots[tab[famFx]];
                auto& fx = proc.patch().fx[slot];
                shownFxType = fx.type.val.i;
                std::vector<ParamGetter> combos { [&fx] { return &fx.type; } };
                std::vector<std::function<bool (int)>> keeps { [] (int t) { return t != fxt_vocoder && t != fxt_audio_input; } };
                std::vector<KnobDef> knobs;
                for (int k = 0; k < n_fx_params; ++k)
                {
                    auto* p = &fx.p[k];
                    if (p->ctrltype == ct_none) continue;
                    if (p->is_discrete_selection()) combos.push_back ([&fx, k] { return &fx.p[k]; });
                    else knobs.push_back ({ [&fx, k] { return &fx.p[k]; }, frName (p->get_name()) });
                }
                const char* names[4] = { "INSERT 1", "INSERT 2", "GLOBAL 1", "GLOBAL 2" };
                fillPanel (R, juce::String (names[tab[famFx]]) + "   //   " + juce::String (fx.type.get_display()).toUpperCase(), combos, keeps, knobs, 5, 0, "SORTIE   oscilloscope");
                break;
            }
            case famPlay:
                fillPanel (cols (A, 2, 0), "JEU   //   POLYPHONIE ET GLISSE", { [&s] { return &s.polymode; } }, {},
                           { { [&s] { return &s.portamento; }, "GLIDE" }, { [&s] { return &s.pbrange_up; }, "BEND" },
                             { [&s] { return &s.drift; }, "DERIVE" }, { [&s] { return &s.vca_velsense; }, "VELOCITE" } }, 3, 0, "SORTIE   oscilloscope");
                fillPanel (cols (A, 2, 1), "JEU   //   SORTIE DE LA SCENE", {}, {},
                           { { [&s] { return &s.pan; }, "PAN" }, { [&s] { return &s.width; }, "LARGEUR" },
                             { [&s] { return &s.pitch; }, "HAUTEUR" }, { [&s] { return &s.volume; }, "NIVEAU" } }, 4, 0, "SORTIE   oscilloscope");
                break;
            case famSources:
            {
                panels.push_back ({ A, "SOURCES   //   glisser sur un potard = brancher   -   clic = armer, puis tourner un potard = quantite", Pal::role (4) });
                int i = 0;
                for (auto& sdef : sources())
                {
                    auto* pl = new SourcePill (*this, sdef);
                    pageComps.add (pl);
                    place (*pl, { A.getX() + 12 + (i % 7) * 132, A.getY() + 28 + (i / 7) * 38, 126, 32 });
                    ++i;
                }
                auto& f0 = s.filterunit[0];
                std::vector<KnobDef> quick { { [&f0] { return &f0.cutoff; }, "CUTOFF 1" }, { [&f0] { return &f0.resonance; }, "RESO 1" },
                                             { [&s] { return &s.wsunit.drive; }, "DRIVE" }, { [&s] { return &s.osc[0].pitch; }, "ACCORD 1" },
                                             { [&s] { return &s.level_noise; }, "BRUIT" }, { [&s] { return &s.pan; }, "PAN" },
                                             { [&s] { return &s.width; }, "LARGEUR" }, { [&s] { return &s.level_o2; }, "OSC 2" },
                                             { [&s] { return &s.level_o3; }, "OSC 3" }, { [&s] { return &s.filterunit[1].cutoff; }, "CUTOFF 2" } };
                for (size_t q = 0; q < quick.size(); ++q)
                {
                    auto* k = new Knob (*this, quick[q].get, quick[q].label, Pal::role ((int) q % 6));
                    pageComps.add (k);
                    place (*k, { A.getX() + 12 + (int) q * 91, A.getY() + 278, 88, 84 });
                    pageKnobs.push_back (k);
                }
                break;
            }
            case famBank:
            case famMine:
            {
                panels.push_back ({ A, family == famBank ? "BANQUE   //   clic = charger   -   fleches haut / bas = ecouter le son suivant"
                                                         : "MES PRESETS   //   SAVE (en haut) enregistre le son actuel (sans les pistes ni le motif)", Pal::role (0) });
                browser = new Browser (*this);
                pageComps.add (browser);
                place (*browser, A.reduced (10).withTrimmedTop (20));
                browser->setCategory (family == famMine ? "MES PRESETS" : browser->catFilter);
                if (family == famMine)
                {
                    auto* b = new juce::TextButton ("OUVRIR LE DOSSIER");
                    pageComps.add (b);
                    button (*b, { A.getRight() - 170, A.getY() + 4, 156, 18 }, [] { auto d = MS2Processor::getPresetDirectory(); d.createDirectory(); d.startAsProcess(); });
                }
                browser->list.grabKeyboardFocus();
                break;
            }
            default: break;
        }
        repaint();
    }

    //==========================================================================
    void refreshAll()
    {
        auto& s = sc();
        bool rebuild = proc.uiRevision.load() != builtRev && family != famBank && family != famMine;
        if (family == famOsc) for (int o = 0; o < 3; ++o) if (s.osc[o].type.val.i != shownOscType[o]) rebuild = true;
        if (family == famFx && proc.patch().fx[fxSlots[tab[famFx]]].type.val.i != shownFxType) rebuild = true;
        if (family == famFilter) for (int f = 0; f < 2; ++f) if (s.filterunit[f].type.val.i != shownFilterType[f]) rebuild = true;
        if (rebuild) rebuildPage();
        if ((family == famBank || family == famMine) && proc.uiRevision.load() != builtRev && browser != nullptr)
        {
            builtRev = proc.uiRevision.load();
            browser->selectCurrent();
        }

        for (auto* k : pageKnobs) k->refresh();
        for (auto* c : pageCombos) c->refresh();
        for (auto* m : pageMacros) m->refresh();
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

        // transport, volume
        const bool on = proc.seq.on.load();
        playBtn.setButtonText (on ? "STOP" : "PLAY");
        playBtn.setToggleState (on, juce::dontSendNotification);
        cutBtn.setToggleState (proc.synthCut.load(), juce::dontSendNotification);
        if (! tempoSlider.isMouseButtonDown()) tempoSlider.setValue (proc.seq.tempo.load(), juce::dontSendNotification);
        if (! volSlider.isMouseButtonDown()) { volSlider.setValue (proc.getParam01 (&proc.patch().volume), juce::dontSendNotification); volSlider.updateText(); }

        // pistes et bounce
        const auto msg = proc.pollBounce();
        if (msg.isNotEmpty()) { bounceMsg = msg; repaint (trackPanel); }
        const int bst = proc.loops.bState.load();
        bounceBtn.setButtonText (bst == MS2Loops::armed ? "ATTENTE..." : bst == MS2Loops::recording ? juce::String (juce::roundToInt (proc.loops.bProgress.load() * 100)) + " %" : "BOUNCE");
        bounceBtn.setToggleState (bst == MS2Loops::armed || bst == MS2Loops::recording, juce::dontSendNotification);
        for (auto* r : trackRows) r->refresh();
        if (! loopLevel.isMouseButtonDown()) loopLevel.setValue (proc.loops.masterLevel.load(), juce::dontSendNotification);

        // macros et bandeau Kinétakt
        const bool slow = (slowTick++ % 15) == 0;
        for (auto& c : macroCards) c->refresh (slow);
        {
            const auto& p = proc.kinetakt.modularProject();
            const int len = p.patterns[(size_t) juce::jlimit (0, 15, p.sequence)].tracks[15].length;
            const int pages = juce::jlimit (1, 4, (len + 15) / 16);
            if (proc.seq.on.load() && ! strip->isMouseButtonDown())
            {
                const int head = proc.kinetaktHeads[15].load();
                if (head >= 0 && head / 16 != strip->page && head / 16 < pages) strip->page = head / 16;   // la page suit la lecture
            }
            strip->page = juce::jmin (strip->page, pages - 1);
            for (int q = 0; q < 4; ++q)
            {
                pageBtn[q].setEnabled (q < pages);
                pageBtn[q].setToggleState (q == strip->page, juce::dontSendNotification);
            }
            liveBtn.setToggleState (proc.kinetaktLiveRecord.load(), juce::dontSendNotification);
            const juce::String info = "SEQUENCE " + juce::String (p.sequence + 1) + "   //   " + juce::String (len) + " PAS"
                                    + (p.songPlaying ? "   //   SONG EN LECTURE" : "");
            if (info != stripInfo) { stripInfo = info; repaint (stripPanel); }
        }
        strip->refresh();

        // vumètre
        const float pk = proc.outPeak.exchange (0.0f);
        const float nv = juce::jmax (pk, peakShown * 0.85f);
        if (std::abs (nv - peakShown) > 0.003f) { peakShown = nv; repaint (1226, 8, 48, 32); }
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
        const bool show = ! keyboard->isVisible();
        keyboard->setVisible (show);
        strip->setVisible (! show);
        keysBtn.setToggleState (show, juce::dontSendNotification);
        if (show) keyboard->grabKeyboardFocus();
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
    // Le logo ANKS (celui de MODULAR)
    void drawLogo (juce::Graphics& g)
    {
        juce::Path mark;
        mark.startNewSubPath (14, 38); mark.lineTo (29, 6); mark.lineTo (36, 6); mark.lineTo (23, 38); mark.closeSubPath();
        mark.startNewSubPath (32, 38); mark.lineTo (44, 12); mark.lineTo (58, 38); mark.lineTo (49, 38); mark.lineTo (44, 27); mark.lineTo (40, 38); mark.closeSubPath();
        mark.applyTransform (juce::AffineTransform::scale (0.95f).translated (-4.0f, 4.0f));
        g.setColour (juce::Colour (0xffe33d49));
        g.fillPath (mark);
        g.setColour (Pal::text);
        g.setFont (Pal::mono (18.0f, true));
        g.drawText ("MODULE-SXT", 58, 6, 140, 22, juce::Justification::centredLeft, false);
        g.setColour (Pal::dim);
        g.setFont (Pal::mono (8.5f));
        g.drawText (juce::String ("ANKS LABS  /  ") + MS2_VERSION_TEXT, 58, 28, 140, 12, juce::Justification::centredLeft, false);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Pal::bg);
        g.setColour (Pal::grid.withAlpha (0.14f));
        for (int x = 0; x < getWidth(); x += 24) g.drawVerticalLine (x, 0.0f, (float) getHeight());
        for (int y = 0; y < getHeight(); y += 24) g.drawHorizontalLine (y, 0.0f, (float) getWidth());

        g.setColour (Pal::panel);
        g.fillRect (0, 0, getWidth(), 46);
        g.setColour (Pal::line);
        g.fillRect (0, 46, getWidth(), 1);
        drawLogo (g);

        drawPanel (g, trackPanel, "PISTES   //   BOUCLES ET BOUNCE", Pal::violet);
        for (auto& p : panels) drawPanel (g, p.r, p.title, p.col);
        drawPanel (g, macroPanel, "MACROS   //   MANUEL, GESTE (REC), LFO, DESSIN", Pal::violet,
                   "ASSIGNER puis tourner un potard = brancher   ...  = reglages   MIDI = apprendre un CC");
        drawPanel (g, stripPanel, "KINETAKT   //   PISTE 16 : SYNTHE", Pal::teal,
                   "clic = pas   glisser = note   Maj+glisser = velocite   molette = note (Maj = octave)");
        g.setColour (Pal::dim);
        g.setFont (Pal::mono (10.0f, true));
        g.drawText (stripInfo, 640, 584, 620, 22, juce::Justification::centredRight);

        // vumètre (deux barres) à droite de l'en-tête
        {
            const float db = juce::Decibels::gainToDecibels (peakShown, -60.0f);
            const float lvl = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
            const int segs = 12;
            for (int i = 0; i < segs; ++i)
            {
                const bool lit = (float) i / segs < lvl;
                const auto c = i >= segs - 1 ? juce::Colour (0xffe33d49) : i >= segs - 4 ? Pal::violet : Pal::cyan;
                g.setColour (lit ? c : Pal::line.withAlpha (0.6f));
                g.fillRect (1228 + (i % 6) * 7, i < 6 ? 30 : 16, 5, 10);
            }
        }
        // message du bounce
        g.setColour (Pal::dim);
        g.setFont (Pal::mono (10.0f));
        g.drawFittedText (bounceMsg.isNotEmpty() ? bounceMsg : "BOUNCE : le synthe (sans les pistes) vers la 1re piste vide, a la mesure suivante",
                          16, 388, 300, 24, juce::Justification::centredLeft, 2, 0.8f);

        if (flash.isNotEmpty())
        {
            g.setColour (Pal::cyan);
            g.setFont (Pal::mono (10.0f, true));
            g.drawText (flash, 228, 36, 258, 10, juce::Justification::centred);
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

void MS2Editor::showKinetaktForSnapshot (bool show)
{
    content->showKinetakt (show);
    content->refreshAll();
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
