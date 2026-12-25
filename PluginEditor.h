#pragma once
#include "PluginProcessor.h"
#include "NineHandsWindow.h"

class AmpireContent;

class AmpireEditor : public juce::AudioProcessorEditor
{
public:
    explicit AmpireEditor (AmpireProcessor&);
    ~AmpireEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;

    juce::PopupMenu buildContextMenu (int learnIdx = -1);   // menu clic droit (aussi pour l'outil de controle des menus)
    NineHandsWindow::HostLock hostLock;  // fenetre du DAW : jamais sous 60 %, jamais au-dela de 150 %
    NineHandsWindow::SizeKeeper sizeKeeper;   // la fenetre garde la taille par defaut choisie
    int  getScaleIndex() const;          // 0, 1, 2 = 60 % / 75 % / 100 %  (-1 = taille libre)
    void setScaleIndex (int idx);
    void applyScaleIndex (int idx);
    static int scaleWidth (int idx);     // largeur de la fenetre a chaque taille du menu
    static constexpr int numSizes = 3;
    AmpireProcessor& getProc() { return proc; }
    void openColourPicker (juce::Component* near, int which = 0);   // 0 accent, 1 LEDs des vu-metres, 2 saturation
    void openPresetMenu (juce::Component* near);
    float getScreenGlow() const;
    float getLedGlow() const;
    void setScreenGlow (float v);    // halo des textes de l'ecran (0 = aucun)
    void setLedGlow (float v);       // halo du voyant POWER (1 = maquette)
    void askPresetName();
    void exportPresetFile();
    void importPresetFile();
    void chooseFolder (bool library);    // dossier des captures (bibliotheque) ou des IR
    void openLibrary (int slot);         // outil : ouvre la bibliotheque
   #if AMPIRE_TOOL
    void previewMixForm();                            // outil : panneau MixForm ouvert
    void previewLibrary (int tab, bool signedIn);   // outil : onglet Library / TONE3000 avec donnees fictives
    juce::Component* previewExpanded (bool scrolling);             // outil : bibliotheque agrandie (renvoie le composant a capturer)
   #endif
    void showStatus (const juce::String& msg);   // message temporaire dans l'ecran

    // mode « stack » : l'Impulse de la meme piste REAPER colle sous Ampire (NhdStack.h)
    void toggleStack();
    void updateStack();                  // appele 2 fois par seconde : Impulse present ? vue toujours valide ?
    void previewStackButton (bool available, bool on);   // outil : apparence du bouton
    juce::LookAndFeel* getMenuLook() { return menuLook.get(); }   // menus au design d'Octopus (MenuStyle.h)

private:
    friend class AmpireContent;
    void useSoftwareRenderer();
    void checkRenderer();
    void resetRenderer();
    void* lastPeer = nullptr;
    int stackInst = 0, stackView = 0;    // numeros donnes par Impulse (jamais des pointeurs)
    bool stackShown = false, stackPreview = false;
    void applyStack();
    void placeStackView();
    void setStackConstraints (bool stacked);
    int ampireHeight (int w) const;
    int impulseHeight (int w) const;
    juce::uint32 lastRendererCheck = 0;
    AmpireProcessor& proc;
    std::unique_ptr<juce::LookAndFeel> menuLook;      // detruite apres le contenu
    std::unique_ptr<AmpireContent> content;
    std::unique_ptr<juce::FileChooser> folderChooser;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmpireEditor)
};
