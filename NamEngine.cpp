#include "NamEngine.h"
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"
#include <atomic>
#if defined(NAM_ENABLE_A2_FAST)
 #include "NAM/standard/a2/model.h"       // core 0.7 : detection de la forme A2 (le calcul passe par nam-a2-engine)
#endif
#ifndef DEFAULT_BLOCK_SIZE
namespace dsp { constexpr int DEFAULT_BLOCK_SIZE = 64; }
#endif
namespace iplug { constexpr double PI = 3.141592653589793238462643383279502884; }
#include "dsp/ResamplingContainer/ResamplingContainer.h"
#include "thirdparty/tone3000/ChainOversampler.h"
#include "thirdparty/tone3000/nam_latency.h"

// ============================================================================ textes
juce::String CaptureMeta::gearLine() const
{
    juce::StringArray parts;
    const auto gear = (gearMake + " " + gearModel).trim();
    if (gear.isNotEmpty()) parts.add (gear);
    auto pretty = [] (juce::String s) { return s.replace ("_", " ").trim(); };
    if (gearType.isNotEmpty()) parts.add (pretty (gearType));
    if (toneType.isNotEmpty()) parts.add (pretty (toneType));
    if (modeledBy.isNotEmpty()) parts.add ("by " + modeledBy);
    return parts.joinIntoString (juce::String (juce::CharPointer_UTF8 ("  \xc2\xb7  ")));
}

juce::String CaptureMeta::formatLine() const
{
    juce::StringArray parts;
    parts.add ((family + " " + variant).trim());
    juce::String k = juce::String (sampleRate / 1000.0, 1);
    if (k.endsWith (".0")) k = k.dropLastCharacters (2);
    parts.add (k + " kHz");
    if (hasInputLevel) parts.add ("cal. " + juce::String (inputLevel, 1) + " dBu");
    if (esr >= 0.0) parts.add ("ESR " + juce::String (esr, 4));
    if (latencyMeasured && latency > 0) parts.add ("delay " + juce::String (latency) + " smp");
    if (latencyMeasured && inverted) parts.add ("polarity -");
    return parts.joinIntoString ("  |  ");
}

// ============================================================================ reglages des captures parametriques
const char* const kCapIds[numCapSlots]   = { "capgain", "capbass", "capmiddle", "captreble", "capboost", "cappresence", "capmaster", "capctl1", "capctl2", "capctl3" };
const char* const kCapNames[numCapSlots] = { "Capture gain", "Capture bass", "Capture middle", "Capture treble", "Capture boost", "Capture presence",
                                             "Capture master", "Capture control 1", "Capture control 2", "Capture control 3" };

float CapControl::toFile (float n) const noexcept
{
    n = juce::jlimit (0.0f, 1.0f, n);
    if (! isSwitch) return (float) (lo + (hi - lo) * (double) n);
    if (onIndex >= 0) return (float) (n > 0.5f ? onIndex : 1 - onIndex);          // marche / arret : 1 = marche
    return (float) std::lround (n * (float) (options.size() - 1));
}

float CapControl::toNorm (double v) const noexcept
{
    if (! isSwitch) return (float) juce::jlimit (0.0, 1.0, (v - lo) / (hi - lo));
    if (onIndex >= 0) return (int) std::lround (v) == onIndex ? 1.0f : 0.0f;
    return (float) juce::jlimit (0.0, 1.0, v / (double) juce::jmax (1, options.size() - 1));
}

juce::String CapControl::text (float n) const
{
    if (isSwitch) return options[(int) std::lround (toFile (n))].toUpperCase();
    const double v = toFile (n);
    const double r = std::round (v * 10.0) / 10.0;
    return std::abs (r - std::round (r)) < 0.05 ? juce::String ((int) std::lround (r)) : juce::String (r, 1);
}

namespace
{
    // chaque reglage du fichier prend la place de son nom ; les autres prennent les places libres
    std::vector<CapControl> makeControls (const std::vector<nhp::Param>& params)
    {
        std::vector<CapControl> out;
        bool used[numCapSlots] = {};
        auto take = [&used] (CapControl& c, int slot) { if (c.slot < 0 && ! used[slot]) { c.slot = slot; used[slot] = true; } };
        for (const auto& p : params)
        {
            CapControl c;
            c.name = juce::String::fromUTF8 (p.name.c_str()).trim();
            c.label = c.name.toUpperCase().substring (0, 12).trim();
            c.isSwitch = p.isSwitch; c.lo = p.lo; c.hi = p.hi; c.def = p.def;
            for (const auto& o : p.options) c.options.add (juce::String::fromUTF8 (o.c_str()).trim());
            const auto n = c.name.toLowerCase();
            auto is = [&n] (std::initializer_list<const char*> l) { for (auto* k : l) if (n == k) return true; return false; };
            if (c.isSwitch)
            {
                if (c.options.size() == 2)
                    for (int i = 0; i < 2; ++i)
                        if ((c.options[i].equalsIgnoreCase ("on") && c.options[1 - i].equalsIgnoreCase ("off"))
                            || (c.options[i].equalsIgnoreCase ("yes") && c.options[1 - i].equalsIgnoreCase ("no"))
                            || (c.options[i] == "1" && c.options[1 - i] == "0")) c.onIndex = i;
                if (n.contains ("boost")) { c.label = "BOOST"; take (c, capBoost); }
            }
            else if (is ({ "gain", "drive", "preamp", "pre gain", "pre-gain", "pregain", "distortion" })) take (c, capGain);
            else if (is ({ "bass", "low", "lows" })) take (c, capBass);
            else if (is ({ "middle", "mid", "mids" })) take (c, capMiddle);
            else if (is ({ "treble", "high", "highs" })) take (c, capTreble);
            else if (is ({ "presence" })) take (c, capPresence);
            else if (n.contains ("master")) take (c, capMaster);
            out.push_back (c);
        }
        for (auto& c : out) if (! c.isSwitch) take (c, capGain);               // pas de « Gain » : le premier autre reglage prend le potard
        for (auto& c : out) for (int s : { (int) capExtra1, (int) capExtra2, (int) capExtra3, (int) capBoost, (int) capPresence, (int) capMaster }) take (c, s);
        return out;
    }

    bool isCaptureFile (const juce::File& f) { return f.hasFileExtension ("nam;pnam"); }
    std::atomic<juce::uint32> nextDataId { 1 };
}

void CaptureVoice::setControls (const float* norms) noexcept
{
    if (param == nullptr) return;
    for (size_t i = 0; i < controls.size(); ++i)
        if (controls[i].slot >= 0) fileValues[i] = controls[i].toFile (norms[controls[i].slot]);
    param->setTarget (fileValues.data());
}

// ============================================================================ voix
struct CaptureVoice::Impl
{
    explicit Impl (double modelRate) : resampler (modelRate) {}
    dsp::ResamplingContainer<float, 1, 12> resampler;   // Lanczos A = 12 (AudioDSPTools)
    bool resample = false;
    ChainOversampler os;                                  // demi-bandes HIIR, phase minimale, 0 latence
    std::vector<std::vector<float>> phaseIn, phaseOut;    // une piste par phase entrelacee
    std::vector<float> scratchIn, scratchOut;
    std::function<void (float**, float**, int)> innerFn;  // fixe une fois (aucune allocation a l'usage)
};

CaptureVoice::~CaptureVoice() = default;

void CaptureVoice::runModel (float** in, float** out, int n) noexcept
{
    // reglages d'une capture parametrique en mouvement : les poids glissent par pas de kStep echantillons
    if (param != nullptr)
    {
        const bool moving = param->moving();
        if (moving && n > nhp::Voice::kStep)
        {
            for (int at = 0; at < n; at += nhp::Voice::kStep)
            {
                float* a = in[0] + at; float* b = out[0] + at;
                runModel (&a, &b, juce::jmin (nhp::Voice::kStep, n - at));
            }
            return;
        }
        param->advance (n);
    }
    // n echantillons a la frequence de la capture : surechantillonnage optionnel, phases entrelacees
    impl->os.processMono (in[0], out[0], n, [this] (float** a, float** b, int m)
    {
        const int P = (int) phases.size();
        if (P == 1) { phases[0]->process (a, b, m); return; }
        const int each = m / P;                         // m est toujours un multiple de P
        for (int p = 0; p < P; ++p)
        {
            float* pin = impl->phaseIn[(size_t) p].data();
            for (int i = 0; i < each; ++i) pin[i] = a[0][i * P + p];
        }
        for (int p = 0; p < P; ++p)
        {
            float* pi = impl->phaseIn[(size_t) p].data();
            float* po = impl->phaseOut[(size_t) p].data();
            phases[(size_t) p]->process (&pi, &po, each);
        }
        for (int p = 0; p < P; ++p)
        {
            const float* po = impl->phaseOut[(size_t) p].data();
            for (int i = 0; i < each; ++i) b[0][i * P + p] = po[i];
        }
    });
}

void CaptureVoice::process (const float* in, float* out, int n) noexcept
{
    if (n <= 0) return;
    for (int start = 0; start < n; start += maxBlock)
    {
        const int len = juce::jmin (maxBlock, n - start);
        std::memcpy (impl->scratchIn.data(), in + start, sizeof (float) * (size_t) len);
        float* i0 = impl->scratchIn.data();
        float* o0 = out + start;
        if (impl->resample) impl->resampler.ProcessBlock (&i0, &o0, len, impl->innerFn);
        else runModel (&i0, &o0, len);
    }
}

// ============================================================================ lecture
namespace
{
    juce::String str (const nlohmann::json& j, const char* key)
    {
        auto it = j.find (key);
        if (it == j.end() || it->is_null()) return {};
        if (it->is_string()) return juce::String::fromUTF8 (it->get<std::string>().c_str());
        if (it->is_number()) return juce::String (it->get<double>());
        return {};
    }
    bool num (const nlohmann::json& j, const char* key, double& v)
    {
        auto it = j.find (key);
        if (it == j.end() || ! it->is_number()) return false;
        v = it->get<double>();
        return true;
    }

    // A2 : forme exacte reconnue par le chemin rapide de NAM Core ; A1 : nombre de canaux du WaveNet
    void classify (const juce::String& arch, const nlohmann::json& config, CaptureMeta& m)
    {
        m.architecture = arch;
        if (arch == "SlimmableContainer")
        {
            m.slimmable = true;
            m.family = "NAM";
            if (auto it = config.find ("submodels"); it != config.end() && it->is_array())
            {
                for (size_t i = 0; i < it->size(); ++i)
                {
                    const auto& sm = (*it)[i];
                    if (i + 1 < it->size()) m.breakpoints.push_back (sm.value ("max_value", 1.0));
                    if (sm.contains ("model"))
                    {
                        const auto& mo = sm["model"];
                        const auto a = juce::String (mo.value ("architecture", std::string()));
                        if (a == "LSTM") m.phaseSafe = false;
                       #if defined(NAM_ENABLE_A2_FAST)
                        int ch = 0;
                        if (a == "WaveNet" && mo.contains ("config") && nam::a2::is_a2_shape (mo["config"], &ch)) m.isA2 = true;
                       #endif
                    }
                }
            }
            if (m.isA2) { m.family = "A2"; m.variant = m.breakpoints.size() == 1 ? "Full / Lite" : "Slimmable"; }
            else m.variant = "Slimmable";
            return;
        }
        if (arch == "WaveNet")
        {
           #if defined(NAM_ENABLE_A2_FAST)
            int ch = 0;
            if (nam::a2::is_a2_shape (config, &ch)) { m.isA2 = true; m.family = "A2"; m.variant = ch >= 8 ? "Full" : "Lite"; return; }
           #endif
            m.family = "A1";
            int nch = 0;
            if (auto it = config.find ("layers"); it != config.end() && it->is_array() && ! it->empty())
                nch = (*it)[0].value ("channels", 0);
            m.variant = nch >= 16 ? "Standard" : nch >= 12 ? "Lite" : nch >= 8 ? "Feather" : nch > 0 ? "Nano" : "";
            return;
        }
        if (arch == "LSTM") { m.family = "LSTM"; m.phaseSafe = false; return; }
        if (arch == "Linear") { m.family = "IR"; return; }
        m.family = arch;
    }

    void readMetaJson (const nlohmann::json& md, CaptureMeta& m)
    {
        if (! md.is_object()) return;
        m.title = str (md, "name");
        m.modeledBy = str (md, "modeled_by");
        m.gearType = str (md, "gear_type");
        m.gearMake = str (md, "gear_make");
        m.gearModel = str (md, "gear_model");
        m.toneType = str (md, "tone_type");
        m.date = str (md, "date");
        if (md.contains ("date") && md["date"].is_object())
        {
            const auto& d = md["date"];
            m.date = juce::String (d.value ("year", 0)) + "-" + juce::String (d.value ("month", 0)).paddedLeft ('0', 2)
                     + "-" + juce::String (d.value ("day", 0)).paddedLeft ('0', 2);
        }
        m.hasLoudness = num (md, "loudness", m.loudness);
        m.hasInputLevel = num (md, "input_level_dbu", m.inputLevel);
        m.hasOutputLevel = num (md, "output_level_dbu", m.outputLevel);
        num (md, "gain", m.gain);
        if (md.contains ("training") && md["training"].is_object())
        {
            const auto& t = md["training"];
            if (t.contains ("validation_esr") && t["validation_esr"].is_number()) m.esr = t["validation_esr"].get<double>();
            else if (t.contains ("validation_esr_full") && t["validation_esr_full"].is_number()) m.esr = t["validation_esr_full"].get<double>();
            else if (t.contains ("validation_esr_final") && t["validation_esr_final"].is_number()) m.esr = t["validation_esr_final"].get<double>();
        }
    }

    // retard « cuit » et polarite, mesures sur un balayage (methode TONE3000, analyse temporelle)
    void measureLatency (nam::DSP& dsp, double rate, CaptureMeta& m)
    {
        namlat::Config cfg;
        cfg.sampleRate = rate;
        cfg.blockSize = 256;
        std::vector<float> fi (256), fo (256);
        const auto r = namlat::measureTimeDomain ([&] (const double* in, double* out, int n)
        {
            for (int i = 0; i < n; ++i) fi[(size_t) i] = (float) in[i];
            float* pi = fi.data(); float* po = fo.data();
            dsp.process (&pi, &po, n);
            for (int i = 0; i < n; ++i) out[i] = std::isfinite (fo[(size_t) i]) ? (double) fo[(size_t) i] : 0.0;
        }, cfg);
        if (! r.ok) return;
        m.latencyMeasured = true;
        if (r.peakRatio >= 2.0 && ! r.ambiguous) { m.latency = r.latencySamples; m.inverted = r.inverted && r.confidence > 0.25; }
        else if (r.ambiguous) { m.latency = r.earlySamples; m.inverted = false; }     // lobes a egalite : on ne retourne pas la phase
        else { m.latency = r.onsetSamples; m.inverted = false; }
        m.latency = juce::jlimit (0, (int) (0.01 * rate), m.latency);
    }
}

bool CaptureBuilder::readMeta (const juce::File& f, CaptureMeta& m)
{
    // bibliotheque : on lit l'en-tete sans analyser les poids (fichiers A2 de plusieurs Mo)
    m = CaptureMeta();
    m.path = f.getFullPathName();
    m.fileName = f.getFileNameWithoutExtension();
    m.fileKB = (double) f.getSize() / 1024.0;
    const auto text = f.loadFileAsString();
    if (text.isEmpty()) return false;
    auto valueOf = [&text] (const char* key) -> juce::String
    {
        const int k = text.indexOf (juce::String ("\"") + key + "\"");
        if (k < 0) return {};
        int c = text.indexOfChar (k, ':');
        if (c < 0) return {};
        int i = c + 1;
        while (i < text.length() && juce::CharacterFunctions::isWhitespace (text[i])) ++i;
        if (text[i] == '"') { const int e = text.indexOfChar (i + 1, '"'); return e > i ? text.substring (i + 1, e) : juce::String(); }
        int e = i;
        while (e < text.length() && (juce::CharacterFunctions::isDigit (text[e]) || text[e] == '.' || text[e] == '-' || text[e] == 'e' || text[e] == '+')) ++e;
        return text.substring (i, e);
    };
    m.architecture = valueOf ("architecture");
    if (m.architecture.isEmpty()) return false;
    const auto sr = valueOf ("sample_rate");
    m.sampleRate = sr.isNotEmpty() ? sr.getDoubleValue() : 48000.0;
    // objet "metadata" : extrait par appariement des accolades puis analyse
    const int mk = text.indexOf ("\"metadata\"");
    if (mk >= 0)
    {
        const int b = text.indexOfChar (mk, '{');
        if (b > 0)
        {
            int depth = 0, e = b;
            bool inStr = false;
            for (; e < text.length(); ++e)
            {
                const auto ch = text[e];
                if (inStr) { if (ch == '\\') ++e; else if (ch == '"') inStr = false; continue; }
                if (ch == '"') inStr = true;
                else if (ch == '{') ++depth;
                else if (ch == '}' && --depth == 0) break;
            }
            try
            {
                const auto md = nlohmann::json::parse (text.substring (b, e + 1).toStdString());
                readMetaJson (md, m);
            }
            catch (...) {}
        }
    }
    if (nhp::Model::isParametric (m.architecture.toStdString())) { m.parametric = true; m.isA2 = true; m.family = "A2"; m.variant = "Parametric"; }
    else if (m.architecture == "SlimmableContainer") { m.slimmable = true; m.family = text.contains ("LeakyReLU") ? "A2" : "NAM"; m.isA2 = m.family == "A2"; }
    else if (m.architecture == "WaveNet")
    {
        m.isA2 = text.contains ("LeakyReLU") && ! text.contains ("\"Tanh\"");
        m.family = m.isA2 ? "A2" : "A1";
    }
    else if (m.architecture == "LSTM") m.family = "LSTM";
    else m.family = m.architecture;
    return true;
}

namespace
{
    // capture parametrique (.pnam) ; nullptr si le fichier est une capture NAM ordinaire
    std::shared_ptr<CaptureData> loadParametric (const juce::File& f)
    {
        const auto text = f.loadFileAsString();
        const int k = text.indexOf ("\"architecture\"");
        bool parametric = f.hasFileExtension ("pnam");
        if (! parametric && k >= 0)
        {
            const int a = text.indexOfChar (text.indexOfChar (k, ':'), '"');
            parametric = nhp::Model::isParametric (text.substring (a + 1, text.indexOfChar (a + 1, '"')).toStdString());
        }
        if (! parametric) return nullptr;
        auto data = std::make_shared<CaptureData>();
        data->model = nhp::Model::parse (text.toStdString());
        data->id = nextDataId++;
        const auto& model = *data->model;
        auto& m = data->meta;
        m.path = f.getFullPathName();
        m.fileName = f.getFileNameWithoutExtension();
        m.fileKB = (double) f.getSize() / 1024.0;
        m.sampleRate = model.sampleRate;
        m.architecture = "HyperA2"; m.family = "A2"; m.isA2 = true; m.parametric = true;
        m.breakpoints = model.breakpoints;
        m.slimmable = ! m.breakpoints.empty();
        if (! m.slimmable) m.variant = model.channels.front() == 3 ? "Lite" : "Full";
        if (! model.metadata.empty()) readMetaJson (nlohmann::json::parse (model.metadata), m);
        m.controls = makeControls (model.params);
        // retard et polarite : plus grande taille, reglages de depart
        std::vector<float> v;
        for (const auto& p : model.params) v.push_back ((float) p.def);
        auto voice = nhp::Voice::create (data->model, (int) model.channels.size() - 1, v.data());
        auto dsp = voice->makePhase();
        dsp->SetPrewarmOnReset (true);
        dsp->Reset (m.sampleRate, 256);
        measureLatency (*dsp, m.sampleRate, m);
        return data;
    }
}

std::shared_ptr<CaptureData> CaptureBuilder::load (const juce::File& f, juce::String& error)
{
    if (! f.existsAsFile()) { error = "File not found: " + f.getFileName(); return nullptr; }
    if (! isCaptureFile (f)) { error = "Not a .nam capture: " + f.getFileName(); return nullptr; }
    try
    {
        if (auto p = loadParametric (f)) return p;
        auto cfg = std::make_shared<nam::dspData>();
        nam::DspLoadOptions opt; opt.prewarm = false;
        auto dsp = nam::get_dsp (std::filesystem::u8path (f.getFullPathName().toStdString()), *cfg, opt);
        if (dsp == nullptr) { error = "Could not read " + f.getFileName(); return nullptr; }
        if (dsp->NumInputChannels() != 1 || dsp->NumOutputChannels() != 1)
        {
            error = "Capture must be mono in / mono out: " + f.getFileName();
            return nullptr;
        }
        auto data = std::make_shared<CaptureData>();
        auto& m = data->meta;
        m.path = f.getFullPathName();
        m.fileName = f.getFileNameWithoutExtension();
        m.fileKB = (double) f.getSize() / 1024.0;
        m.sampleRate = cfg->expected_sample_rate > 0 ? cfg->expected_sample_rate : 48000.0;
        classify (juce::String (cfg->architecture), cfg->config, m);
        readMetaJson (cfg->metadata, m);
        if (auto* s = dynamic_cast<nam::SlimmableModel*> (dsp.get()))
        {
            m.slimmable = true;
            const auto bp = s->GetSlimmableSizeBreakpoints();
            if (! bp.empty()) m.breakpoints = bp;
            s->SetSlimmableSize (1.0);               // mesure sur la plus grande taille
        }
        dsp->SetPrewarmOnReset (true);
        dsp->Reset (m.sampleRate, 256);
        measureLatency (*dsp, m.sampleRate, m);
        data->config = cfg;
        data->id = nextDataId++;
        return data;
    }
    catch (const std::exception& e) { error = juce::String (e.what()); }
    catch (...) { error = "Unknown error"; }
    if (error.isEmpty()) error = "Could not read " + f.getFileName();
    else error = f.getFileName() + ": " + error;
    return nullptr;
}

std::unique_ptr<CaptureVoice> CaptureBuilder::build (const CaptureData& d, double hostRate, int maxBlock,
                                                     int osFactor, double size, const float* controls, juce::String& error)
{
    try
    {
        const auto& m = d.meta;
        const double modelRate = m.sampleRate > 0 ? m.sampleRate : 48000.0;
        osFactor = (osFactor == 2 || osFactor == 4) && m.phaseSafe ? osFactor : 1;

        std::unique_ptr<CaptureVoice> v (new CaptureVoice());
        v->impl = std::make_unique<CaptureVoice::Impl> (modelRate);
        v->osFactor = osFactor;
        v->size = size;
        v->maxBlock = juce::jmax (16, maxBlock);
        v->impl->resample = std::abs (hostRate - modelRate) > 0.5;
        // bloc maximal vu par la capture (a sa frequence), arrondi, avec marge pour le reechantillonneur
        const int inner = (int) std::ceil ((double) v->maxBlock * modelRate / hostRate) + 64;
        v->maxInner = inner;
        const int perPhase = inner;                     // chaque phase recoit inner echantillons (inner * os / os)

        v->dataId = d.id;
        if (d.model != nullptr)
        {
            v->controls = m.controls;
            for (const auto& c : m.controls)
            {
                v->fileValues.push_back (controls != nullptr && c.slot >= 0 ? c.toFile (controls[c.slot]) : (float) c.def);
                if (c.slot >= capBass && c.slot <= capTreble) v->ownBands |= 1 << (c.slot - capBass);
            }
            int sub = (int) m.breakpoints.size();       // meme regle que NAM Core : premiere taille au-dessus de « size »
            for (size_t i = 0; i < m.breakpoints.size(); ++i) if (size < m.breakpoints[i]) { sub = (int) i; break; }
            v->param = nhp::Voice::create (d.model, sub, v->fileValues.data());
        }
        for (int p = 0; p < osFactor; ++p)
        {
            if (v->param != nullptr)
            {
                auto dsp = v->param->makePhase();
                dsp->SetPrewarmOnReset (true);
                dsp->Reset (modelRate, perPhase);
                v->phases.push_back (std::move (dsp));
                continue;
            }
            nam::dspData copy = *static_cast<const nam::dspData*> (d.config.get());   // get_dsp() consomme les poids
            nam::DspLoadOptions opt; opt.prewarm = false;
            auto dsp = nam::get_dsp (copy, opt);
            if (dsp == nullptr) { error = "Could not build the model"; return nullptr; }
            if (auto* s = dynamic_cast<nam::SlimmableModel*> (dsp.get())) s->SetSlimmableSize (size);
            dsp->SetPrewarmOnReset (true);
            dsp->Reset (modelRate, perPhase);           // prechauffage (etat du reseau stable, aucun clic)
            v->phases.push_back (std::move (dsp));
        }
        v->impl->os.prepare (osFactor, inner);
        if (osFactor > 1)
        {
            v->impl->phaseIn.assign ((size_t) osFactor, std::vector<float> ((size_t) perPhase, 0.0f));
            v->impl->phaseOut.assign ((size_t) osFactor, std::vector<float> ((size_t) perPhase, 0.0f));
            // le filtre demi-bande demarre a froid : on le fait tourner sur du silence avant usage
            std::vector<float> z ((size_t) inner, 0.0f), o ((size_t) inner, 0.0f);
            for (int k = 0; k < 4; ++k) v->runModel (std::array<float*, 1> { z.data() }.data(), std::array<float*, 1> { o.data() }.data(), juce::jmin (inner, 256));
        }
        v->impl->scratchIn.assign ((size_t) v->maxBlock, 0.0f);
        auto* raw = v.get();
        v->impl->innerFn = [raw] (float** a, float** b, int n) { raw->runModel (a, b, n); };
        if (v->impl->resample)
        {
            // pre-remplit avec du silence, en lisant « latence » echantillons (jusqu'a ~70 a 192 kHz) dans un tampon de la
            // taille du bloc : avec des blocs plus petits (<= 64), il lisait au-dela et envoyait des valeurs aberrantes
            // dans la capture. 512 au moins ; sans effet sur la latence ni sur la suite (ProcessBlock suit la taille reelle).
            v->impl->resampler.Reset (hostRate, juce::jmax (512, v->maxBlock));
            v->resLatency = v->impl->resampler.GetLatency();
        }
        v->modelDelay = m.latencyMeasured ? (int) std::lround (m.latency * hostRate / modelRate) : 0;
        v->inv = m.latencyMeasured && m.inverted;
        return v;
    }
    catch (const std::exception& e) { error = juce::String (e.what()); }
    catch (...) { error = "Unknown error while building the model"; }
    return nullptr;
}
