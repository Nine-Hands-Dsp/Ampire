#pragma once
#include <juce_core/juce_core.h>
#include <memory>
#include <vector>
#include "NAM/dsp.h"
#include "ParametricA2.h"

// ============================================================================
// AMPIRE (NINE HANDS | DSP) : moteur de captures Neural Amp Modeler.
//
// Repose sur les references open source (licences MIT) :
//  - NeuralAmpModelerCore v0.7 (Steven Atkinson) : lecture des .nam A1 / A2, conteneurs « slimmable »
//    (A2 Full / A2 Lite dans le meme fichier).
//  - NAM A2 Engine (TONE3000) : les captures A2 tournent sur son moteur C SIMD (AVX2 / AVX / SSE2 / NEON),
//    environ 6 fois plus rapide que le chemin A2 du core, meme son (NamA2Install.cpp).
//  - AudioDSPTools : reechantillonnage Lanczos quand l'hote ne tourne pas a la frequence de la capture.
//  - TONE3000 plugin : surechantillonnage a phases entrelacees (filtres demi-bande HIIR a phase
//    minimale, aucune latence) et mesure de la latence / polarite propre a chaque capture.
//
// Une « CaptureVoice » est une instance prete a jouer d'une capture pour une configuration donnee
// (frequence de l'hote, taille de bloc, facteur de surechantillonnage, taille A2). Elle est construite
// et prechauffee hors du thread audio, puis echangee sans verrou ; le thread audio n'alloue jamais.
// ============================================================================

// ---- captures parametriques a reglage continu (.pnam) : les reglages de l'ampli capture
// Les parametres de l'hote sont fixes ; chaque reglage du fichier prend une de ces places (par son nom), dans l'ordre
// des parametres « Capture ... » du plugin (kCapIds). Valeurs normalisees 0..1 partout hors du moteur.
enum CapSlot { capGain, capBass, capMiddle, capTreble, capBoost, capPresence, capMaster, capExtra1, capExtra2, capExtra3, numCapSlots };
extern const char* const kCapIds[numCapSlots];        // identifiants des parametres du plugin
extern const char* const kCapNames[numCapSlots];      // noms affiches par l'hote

struct CapControl
{
    juce::String name, label;                    // nom dans le fichier ; libelle en capitales (facade, ecran)
    bool   isSwitch = false;
    double lo = 0.0, hi = 1.0, def = 0.0;        // interrupteur : def = rang de l'option
    juce::StringArray options;
    int    onIndex = -1;                         // interrupteur marche / arret : rang de l'option « marche »
    int    slot = -1;                            // CapSlot, -1 = aucune place libre (reste a sa valeur de depart)

    float toFile (float norm) const noexcept;    // 0..1 -> unite du fichier (rang de l'option pour un interrupteur)
    float toNorm (double file) const noexcept;
    float defNorm() const noexcept { return toNorm (def); }
    juce::String text (float norm) const;        // « 7.5 », « ON », « LEAD »
};

struct CaptureMeta
{
    juce::String path, fileName, title;          // title : metadata.name, sinon nom du fichier
    juce::String architecture;                   // WaveNet, LSTM, SlimmableContainer...
    juce::String family;                         // « A2 », « A1 », « LSTM », « ConvNet », « IR »
    juce::String variant;                        // Standard / Lite / Feather / Nano / Full...
    juce::String gearType, gearMake, gearModel, toneType, modeledBy, date;
    double sampleRate = 48000.0;
    bool   hasLoudness = false, hasInputLevel = false, hasOutputLevel = false;
    double loudness = 0.0, inputLevel = 0.0, outputLevel = 0.0, gain = -1.0, esr = -1.0;
    bool   isA2 = false, slimmable = false, phaseSafe = true;
    std::vector<double> breakpoints;             // tailles disponibles (conteneur slimmable)
    int    latency = 0;                          // retard « cuit » dans la capture (echantillons a sa frequence)
    bool   inverted = false, latencyMeasured = false;
    double fileKB = 0.0;
    bool   parametric = false;                   // capture a reglage continu (.pnam)
    std::vector<CapControl> controls;            // ses reglages, dans l'ordre du fichier
    const CapControl* control (int slot) const { for (auto& c : controls) if (c.slot == slot) return &c; return nullptr; }

    juce::String gearLine() const;               // « Marshall JCM800 · amp · crunch »
    juce::String formatLine() const;             // « A2 · 48 kHz · calibrated »
};

class CaptureVoice
{
public:
    ~CaptureVoice();
    void process (const float* in, float* out, int n) noexcept;   // thread audio
    int  hostLatency() const noexcept { return resLatency; }      // latence du reechantillonneur (echantillons hote)
    int  modelDelayHost() const noexcept { return modelDelay; }   // retard propre de la capture, ramene a l'hote
    bool inverted() const noexcept { return inv; }
    double size = 1.0;
    int    osFactor = 1;
    juce::uint32 dataId = 0;                                      // capture jouee par cette voix (CaptureData::id)
    int    ownBands = 0;                                          // reglages de l'ampli capture qui remplacent le tone stack : 1 grave, 2 medium, 4 aigu
    // capture parametrique : positions des reglages (0..1, une par CapSlot) ; thread audio, a chaque bloc, sans allocation
    void setControls (const float* norms) noexcept;

private:
    friend struct CaptureBuilder;
    CaptureVoice() = default;
    void runModel (float** in, float** out, int n) noexcept;      // a la frequence de la capture (x os)

    struct Impl;
    std::unique_ptr<Impl> impl;
    std::unique_ptr<nhp::Voice> param;                            // poids partages par les phases (detruit apres elles)
    std::vector<std::unique_ptr<nam::DSP>> phases;                // une instance par phase entrelacee
    std::vector<CapControl> controls;
    std::vector<float> fileValues;
    int resLatency = 0, modelDelay = 0, maxBlock = 0, maxInner = 0;
    bool inv = false;
};

// Capture lue sur le disque : configuration gardee en memoire pour reconstruire des voix
// (changement de frequence, de taille A2, de surechantillonnage) sans relire le fichier.
struct CaptureData
{
    CaptureMeta meta;
    std::shared_ptr<const void> config;          // nam::dspData (opaque ici)
    std::shared_ptr<const nhp::Model> model;     // capture parametrique (config est alors vide)
    juce::uint32 id = 0;                         // unique : relie les reglages en service a la bonne capture
};

struct CaptureBuilder
{
    // lit un .nam (ou un .wav : capture lineaire) ; mesure latence / polarite ; aucune voix construite
    static std::shared_ptr<CaptureData> load (const juce::File& f, juce::String& error);
    // metadonnees seules (bibliotheque) : lecture JSON sans construire le reseau
    static bool readMeta (const juce::File& f, CaptureMeta& out);
    // construit une voix prete a jouer (prechauffee) ; nullptr + message en cas d'echec
    static std::unique_ptr<CaptureVoice> build (const CaptureData& d, double hostRate, int maxBlock,
                                                int osFactor, double size, const float* controls, juce::String& error);   // controls : 0..1 par CapSlot, nullptr = valeurs de depart
};
