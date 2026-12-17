// AMPIRE (NINE HANDS | DSP) : les captures A2 (A2-Full / A2-Lite) tournent sur le moteur SIMD de
// nam-a2-engine (TONE3000, licence MIT), enregistre comme implementation A2 de NeuralAmpModelerCore 0.7
// avant tout chargement de capture (objet statique, lie dans chaque format avec les objets NAM).
// Meme integration que le plugin TONE3000 0.0.14 (plugin/src/NamA2Engine.cpp).
#include "a2_engine_install.h"

namespace
{
const bool kA2EngineInstalled = (nam_a2_engine::install(), true);
}
