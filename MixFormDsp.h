#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>

// ============================================================================
// MixForm (inspire de MIXFIT) : mise en forme du son de sortie d'Ampire, place apres l'ampli (apres OUTPUT).
//   RIG IN (gain) -> PICK (attaque) -> TIGHTNESS (grave) -> SUB / DEPTH / FOCUS / EDGE / SPARKLE / AIR
//   -> CHARACTER (Vintage .. Modern) -> LOW CUT / HIGH CUT (12 ou 48 dB/oct) -> RIG OUT (gain) -> SOFT CLIP
// Tout est mono (Ampire est mono avant la sortie stereo). ON : contournement en fondu.
// ============================================================================
namespace mixform
{
    // identifiants des parametres (APVTS d'Ampire)
    static constexpr const char* kOn = "mf_on";
    static constexpr const char* kInGain = "mf_in", * kPick = "mf_pick", * kTight = "mf_tight";
    static constexpr const char* kSub = "mf_sub", * kDepth = "mf_depth", * kFocus = "mf_focus", * kEdge = "mf_edge",
                               * kSparkle = "mf_sparkle", * kAir = "mf_air", * kChar = "mf_char";
    static constexpr const char* kLowCut = "mf_lowcut", * kLowSlope = "mf_lowslope", * kHighCut = "mf_highcut", * kHighSlope = "mf_highslope";
    static constexpr const char* kOutGain = "mf_out", * kClip = "mf_clip";

    inline void addParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p)
    {
        using namespace juce;
        auto db = AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return String (v, 1); });
        auto hz = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                  { return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String ((int) std::lround (v)) + " Hz"; });
        p.push_back (std::make_unique<AudioParameterBool>  (ParameterID { kOn, 1 }, "MixForm on", false));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { kInGain, 1 }, "MixForm rig in", NormalisableRange<float> (-18.0f, 18.0f), 0.0f, db));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { kPick, 1 }, "MixForm pick", NormalisableRange<float> (-6.0f, 6.0f), 0.0f, db));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { kTight, 1 }, "MixForm tightness", NormalisableRange<float> (-6.0f, 6.0f), 0.0f, db));
        const char* ids[] = { kSub, kDepth, kFocus, kEdge, kSparkle, kAir };
        const char* names[] = { "MixForm sub", "MixForm depth", "MixForm focus", "MixForm edge", "MixForm sparkle", "MixForm air" };
        for (int i = 0; i < 6; ++i)
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { ids[i], 1 }, names[i], NormalisableRange<float> (-6.0f, 6.0f), 0.0f, db));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { kChar, 1 }, "MixForm character", NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
            { return std::abs (v) < 0.02f ? String ("Neutral") : (v < 0 ? "Vintage " : "Modern ") + String ((int) std::lround (std::abs (v) * 100.0f)) + " %"; })));
        NormalisableRange<float> lowR (10.0f, 500.0f); lowR.setSkewForCentre (70.0f);
        NormalisableRange<float> highR (2000.0f, 20000.0f); highR.setSkewForCentre (6500.0f);
        p.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { kLowCut, 1 }, "MixForm low cut", lowR, 10.0f, hz));
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { kLowSlope, 1 }, "MixForm low cut slope", StringArray { "12 dB/oct", "48 dB/oct" }, 1));
        p.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { kHighCut, 1 }, "MixForm high cut", highR, 20000.0f, hz));
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { kHighSlope, 1 }, "MixForm high cut slope", StringArray { "12 dB/oct", "48 dB/oct" }, 1));
        p.push_back (std::make_unique<AudioParameterFloat>  (ParameterID { kOutGain, 1 }, "MixForm rig out", NormalisableRange<float> (-18.0f, 18.0f), 0.0f, db));
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { kClip, 1 }, "MixForm soft clip", StringArray { "Off", "Clean", "Tape A", "Tape B" }, 0));
    }

    struct Bq
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        inline double run (double x) noexcept { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        void reset() { z1 = z2 = 0; }
        void flat() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
        void set (double c0, double c1, double c2, double d0, double d1, double d2) { b0 = c0 / d0; b1 = c1 / d0; b2 = c2 / d0; a1 = d1 / d0; a2 = d2 / d0; }
        void peak (double fc, double q, double db, double sr)
        {
            if (std::abs (db) < 0.01) { flat(); return; }
            const double A = std::pow (10.0, db / 40.0), w = juce::MathConstants<double>::twoPi * std::min (fc, sr * 0.45) / sr;
            const double al = std::sin (w) / (2.0 * q), cw = std::cos (w);
            set (1 + al * A, -2 * cw, 1 - al * A, 1 + al / A, -2 * cw, 1 - al / A);
        }
        void shelf (double fc, double db, bool high, double sr)
        {
            if (std::abs (db) < 0.01) { flat(); return; }
            const double A = std::pow (10.0, db / 40.0), w = juce::MathConstants<double>::twoPi * std::min (fc, sr * 0.45) / sr;
            const double cw = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), s = 2.0 * std::sqrt (A) * al;
            if (high) set (A * ((A + 1) + (A - 1) * cw + s), -2 * A * ((A - 1) + (A + 1) * cw), A * ((A + 1) + (A - 1) * cw - s),
                           (A + 1) - (A - 1) * cw + s, 2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - s);
            else      set (A * ((A + 1) - (A - 1) * cw + s), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - s),
                           (A + 1) + (A - 1) * cw + s, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - s);
        }
        void hp (double fc, double q, double sr)
        {
            const double w = juce::MathConstants<double>::twoPi * fc / sr, cw = std::cos (w), al = std::sin (w) / (2.0 * q);
            set ((1 + cw) * 0.5, -(1 + cw), (1 + cw) * 0.5, 1 + al, -2 * cw, 1 - al);
        }
        void lp (double fc, double q, double sr)
        {
            const double w = juce::MathConstants<double>::twoPi * std::min (fc, sr * 0.45) / sr, cw = std::cos (w), al = std::sin (w) / (2.0 * q);
            set ((1 - cw) * 0.5, 1 - cw, (1 - cw) * 0.5, 1 + al, -2 * cw, 1 - al);
        }
    };

    class Processor
    {
    public:
        void attach (juce::AudioProcessorValueTreeState& s)
        {
            auto P = [&s] (const char* id) { return s.getRawParameterValue (id); };
            pOn = P (kOn); pIn = P (kInGain); pPick = P (kPick); pTight = P (kTight);
            pBand[0] = P (kSub); pBand[1] = P (kDepth); pBand[2] = P (kFocus); pBand[3] = P (kEdge); pBand[4] = P (kSparkle); pBand[5] = P (kAir);
            pChar = P (kChar); pLow = P (kLowCut); pLowSlope = P (kLowSlope); pHigh = P (kHighCut); pHighSlope = P (kHighSlope);
            pOut = P (kOutGain); pClip = P (kClip);
        }

        // v1.3.7 : tout MixForm tourne en sureechantillonnage x4 (IIR demi-bande polyphase, latence < 2 echantillons)
        //          pour que les exciters SUB / AIR, CHARACTER Vintage et le SOFT CLIP ne replient plus d'harmoniques dans l'audible.
        void prepare (double sampleRate)
        {
            baseSr = sampleRate > 0 ? sampleRate : 48000.0;
            sr = 4.0 * baseSr;
            os = std::make_unique<juce::dsp::Oversampling<float>> (1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
            os->initProcessing ((size_t) kChunk);
            reset();
            mix = pOn != nullptr && pOn->load() > 0.5f ? 1.0f : 0.0f;
            gIn = gOut = 1.0f;
            fastA = coef (0.0005); fastR = coef (0.020); slowA = coef (0.015); slowR = coef (0.080);
            exLowLp.lp (150.0, 0.7071, sr); exHighHp.hp (6000.0, 0.7071, sr);
            tapeLp.lp (13000.0, 0.7071, sr); tapeBump.peak (90.0, 0.9, 1.5, sr);
            dcR = 1.0 - juce::MathConstants<double>::twoPi * 5.0 / sr;
            smA = 1.0 - std::exp (-(double) kUpd / (0.02 * sr));            // reglages lisses sur ~20 ms
            xfStep = 1.0 / (0.010 * sr);                                     // fondu de 10 ms au changement de pente
            update (true);
        }

        void reset()
        {
            for (auto* b : { &tight, &sub, &depth, &focus, &edge, &sparkle, &air, &chLow, &chMid, &chHigh, &exLowLp, &exHighHp, &tapeLp, &tapeBump }) b->reset();
            for (auto& b : lowCut) b.reset();
            for (auto& b : highCut) b.reset();
            for (auto& b : lowOld) b.reset();
            for (auto& b : highOld) b.reset();
            envF = envS = 0.0; dcX = dcY = 0.0; lowXf = highXf = 0.0;
            if (os != nullptr) os->reset();
        }

        // bloc mono, en place (appele apres OUTPUT d'Ampire)
        void process (float* x, int n) noexcept
        {
            const float target = pOn->load (std::memory_order_relaxed) > 0.5f ? 1.0f : 0.0f;
            if (target == 0.0f && mix <= 0.0f) return;          // contourne : aucun calcul
            if (mix <= 0.0f && os != nullptr) os->reset();      // remise en route : filtres du sureechantillonnage propres
            for (int done = 0; done < n; done += kChunk)
            {
                const int len = juce::jmin (kChunk, n - done);
                float* ch[1] = { x + done };
                juce::dsp::AudioBlock<float> blk (ch, 1, (size_t) len);
                auto up = os->processSamplesUp (blk);
                processOversampled (up.getChannelPointer (0), (int) up.getNumSamples(), target);
                os->processSamplesDown (blk);
            }
        }

    private:
        static constexpr int kChunk = 256, kUpd = 32;

        void processOversampled (float* x, int n, float target) noexcept
        {
            const float gi = juce::Decibels::decibelsToGain (pIn->load (std::memory_order_relaxed));
            const float go = juce::Decibels::decibelsToGain (pOut->load (std::memory_order_relaxed));
            const float pick = pPick->load (std::memory_order_relaxed);
            const int clip = (int) std::lround (pClip->load (std::memory_order_relaxed));
            const float subAmt = juce::jmax (0.0f, pBand[0]->load (std::memory_order_relaxed)) / 6.0f;
            const float airAmt = juce::jmax (0.0f, pBand[5]->load (std::memory_order_relaxed)) / 6.0f;
            const float vint = juce::jmax (0.0f, -pChar->load (std::memory_order_relaxed));
            const float step = (float) (1.0 / (0.02 * sr));      // fondu ON / OFF de 20 ms
            for (int i = 0; i < n; ++i)
            {
                if ((i % kUpd) == 0) update (false);             // coefficients mis a jour tous les 32 echantillons, reglages lisses
                gIn += 0.001f * (gi - gIn); gOut += 0.001f * (go - gOut);
                mix = target > mix ? juce::jmin (target, mix + step) : juce::jmax (target, mix - step);
                const double dry = x[i];
                double s = dry * gIn;
                // PICK : renforce ou adoucit l'attaque (enveloppe rapide / lente)
                const double a = std::abs (s);
                envF += (a > envF ? fastA : fastR) * (a - envF);
                envS += (a > envS ? slowA : slowR) * (a - envS);
                if (std::abs (pick) > 0.01f)
                {
                    const double tr = juce::jlimit (0.0, 1.0, envS > 1.0e-6 ? envF / envS - 1.0 : 0.0);
                    s *= std::pow (10.0, pick * tr / 20.0);
                }
                s = tight.run (s);
                // SUB : grave + harmoniques (exciter grave) quand on le monte
                s = sub.run (s);
                if (subAmt > 0.0f) { const double l = exLowLp.run (s); s += subAmt * 0.35 * (std::tanh (2.5 * l) - l); }
                s = depth.run (s); s = focus.run (s); s = edge.run (s); s = sparkle.run (s);
                // AIR : aigus + harmoniques (exciter aigu)
                s = air.run (s);
                if (airAmt > 0.0f) { const double h = exHighHp.run (s); s += airAmt * 0.6 * std::tanh (3.0 * h); }
                // CHARACTER
                s = chHigh.run (chMid.run (chLow.run (s)));
                if (vint > 0.0f) s = s + vint * 0.25 * (std::tanh (1.6 * s) / 1.6 - s);
                // coupe-bas / coupe-haut (fondu de 10 ms quand le nombre d'etages change : pente 12 / 48 dB ou mise en / hors service)
                s = runCut (lowCut, lowStages, lowOld, lowOldStages, lowXf, s);
                s = runCut (highCut, highStages, highOld, highOldStages, highXf, s);
                s *= gOut;
                // SOFT CLIP (Tape A / B : le terme pair cree un decalage continu, retire par un anti-DC a 5 Hz)
                if (clip == 1) s = std::tanh (s);
                else if (clip >= 2)
                {
                    s = clip == 2 ? tapeLp.run (std::tanh (1.15 * s + 0.08 * s * s) / 1.15)
                                  : tapeLp.run (tapeBump.run (std::tanh (1.8 * s + 0.15 * s * s) / 1.5));
                    const double d = s - dcX + dcR * dcY;
                    dcX = s; dcY = d; s = d;
                }
                x[i] = (float) (dry + mix * (s - dry));
            }
        }

        double runCut (Bq* f, int stages, Bq* old, int oldStages, double& xf, double s) noexcept
        {
            double y = s;
            for (int k = 0; k < stages; ++k) y = f[k].run (y);
            if (xf > 0.0)
            {
                double o = s;
                for (int k = 0; k < oldStages; ++k) o = old[k].run (o);
                y = o + (1.0 - xf) * (y - o);
                xf = juce::jmax (0.0, xf - xfStep);
            }
            return y;
        }

        double coef (double secs) const { return 1.0 - std::exp (-1.0 / (secs * sr)); }

        void update (bool force)
        {
            const float v[11] = { pTight->load(), pBand[0]->load(), pBand[1]->load(), pBand[2]->load(), pBand[3]->load(), pBand[4]->load(), pBand[5]->load(),
                                  pChar->load(), pLow->load(), pHigh->load(), (float) (pLowSlope->load() + 2.0f * pHighSlope->load()) };
            // v1.3.7 : reglages lisses (les frequences de coupure en echelle logarithmique) : plus de saut de coefficients
            for (int k = 0; k < 10; ++k)
            {
                if (force) { cur[k] = v[k]; continue; }
                if (k == 8 || k == 9) cur[k] *= std::pow ((double) v[k] / cur[k], smA);
                else cur[k] += smA * ((double) v[k] - cur[k]);
                if (std::abs (cur[k] - v[k]) < (k >= 8 ? 1.0e-3 * v[k] : 1.0e-4)) cur[k] = v[k];
            }
            auto changed = [&] (int k) { if (! force && std::abs (cur[k] - last[k]) < 1.0e-6) return false; last[k] = cur[k]; return true; };
            if (changed (0)) tight.shelf (140.0, -cur[0], false, sr);        // TIGHTNESS + : grave resserre
            if (changed (1)) sub.shelf (70.0, cur[1], false, sr);
            if (changed (2)) depth.peak (250.0, 0.9, cur[2], sr);
            if (changed (3)) focus.peak (800.0, 0.9, cur[3], sr);
            if (changed (4)) edge.peak (2500.0, 0.9, cur[4], sr);
            if (changed (5)) sparkle.shelf (5000.0, cur[5], true, sr);
            if (changed (6)) air.shelf (12000.0, cur[6], true, sr);
            if (changed (7))
            {
                const double c = cur[7];
                if (c < 0) { chLow.shelf (250.0, -2.0 * c, false, sr); chMid.flat(); chHigh.shelf (3000.0, 3.0 * c, true, sr); }   // vintage : chaud, aigus adoucis
                else { chLow.shelf (100.0, 1.5 * c, false, sr); chMid.peak (500.0, 0.7, -2.0 * c, sr); chHigh.shelf (6000.0, 2.5 * c, true, sr); }   // modern
            }
            const bool slopes = force || std::abs (v[10] - lastSlopes) > 0.5f;
            lastSlopes = v[10];
            if (changed (8) || slopes)
            {
                const int stages = (int) std::lround (pLowSlope->load()) == 1 ? 4 : 1;
                const int want = cur[8] > 10.5 ? stages : 0;
                if (! force && want != lowStages) startFade (lowCut, lowStages, lowOld, lowOldStages, lowXf);
                lowStages = want;
                setCut (lowCut, stages, cur[8], true);
            }
            if (changed (9) || slopes)
            {
                const int stages = (int) std::lround (pHighSlope->load()) == 1 ? 4 : 1;
                const int want = cur[9] < 19900.0 && cur[9] < baseSr * 0.45 ? stages : 0;
                if (! force && want != highStages) startFade (highCut, highStages, highOld, highOldStages, highXf);
                highStages = want;
                setCut (highCut, stages, cur[9], false);
            }
        }

        // garde l'ancienne chaine (filtres et etats) pour un fondu vers la nouvelle
        void startFade (Bq* f, int stages, Bq* old, int& oldStages, double& xf)
        {
            for (int k = 0; k < 4; ++k) old[k] = f[k];
            oldStages = stages;
            xf = 1.0;
            for (int k = 0; k < 4; ++k) f[k].reset();
        }

        void setCut (Bq* f, int stages, double fc, bool high)
        {
            static const double q8[4] = { 0.50980, 0.60134, 0.89998, 2.56292 };   // Butterworth ordre 8
            for (int k = 0; k < stages; ++k)
            {
                const double q = stages == 1 ? 0.70711 : q8[k];
                if (high) f[k].hp (fc, q, sr); else f[k].lp (fc, q, sr);
            }
        }

        double sr = 96000.0, baseSr = 48000.0;
        std::unique_ptr<juce::dsp::Oversampling<float>> os;
        std::atomic<float> *pOn = nullptr, *pIn = nullptr, *pPick = nullptr, *pTight = nullptr, *pBand[6] {}, *pChar = nullptr,
                           *pLow = nullptr, *pLowSlope = nullptr, *pHigh = nullptr, *pHighSlope = nullptr, *pOut = nullptr, *pClip = nullptr;
        Bq tight, sub, depth, focus, edge, sparkle, air, chLow, chMid, chHigh, exLowLp, exHighHp, tapeLp, tapeBump;
        Bq lowCut[4], highCut[4], lowOld[4], highOld[4];
        int lowStages = 0, highStages = 0, lowOldStages = 0, highOldStages = 0;
        double cur[10] {}, last[10] {};
        float lastSlopes = -1.0f;
        float mix = 0.0f, gIn = 1.0f, gOut = 1.0f;
        double envF = 0, envS = 0, fastA = 0, fastR = 0, slowA = 0, slowR = 0;
        double dcR = 0.9997, dcX = 0, dcY = 0, smA = 0.02, xfStep = 0.001, lowXf = 0, highXf = 0;
    };
}
