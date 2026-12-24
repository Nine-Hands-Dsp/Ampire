#pragma once
#include <memory>
#include <string>
#include <vector>
#include "NAM/dsp.h"

// ============================================================================
// AMPIRE (NINE HANDS | DSP) : captures parametriques a reglage continu (.pnam, « HyperA2 »).
//
// Un fichier .pnam contient un reseau A2 ordinaire (Full, Lite ou les deux) et un petit reseau annexe
// (hypernet) qui calcule la correction a apporter a ses poids pour une position donnee des potards.
// Le son passe donc toujours par un A2 standard, joue par le moteur SIMD de nam-a2-engine : seuls ses
// poids changent quand on tourne un potard. Ici :
//   - Model : le fichier, lu une fois (lecture seule, partage par toutes les voix) ;
//   - Voice : les poids en service. L'audio calcule les nouveaux poids (setTarget) puis y glisse en
//     douceur (advance, deux poles de 10 ms) SANS toucher a l'historique du reseau : ni coupure, ni clic.
// Aucune allocation ni verrou dans setTarget / advance / process : appelables depuis le thread audio, ce
// qui rend l'automation exacte, y compris au rendu hors ligne.
//
// Format publie par neural-amp-modeler-parametric (P. Self, licence MIT) ; lecture ecrite pour Ampire.
// Bibliotheque standard + NAM Core seulement (pas de JUCE) : compile avec les objets NAM.
// ============================================================================
namespace nhp
{
struct Param
{
    std::string name;
    bool isSwitch = false;
    double lo = 0.0, hi = 1.0, def = 0.0;           // interrupteur : def = rang de l'option
    std::vector<std::string> options;               // interrupteur seulement
};

class Model
{
public:
    // true si « architecture » est celle d'une capture parametrique (meme non prise en charge)
    static bool isParametric (const std::string& architecture);
    // lit le contenu du fichier ; lance std::runtime_error (message en anglais, affiche dans l'ecran) si illisible
    static std::shared_ptr<const Model> parse (const std::string& jsonText);
    virtual ~Model() = default;

    std::vector<Param> params;
    std::vector<double> breakpoints;                // tailles : LITE en dessous, FULL au-dessus (vide : une seule)
    std::vector<int> channels;                      // canaux de chaque taille (3 = Lite, 8 = Full)
    double sampleRate = 48000.0;
    std::string metadata;                           // objet « metadata » du fichier (JSON)
};

class Voice
{
public:
    virtual ~Voice() = default;
    // values : une valeur par Model::params, en unites du fichier (interrupteur : rang de l'option)
    static std::unique_ptr<Voice> create (std::shared_ptr<const Model> model, int subModel, const float* values);
    // une instance A2 qui joue les poids de cette voix (une par phase de surechantillonnage) ; la voix doit lui survivre
    virtual std::unique_ptr<nam::DSP> makePhase() = 0;
    virtual void setTarget (const float* values) noexcept = 0;    // thread audio, a chaque bloc
    virtual bool moving() const noexcept = 0;
    virtual void advance (int samples) noexcept = 0;              // thread audio, echantillons a la frequence de la capture
    static constexpr int kStep = 16;                              // pas du glissement (echantillons)
};
} // namespace nhp
