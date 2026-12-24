#include "ParametricA2.h"
#include "NAM/standard/a2/model.h"
#include "json.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

extern "C" {
#include "nam_a2full.h"
#include "nam_a2lite.h"
}

namespace nhp
{
namespace
{
    constexpr double kSmoothSeconds = 0.010;        // deux poles de 10 ms (comme les autres potards d'Ampire)
    constexpr double kSettleSeconds = 0.200;        // au-dela, les poids sont ceux de la cible, au bit pres
    constexpr double kMinGapSeconds = 0.004;        // au plus un calcul de poids toutes les 4 ms

    struct Dense                                    // y = A x + b ; A rangee par colonnes (somme de colonnes : vectorisable)
    {
        int in = 0, out = 0;
        std::vector<float> a, b;
        void run (const float* x, float* y) const noexcept
        {
            std::memcpy (y, b.data(), sizeof (float) * (size_t) out);
            for (int j = 0; j < in; ++j)
            {
                const float v = x[j];
                const float* col = a.data() + (size_t) j * (size_t) out;
                for (int i = 0; i < out; ++i) y[i] += v * col[i];
            }
        }
    };
    struct Delta { bool lowRank = false; int offset = 0, numel = 0, rank = 0, rows = 0, cols = 0; };
    struct Sub
    {
        int channels = 0, inputs = 0, outputs = 0, widest = 0;
        std::vector<float> base, anchor;
        std::vector<Dense> layers;                  // couches cachees puis couche finale
        std::vector<Delta> deltas;
        float slope = 0.01f;
    };

    class ModelImpl : public Model
    {
    public:
        std::vector<Sub> subs;
    };

    [[noreturn]] void fail (const std::string& why) { throw std::runtime_error (why); }

    int intOf (const nlohmann::json& j, const char* key, int def = -1)
    {
        const auto it = j.find (key);
        return it != j.end() && it->is_number() ? it->get<int>() : def;
    }

    std::vector<Param> readParams (const nlohmann::json& list)
    {
        if (! list.is_array() || list.empty()) fail ("this parametric capture has no control");
        std::vector<Param> out;
        for (const auto& p : list)
        {
            Param q;
            q.name = p.value ("name", std::string ("Control"));
            q.isSwitch = p.value ("type", std::string ("continuous")) == "switch";
            q.lo = p.at ("min").get<double>(); q.hi = p.at ("max").get<double>(); q.def = p.at ("default").get<double>();
            if (q.isSwitch)
            {
                if (const auto it = p.find ("options"); it != p.end() && it->is_array())
                    for (const auto& o : *it) q.options.push_back (o.is_object() ? o.value ("name", std::string ("?")) : o.get<std::string>());
                else if (const auto en = p.find ("enum_names"); en != p.end() && en->is_array())
                    for (const auto& o : *en) q.options.push_back (o.get<std::string>());
                if (q.options.size() < 2) fail ("unreadable switch \"" + q.name + "\"");
                q.def = std::min (std::max (q.def, 0.0), (double) q.options.size() - 1.0);
            }
            else if (! (q.hi > q.lo)) fail ("unreadable control \"" + q.name + "\"");
            out.push_back (std::move (q));
        }
        return out;
    }

    bool sameParams (const std::vector<Param>& a, const std::vector<Param>& b)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (a[i].name != b[i].name || a[i].isSwitch != b[i].isSwitch || a[i].lo != b[i].lo || a[i].hi != b[i].hi
                || a[i].options != b[i].options) return false;
        return true;
    }

    Sub readSub (const nlohmann::json& cfg, const std::vector<Param>& params, const float* w, size_t count, size_t baseCount)
    {
        Sub s;
        if (! nam::a2::is_a2_shape (cfg, &s.channels)) fail ("only parametric captures based on NAM A2 are supported");
        const auto& hn = cfg.at ("hypernet");
        const auto act = hn.value ("activation", nlohmann::json ("LeakyReLU"));
        const auto actName = act.is_string() ? act.get<std::string>() : act.is_object() ? act.value ("type", act.value ("name", std::string())) : std::string();
        if (actName == "LeakyReLU") s.slope = act.is_object() ? act.value ("negative_slope", 0.01f) : 0.01f;
        else if (actName == "ReLU") s.slope = 0.0f;
        else fail ("unsupported parametric capture (activation " + actName + ")");

        if (baseCount == 0 || baseCount > count) fail ("damaged file (weights)");
        s.base.assign (w, w + baseCount);
        size_t at = baseCount;
        auto need = [&] (size_t n) { if (n > count - at) fail ("damaged file (weights)"); const float* p = w + at; at += n; return p; };

        for (const auto& p : params) s.inputs += p.isSwitch ? (int) p.options.size() : 1;
        for (const auto& e : hn.at ("delta_map"))
        {
            Delta d;
            d.offset = intOf (e, "export_offset"); d.numel = intOf (e, "numel");
            const auto mode = e.value ("mode", std::string ("full"));
            if (mode == "low_rank")
            {
                d.lowRank = true;
                d.rank = intOf (e, "rank"); d.rows = intOf (e, "out_features"); d.cols = intOf (e, "rest_features");
                if (d.rank < 1 || d.rows < 1 || d.cols < 1 || (long long) d.rows * d.cols != d.numel) fail ("damaged file (corrections)");
                s.outputs += d.rank * (d.rows + d.cols);
            }
            else if (mode == "full") s.outputs += d.numel;
            else fail ("unsupported parametric capture (" + mode + ")");
            if (d.offset < 0 || d.numel < 1 || (size_t) d.offset + (size_t) d.numel > baseCount) fail ("damaged file (corrections)");
            s.deltas.push_back (d);
        }
        if (s.outputs < 1) fail ("damaged file (corrections)");

        auto dense = [&] (int in, int out)
        {
            Dense l; l.in = in; l.out = out;
            const float* a = need ((size_t) in * (size_t) out);      // fichier : ligne par ligne
            l.a.resize ((size_t) in * (size_t) out);
            for (int i = 0; i < out; ++i) for (int j = 0; j < in; ++j) l.a[(size_t) j * (size_t) out + (size_t) i] = a[(size_t) i * (size_t) in + (size_t) j];
            const float* b = need ((size_t) out);
            l.b.assign (b, b + out);
            s.widest = std::max ({ s.widest, in, out });
            return l;
        };
        int in = s.inputs;
        for (const auto& h : hn.at ("hidden_sizes")) { const int n = h.get<int>(); if (n < 1 || n > 65536) fail ("damaged file (weights)"); s.layers.push_back (dense (in, n)); in = n; }
        s.layers.push_back (dense (in, s.outputs));
        const float* an = need ((size_t) s.outputs);
        s.anchor.assign (an, an + s.outputs);
        if (at != count) fail ("damaged file (weights)");
        return s;
    }

    // ---- moteur : Lite (3 canaux) et Full (8 canaux) ont la meme interface sous deux noms
    struct Lite
    {
        using Instance = nam_a2lite_t; using Weights = nam_a2lite_weights_t; using State = nam_a2lite_state_t;
        static constexpr int kMaxFrames = NAM_A2LITE_MAX_BUFFER_SIZE, kPrewarm = NAM_A2LITE_PREWARM_SAMPLES;
        static constexpr auto init = nam_a2lite_init; static constexpr auto process = nam_a2lite_process;
        static constexpr auto load = nam_a2lite_load_weights; static constexpr auto prewarm = nam_a2lite_prewarm_constant;
    };
    struct Full
    {
        using Instance = nam_a2full_t; using Weights = nam_a2full_weights_t; using State = nam_a2full_state_t;
        static constexpr int kMaxFrames = NAM_A2FULL_MAX_BUFFER_SIZE, kPrewarm = NAM_A2FULL_PREWARM_SAMPLES;
        static constexpr auto init = nam_a2full_init; static constexpr auto process = nam_a2full_process;
        static constexpr auto load = nam_a2full_load_weights; static constexpr auto prewarm = nam_a2full_prewarm_constant;
    };

    template <class E>
    class Phase : public nam::DSP
    {
    public:
        Phase (const typename E::Weights* w, double rate)
            : nam::DSP (1, 1, rate), state (std::make_unique<typename E::State>()), inst (std::make_unique<typename E::Instance>())
        {
            E::init (inst.get(), w, state.get());
        }
        void process (NAM_SAMPLE** in, NAM_SAMPLE** out, const int n) override
        {
            for (int done = 0; done < n;)
            {
                const int m = std::min (n - done, E::kMaxFrames);
                const float* i[1] = { in[0] + done };
                float* o[1] = { out[0] + done };
                E::process (inst.get(), i, o, m);
                done += m;
            }
        }
        int GetPrewarmSamples() override { return E::kPrewarm; }
        void prewarm() override { E::prewarm (inst.get(), 0.0f); }
    private:
        std::unique_ptr<typename E::State> state;
        std::unique_ptr<typename E::Instance> inst;
    };

    template <class E>
    class VoiceImpl : public Voice
    {
        using W = typename E::Weights;
        static constexpr size_t kFloats = sizeof (W) / sizeof (float);     // la structure ne contient que des float
        static_assert (sizeof (W) % sizeof (float) == 0, "poids A2 : structure de float attendue");
    public:
        VoiceImpl (std::shared_ptr<const ModelImpl> m, int sub, const float* v)
            : model (std::move (m)), s (model->subs[(size_t) sub]),
              live (std::make_unique<W>()), mid (std::make_unique<W>()), target (std::make_unique<W>())
        {
            x.assign ((size_t) std::max (s.widest, s.inputs), 0.0f);
            y.assign ((size_t) std::max (s.widest, s.outputs), 0.0f);
            flat = s.base;
            values.assign (model->params.size(), 0.0f);
            const double rate = model->sampleRate;
            coef = (float) (1.0 - std::exp (-(double) kStep / (kSmoothSeconds * rate)));
            settle = (int) (kSettleSeconds * rate);
            minGap = (int) (kMinGapSeconds * rate);
            sinceEval = minGap;
            // verification unique : le nombre de poids est celui que le moteur attend
            if (E::load (target.get(), s.base.data(), (int) s.base.size()) != 0) fail ("damaged file (A2 weights)");
            std::copy_n (v, values.size(), values.begin());
            evaluate();
            *live = *mid = *target;
        }
        std::unique_ptr<nam::DSP> makePhase() override { return std::make_unique<Phase<E>> (live.get(), model->sampleRate); }
        bool moving() const noexcept override { return left > 0; }

        void setTarget (const float* v) noexcept override
        {
            if (sinceEval < minGap || std::equal (values.begin(), values.end(), v)) return;   // trop tot : repris au bloc suivant
            std::copy_n (v, values.size(), values.begin());
            evaluate();
            left = settle;
            sinceEval = 0;
        }

        void advance (int n) noexcept override
        {
            sinceEval = std::min (sinceEval + n, minGap);
            if (left <= 0) return;
            left -= n;
            if (left <= 0) { *live = *mid = *target; return; }
            float* a = reinterpret_cast<float*> (mid.get());
            float* b = reinterpret_cast<float*> (live.get());
            const float* t = reinterpret_cast<const float*> (target.get());
            const float k = n == kStep ? coef : 1.0f - std::pow (1.0f - coef, (float) n / (float) kStep);
            for (size_t i = 0; i < kFloats; ++i) { a[i] += k * (t[i] - a[i]); b[i] += k * (a[i] - b[i]); }
        }

    private:
        // positions des potards -> poids A2 (aucune allocation)
        void evaluate() noexcept
        {
            int n = 0;
            for (size_t i = 0; i < values.size(); ++i)
            {
                const auto& p = model->params[i];
                if (p.isSwitch)
                {
                    const int opts = (int) p.options.size(), sel = std::min (std::max ((int) std::lround (values[i]), 0), opts - 1);
                    for (int k = 0; k < opts; ++k) x[(size_t) n++] = k == sel ? 1.0f : 0.0f;
                }
                else
                {
                    const double t = (std::min (std::max ((double) values[i], p.lo), p.hi) - p.lo) / (p.hi - p.lo);
                    x[(size_t) n++] = (float) (2.0 * t - 1.0);
                }
            }
            for (size_t l = 0; l < s.layers.size(); ++l)
            {
                s.layers[l].run (x.data(), y.data());
                if (l + 1 < s.layers.size())
                    for (int i = 0; i < s.layers[l].out; ++i) x[(size_t) i] = y[(size_t) i] > 0.0f ? y[(size_t) i] : s.slope * y[(size_t) i];
            }
            std::copy (s.base.begin(), s.base.end(), flat.begin());
            size_t at = 0;
            for (const auto& d : s.deltas)
            {
                float* dst = flat.data() + d.offset;
                if (! d.lowRank) { for (int i = 0; i < d.numel; ++i) dst[i] += y[at + (size_t) i]; at += (size_t) d.numel; continue; }
                float* u = y.data() + at;  const float* ua = s.anchor.data() + at;  at += (size_t) (d.rows * d.rank);
                float* v = y.data() + at;  const float* va = s.anchor.data() + at;  at += (size_t) (d.rank * d.cols);
                for (int i = 0; i < d.rows * d.rank; ++i) u[i] += ua[i];
                for (int i = 0; i < d.rank * d.cols; ++i) v[i] += va[i];
                for (int r = 0; r < d.rows; ++r)
                    for (int k = 0; k < d.rank; ++k)
                    {
                        const float c = u[r * d.rank + k];
                        const float* vr = v + k * d.cols;
                        float* row = dst + r * d.cols;
                        for (int q = 0; q < d.cols; ++q) row[q] += c * vr[q];
                    }
            }
            E::load (target.get(), flat.data(), (int) flat.size());
        }

        std::shared_ptr<const ModelImpl> model;
        const Sub& s;
        std::unique_ptr<W> live, mid, target;
        std::vector<float> x, y, flat, values;
        float coef = 0.03f;
        int settle = 0, left = 0, minGap = 0, sinceEval = 0;
    };
}

bool Model::isParametric (const std::string& a)
{
    return a == "ParametricSlimmableContainer" || a == "HyperA2" || a == "HyperWaveNet" || a == "ParametricWaveNet" || a == "ParametricLSTM"
           || a == "ConcatWaveNet" || a == "FiLMWaveNet";
}

std::shared_ptr<const Model> Model::parse (const std::string& text)
{
    try
    {
        const auto j = nlohmann::json::parse (text);
        if (! j.is_object() || ! j.contains ("architecture")) fail ("unsupported parametric format (HyperA2 .pnam expected)");
        const auto arch = j.at ("architecture").get<std::string>();
        if (arch != "ParametricSlimmableContainer" && arch != "HyperA2" && arch != "HyperWaveNet")
            fail ("unsupported parametric format (" + arch + ")");
        auto m = std::make_shared<ModelImpl>();
        if (const auto it = j.find ("sample_rate"); it != j.end() && it->is_number() && it->get<double>() > 0.0) m->sampleRate = it->get<double>();
        if (const auto it = j.find ("metadata"); it != j.end() && it->is_object()) m->metadata = it->dump();
        const auto w = j.at ("weights").get<std::vector<float>>();
        for (float v : w) if (! std::isfinite (v)) fail ("damaged file (weights)");
        const auto& cfg = j.at ("config");

        auto addSub = [&] (const nlohmann::json& c, size_t offset, size_t count, long long baseCount)
        {
            if (offset > w.size() || count > w.size() - offset) fail ("damaged file (weights)");
            auto ps = readParams (c.at ("params"));
            if (m->subs.empty()) m->params = std::move (ps);
            else if (! sameParams (m->params, ps)) fail ("unsupported parametric capture (sizes with different controls)");
            int ch = 0;
            if (baseCount <= 0 && nam::a2::is_a2_shape (c, &ch))      // HyperWaveNet seul : nombre de poids A2 deduit de la forme
                baseCount = 156 * ch * ch + 23 * (ch + ch + ch * ch + ch) + ch + 16 * ch + 1 + 1;
            m->subs.push_back (readSub (c, m->params, w.data() + offset, count, (size_t) std::max (0LL, baseCount)));
            m->channels.push_back (m->subs.back().channels);
        };

        if (arch == "HyperWaveNet") addSub (cfg, 0, w.size(), 0);
        else
        {
            const auto& list = cfg.at ("submodels");
            if (! list.is_array() || list.empty()) fail ("damaged file (no model)");
            for (size_t i = 0; i < list.size(); ++i)
            {
                const auto& e = list[i];
                if (e.value ("architecture", std::string()) != "HyperWaveNet") fail ("unsupported parametric format (" + e.value ("architecture", std::string ("?")) + ")");
                addSub (e.at ("config"), e.at ("weight_offset").get<size_t>(), e.at ("weight_count").get<size_t>(), e.at ("base_weight_count").get<long long>());
                if (i + 1 < list.size()) m->breakpoints.push_back (e.value ("max_value", 1.0));
            }
        }
        return m;
    }
    catch (const nlohmann::json::exception&) { fail ("damaged or unsupported parametric file"); }
}

std::unique_ptr<Voice> Voice::create (std::shared_ptr<const Model> model, int sub, const float* values)
{
    auto m = std::static_pointer_cast<const ModelImpl> (model);
    sub = std::min (std::max (sub, 0), (int) m->subs.size() - 1);
    if (m->subs[(size_t) sub].channels == 3) return std::make_unique<VoiceImpl<Lite>> (m, sub, values);
    return std::make_unique<VoiceImpl<Full>> (m, sub, values);
}
} // namespace nhp
