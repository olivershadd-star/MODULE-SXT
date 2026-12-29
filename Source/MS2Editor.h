#pragma once
/*
 * MODULE-SXT (ANKS Labs) : l'interface, sur le modèle des machines ANKS Labs (MORPHOR) :
 *   en-tête  : logo, presets (< liste >), BANQUE, SAVE, VARIER, CLAVIER, règle de couleur
 *   gauche   : FAMILLES (une page par famille de réglages)
 *   centre   : deux écrans (onglets en haut) ; BANQUE et SOURCES prennent les deux
 *   droite   : MACROS, SORTIE
 *   bas      : SÉQUENCEUR, toujours visible
 * La fenêtre se redimensionne librement ; elle s'ouvre à une taille qui tient dans l'écran.
 * GPL-3.0-or-later.
 */
#include <juce_audio_utils/juce_audio_utils.h>
#include "MS2Processor.h"
#include "MS2Look.h"

class MS2Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MS2Editor (MS2Processor&);
    ~MS2Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseW = 1280, baseH = 720;
    void setScale (float s);
    void showPageForSnapshot (int family);         // captures pour la documentation
    void tickForTest() { timerCallback(); }       // outil de test
    void showKinetaktForSnapshot (bool show);

    struct Content;

private:
    void timerCallback() override;

    MS2Processor& proc;
    CyberLookAndFeel laf;
    std::unique_ptr<Content> content;
};
