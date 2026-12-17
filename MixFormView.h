// ============================================================================
// Panneau MixForm (6 dec. 2026) : design du MixForm autonome valide le 27 nov. 2026 (facade noire, RIG IN / CHARACTER /
// RIG OUT, accents ambre, inverseurs photo, boutons SOFT CLIP a lentilles, touche ON), avec le potard MixForm_4 (Knobsmith).
// Meme cadre que Capture Library / TONE3000 : (40, 36) - (1454, 558) dans le repere de la maquette 1494 x 598,
// meme croix de fermeture, Echap ou clic hors du cadre pour fermer.
// Repere de dessin : visuel MixForm (2108 x 1054) recadre en y sur [72, 913] et mis a l'echelle K = 522 / 841
// (voir tools/mixform/mixform_panel_art.py qui fabrique le fond).
// Fluidite : chaque commande est un composant qui ne redessine que lui-meme ; le fond (texte, graduations) est
// une image en cache construite a l'ouverture et apres un changement de taille (jamais dans paint).
// Potards : nh::Knob (calques qui tournent en direct + flou de mouvement), plus de filmstrip de 128 images.
// Inclus par PluginEditor.cpp apres LibraryView.h (utilise le namespace lv).
// ============================================================================
#include "MixFormDsp.h"
#include "NHKnob.h"

namespace mfv
{
    constexpr float kY0 = 72.0f, kK = 522.0f / 841.0f;                      // recadrage du visuel MixForm
    constexpr float kOX = 40.0f + (1414.0f - 2108.0f * kK) * 0.5f;          // origine x du visuel dans la maquette
    inline juce::Point<float> mock (float x, float y) { return { kOX + x * kK, 36.0f + (y - kY0) * kK }; }
    const juce::Colour AMBER (236, 160, 40), WHITE (236, 236, 232), GREY (150, 150, 146), TICK (205, 205, 200);

    inline juce::Font font (int weight, float refSize)        // taille = celle du visuel (pixels de reference, comme PIL)
    {
        auto& f = MenuStyle::fonts();
        return juce::Font (juce::FontOptions (weight == 2 ? f.bold : weight == 1 ? f.med : f.reg).withHeight (refSize * 1.4f));
    }
    inline juce::Image img (const void* d, int s) { return juce::ImageCache::getFromMemory (d, s); }

    // ------------------------------------------------------------------ fader de niveau (RIG IN / RIG OUT)
    class Fader : public juce::Component
    {
    public:
        static constexpr float kMax = 155.0f, kMin = 770.0f, kCapW = 104.0f, kCapH = 40.0f, kPad = 14.0f;
        Fader (juce::RangedAudioParameter& p, juce::Image capImg)
            : param (p), cap (std::move (capImg)), att (p, [this] (float v) { value = param.convertTo0to1 (v); repaint(); }, nullptr)
        { att.sendInitialUpdate(); }
        float ref = 1.0f;                                       // pixels locaux par unite du visuel
        void paint (juce::Graphics& g) override
        {
            const float top = kMax - (kCapH * 0.5f + kPad);
            const float cy = (kMin + (kMax - kMin) * value - top) * ref;
            const float w = (kCapW + 2 * kPad) * ref, h = (kCapH + 2 * kPad) * ref;
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (cap, juce::Rectangle<float> ((getWidth() - w) * 0.5f, cy - h * 0.5f, w, h));
        }
        void mouseDown (const juce::MouseEvent& e) override { drag = true; lastY = e.position.y; att.beginGesture(); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! drag) return;
            const float travel = (kMin - kMax) * ref * (e.mods.isShiftDown() ? 5.0f : 1.0f);
            const float dy = e.position.y - lastY; lastY = e.position.y;
            set (value - dy / juce::jmax (1.0f, travel), true);
        }
        void mouseUp (const juce::MouseEvent&) override { if (drag) att.endGesture(); drag = false; }
        void mouseDoubleClick (const juce::MouseEvent&) override { set (param.getDefaultValue(), false); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        { set (value + (w.deltaY >= 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.005f : 0.025f), false); }
    private:
        void set (float v, bool gesture)
        {
            value = juce::jlimit (0.0f, 1.0f, v);
            const auto plain = param.convertFrom0to1 (value);
            if (gesture) att.setValueAsPartOfGesture (plain); else att.setValueAsCompleteGesture (plain);
            repaint();
        }
        juce::RangedAudioParameter& param;
        juce::Image cap;
        juce::ParameterAttachment att;
        float value = 0.5f, lastY = 0.0f;
        bool drag = false;
    };

    // ------------------------------------------------------------------ inverseur photo SLOPE (haut = 12, bas = 48 dB/oct)
    class Toggle : public juce::Component, private juce::Timer
    {
    public:
        Toggle (juce::RangedAudioParameter& p, juce::Image s)
            : param (p), strip (std::move (s)), att (p, [this] (float v)
              {
                  const bool d = v > 0.5f;
                  if (d != down) { down = d; mid = true; startTimer (55); }
                  repaint();
              }, nullptr)
        { att.sendInitialUpdate(); mid = false; stopTimer(); }
        bool isDown() const { return down; }
        std::function<void()> onChange;
        void paint (juce::Graphics& g) override
        {
            const int fh = strip.getHeight() / 3, frame = mid ? 1 : (down ? 2 : 0);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (strip, 0, 0, getWidth(), getHeight(), 0, frame * fh, strip.getWidth(), fh);
        }
        void mouseDown (const juce::MouseEvent& e) override { set (e.position.y > getHeight() * 0.5f); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (w.deltaY != 0.0f) set (w.deltaY < 0.0f); }
    private:
        void timerCallback() override { mid = false; stopTimer(); repaint(); if (onChange) onChange(); }
        void set (bool d) { if (d != down) att.setValueAsCompleteGesture (d ? 1.0f : 0.0f); }
        juce::RangedAudioParameter& param;
        juce::Image strip;
        juce::ParameterAttachment att;
        bool down = false, mid = false;
    };

    // ------------------------------------------------------------------ SOFT CLIP : quatre lentilles
    class ClipSelector : public juce::Component
    {
    public:
        static constexpr float kX = 1997.0f, kR = 15.0f;
        static constexpr float kY[4] = { 480.0f, 563.0f, 643.0f, 727.0f };
        ClipSelector (juce::RangedAudioParameter& p, juce::Image off, juce::Image on)
            : param (p), lensOff (std::move (off)), lensOn (std::move (on)),
              att (p, [this] (float v) { selected = juce::jlimit (0, 3, juce::roundToInt (v)); }, nullptr)
        {
            att.sendInitialUpdate();
            for (int i = 0; i < 4; ++i) level[i] = i == selected ? 1.0f : 0.0f;
        }
        float ref = 1.0f, glow = 1.0f;
        bool animate()
        {
            bool ch = false;
            for (int i = 0; i < 4; ++i)
            {
                const float t = i == selected ? 1.0f : 0.0f;
                float nv = level[i] + (t - level[i]) * (t > level[i] ? 0.45f : 0.28f);
                if (std::abs (nv - t) < 0.004f) nv = t;
                if (nv != level[i]) { level[i] = nv; ch = true; }
            }
            return ch;
        }
        void paint (juce::Graphics& g) override
        {
            const float x0 = kX - 40.0f, y0 = kY[0] - 40.0f;
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            for (int i = 0; i < 4; ++i)
            {
                const float cx = (kX - x0) * ref, cy = (kY[i] - y0) * ref, r = kR * ref;
                const auto b = juce::Rectangle<float> (2 * r, 2 * r).withCentre ({ cx, cy });
                g.setOpacity (1.0f); g.drawImage (lensOff, b);
                if (level[i] > 0.001f)
                {
                    const float hr = r * 3.2f;          // halo (dose par Glow), puis la source (jamais dosee)
                    juce::ColourGradient grad (AMBER.withAlpha (0.42f * glow * level[i]), cx, cy, AMBER.withAlpha (0.0f), cx + hr, cy, true);
                    grad.addColour (0.35, AMBER.withAlpha (0.16f * glow * level[i]));
                    g.setGradientFill (grad);
                    g.fillEllipse (juce::Rectangle<float> (2 * hr, 2 * hr).withCentre ({ cx, cy }));
                    g.setOpacity (level[i]); g.drawImage (lensOn, b); g.setOpacity (1.0f);
                }
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const float y = e.position.y / ref + kY[0] - 40.0f;
            int best = 0; float bd = 1.0e9f;
            for (int i = 0; i < 4; ++i) if (std::abs (y - kY[i]) < bd) { bd = std::abs (y - kY[i]); best = i; }
            if (bd < 32.0f) att.setValueAsCompleteGesture ((float) best);
        }
    private:
        juce::RangedAudioParameter& param;
        juce::Image lensOff, lensOn;
        juce::ParameterAttachment att;
        int selected = 0;
        float level[4] {};
    };

    // ------------------------------------------------------------------ touche ON (MixForm en service)
    class OnButton : public juce::Component
    {
    public:
        static constexpr float kX0 = 1016.0f, kY0 = 839.0f, kX1 = 1084.0f, kY1 = 893.0f, kPad = 16.0f;
        OnButton (juce::RangedAudioParameter& p, juce::Image off, juce::Image on)
            : param (p), imgOff (std::move (off)), imgOn (std::move (on)), att (p, [this] (float v) { isOn = v > 0.5f; }, nullptr)
        { att.sendInitialUpdate(); level = isOn ? 1.0f : 0.0f; }
        float ref = 1.0f, glow = 1.0f;
        bool on() const { return isOn; }
        bool animate()
        {
            const float t = isOn ? 1.0f : 0.0f;
            float nv = level + (t - level) * (t > level ? 0.45f : 0.28f);
            if (std::abs (nv - t) < 0.004f) nv = t;
            const bool ch = nv != level; level = nv; return ch;
        }
        void paint (juce::Graphics& g) override
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            const auto all = getLocalBounds().toFloat();
            g.drawImage (imgOff, all);
            const float cx = (1050.0f - (kX0 - kPad)) * ref, cy = (850.0f - (kY0 - kPad)) * ref;
            if (level > 0.001f)
            {
                g.setOpacity (level); g.drawImage (imgOn, all); g.setOpacity (1.0f);
                const float hr = 32.0f * ref;
                juce::ColourGradient grad (AMBER.withAlpha (0.30f * glow * level), cx, cy, AMBER.withAlpha (0.0f), cx + hr, cy, true);
                g.setGradientFill (grad);
                g.fillEllipse (juce::Rectangle<float> (2 * hr, 1.3f * hr).withCentre ({ cx, cy }));
            }
            g.setColour (juce::Colour (200, 200, 196));
            g.setFont (font (1, 17.0f).withHeight (17.0f * 1.4f * ref));
            g.drawText ("ON", juce::Rectangle<float> (60.0f * ref, 30.0f * ref).withCentre ({ cx, (874.0f - (kY0 - kPad)) * ref }), juce::Justification::centred);
            if (pressed)
            {
                g.setColour (juce::Colours::black.withAlpha (0.25f));
                g.fillRoundedRectangle (juce::Rectangle<float> (kPad * ref, kPad * ref, (kX1 - kX0) * ref, (kY1 - kY0) * ref), 5.0f * ref);
            }
        }
        void mouseDown (const juce::MouseEvent&) override { pressed = true; att.setValueAsCompleteGesture (isOn ? 0.0f : 1.0f); repaint(); }
        void mouseUp (const juce::MouseEvent&) override { pressed = false; repaint(); }
    private:
        juce::RangedAudioParameter& param;
        juce::Image imgOff, imgOn;
        juce::ParameterAttachment att;
        bool isOn = false, pressed = false;
        float level = 0.0f;
    };

    // ------------------------------------------------------------------ afficheur de frequence (double-clic : saisie)
    class Lcd : public juce::Component
    {
    public:
        explicit Lcd (juce::RangedAudioParameter& p) : param (p)
        {
            addChildComponent (box);
            box.setJustification (juce::Justification::centred);
            box.setColour (juce::TextEditor::backgroundColourId, juce::Colour (6, 6, 6));
            box.setColour (juce::TextEditor::textColourId, AMBER);
            box.setColour (juce::TextEditor::outlineColourId, AMBER.withAlpha (0.6f));
            box.setColour (juce::TextEditor::focusedOutlineColourId, AMBER);
            box.setColour (juce::CaretComponent::caretColourId, AMBER);
            box.onReturnKey = [this]
            {
                auto t = box.getText().trim().toLowerCase();
                double v = t.getDoubleValue();
                if (t.containsChar ('k')) v *= 1000.0;
                if (v > 0.0)
                {
                    const auto r = param.getNormalisableRange();
                    param.beginChangeGesture();
                    param.setValueNotifyingHost (param.convertTo0to1 ((float) juce::jlimit ((double) r.start, (double) r.end, v)));
                    param.endChangeGesture();
                }
                box.setVisible (false);
            };
            box.onEscapeKey = [this] { box.setVisible (false); };
            box.onFocusLost = [this] { box.setVisible (false); };
        }
        juce::String shown;
        juce::String text() const
        {
            const float v = param.convertFrom0to1 (param.getValue());
            return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + "kHz" : juce::String (juce::roundToInt (v)) + "Hz";
        }
        void paint (juce::Graphics& g) override
        {
            g.setColour (AMBER);
            g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), (float) getHeight() * 0.56f, juce::Font::plain)));
            g.drawText (shown, getLocalBounds().toFloat().translated (0.0f, getHeight() * 0.022f), juce::Justification::centred, false);
        }
        void resized() override { box.setBounds (getLocalBounds()); }
        void mouseDoubleClick (const juce::MouseEvent&) override
        {
            box.setFont (juce::Font (juce::FontOptions ((float) getHeight() * 0.5f)));
            box.setText (shown.replace ("Hz", ""), false);
            box.setVisible (true); box.grabKeyboardFocus(); box.selectAll();
        }
    private:
        juce::RangedAudioParameter& param;
        juce::TextEditor box;
    };

    // ------------------------------------------------------------------ croix de fermeture (comme la bibliotheque)
    class CloseButton : public juce::Component
    {
    public:
        std::function<void()> onClick;
        void paint (juce::Graphics& g) override
        {
            const float s = (float) getWidth() / 44.0f;
            g.addTransform (juce::AffineTransform::scale (s));
            // nuances de gris neutres (pas le bleute de la bibliotheque)
            lv::rr (g, lv::box (0, 0, 44, 44), 10, juce::Colour (hot ? 0xff2e2e2e : 0xff222222), juce::Colour (0xff3a3a3a), 2);
            lv::icon (g, lv::iX, 22, 22, 18, juce::Colour (hot ? 0xffeeeeee : 0xffa6a6a6), 3.0f);
        }
        void mouseEnter (const juce::MouseEvent&) override { hot = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hot = false; repaint(); }
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && onClick) onClick(); }
    private:
        bool hot = false;
    };

    // ------------------------------------------------------------------ ligne d'etat (valeur en direct, puis fondu)
    class Status : public juce::Component
    {
    public:
        Status() { setInterceptsMouseClicks (false, false); }
        juce::String text; float alpha = 0.0f;
        void paint (juce::Graphics& g) override
        {
            if (alpha <= 0.001f) return;
            const auto r = getLocalBounds().toFloat();
            g.setColour (juce::Colour (12, 12, 12).withAlpha (0.92f * alpha));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (juce::Colour (62, 62, 60).withAlpha (alpha));
            g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
            g.setColour (AMBER.withAlpha (alpha));
            g.setFont (font (1, 1.0f).withHeight (r.getHeight() * 0.52f));
            g.drawFittedText (text, r.reduced (r.getHeight() * 0.5f, 0).toNearestInt(), juce::Justification::centred, 1, 0.6f);
        }
    };
}

class MixFormPanel : public juce::Component,
                     private juce::Timer
{
public:
    explicit MixFormPanel (AmpireProcessor& p) : proc (p)
    {
        setOpaque (true);
        setWantsKeyboardFocus (true);
        bg = mfv::img (BinaryData::mf_panel_bg_jpg, BinaryData::mf_panel_bg_jpgSize);

        nh::Knob::Layers L;
        // potards d'Ampire (6 dec. 2026) : centre d'alu brosse et reflet fixes, couronne crantee et repere qui tournent
        L.shadow    = mfv::img (BinaryData::mf_knob_shadow_png,    BinaryData::mf_knob_shadow_pngSize);
        L.base      = mfv::img (BinaryData::mf_knob_base_png,      BinaryData::mf_knob_base_pngSize);
        L.crown     = mfv::img (BinaryData::mf_knob_crown_png,     BinaryData::mf_knob_crown_pngSize);
        L.highlight = mfv::img (BinaryData::mf_knob_highlight_png, BinaryData::mf_knob_highlight_pngSize);
        L.over      = mfv::img (BinaryData::mf_knob_marker_png,    BinaryData::mf_knob_marker_pngSize);
        for (const auto& k : knobDefs())
        {
            nh::Knob::Style st;
            st.startAngle = juce::degreesToRadians (k.start); st.endAngle = juce::degreesToRadians (k.end);
            st.shadowOffset = { 0.0332f, 0.0332f };            // ombre d'Ampire : 13 unites a 45 deg vers le bas a droite
            st.dragPixels = 220.0f;
            st.hitFraction = 800.0f / 1120.0f;
            auto kn = std::make_unique<nh::Knob> (*param (k.id), L, st);
            addAndMakeVisible (*kn);
            knobs.push_back (std::move (kn));
        }
        faderIn  = std::make_unique<mfv::Fader> (*param (mixform::kInGain),  mfv::img (BinaryData::mf_fader_cap_png, BinaryData::mf_fader_cap_pngSize));
        faderOut = std::make_unique<mfv::Fader> (*param (mixform::kOutGain), mfv::img (BinaryData::mf_fader_cap_png, BinaryData::mf_fader_cap_pngSize));
        const auto strip = mfv::img (BinaryData::mf_toggle_strip_png, BinaryData::mf_toggle_strip_pngSize);
        slopeLow  = std::make_unique<mfv::Toggle> (*param (mixform::kLowSlope),  strip);
        slopeHigh = std::make_unique<mfv::Toggle> (*param (mixform::kHighSlope), strip);
        clip = std::make_unique<mfv::ClipSelector> (*param (mixform::kClip), mfv::img (BinaryData::mf_clip_off_png, BinaryData::mf_clip_off_pngSize),
                                                                            mfv::img (BinaryData::mf_clip_on_png, BinaryData::mf_clip_on_pngSize));
        onBtn = std::make_unique<mfv::OnButton> (*param (mixform::kOn), mfv::img (BinaryData::mf_on_off_png, BinaryData::mf_on_off_pngSize),
                                                                        mfv::img (BinaryData::mf_on_on_png, BinaryData::mf_on_on_pngSize));
        lcdLow  = std::make_unique<mfv::Lcd> (*param (mixform::kLowCut));
        lcdHigh = std::make_unique<mfv::Lcd> (*param (mixform::kHighCut));
        closeBtn.onClick = [this] { close(); };
        for (juce::Component* c : std::initializer_list<juce::Component*> { faderIn.get(), faderOut.get(), slopeLow.get(), slopeHigh.get(),
                                                                         clip.get(), onBtn.get(), lcdLow.get(), lcdHigh.get(), &closeBtn, &status })
            addAndMakeVisible (c);
        for (auto* prm : proc.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
                if (r->getParameterID().startsWith ("mf_")) watched.push_back ({ r, r->getValue() });
    }

    std::function<void()> onClose;

    void open()
    {
        // fond fige de la fenetre (assombri autour du cadre, comme la bibliotheque) : pris avant d'apparaitre
        if (auto* parent = getParentComponent())
        {
            const float ph = juce::jmax (1.0f, juce::Component::getApproximateScaleFactorForComponent (parent));
            backdrop = parent->createComponentSnapshot (parent->getLocalBounds(), true, juce::jmin (ph, 2.0f));
        }
        for (auto& w : watched) w.second = w.first->getValue();      // pas de ligne d'etat pour l'etat d'ouverture
        slopeLowShown = slopeLow->isDown(); slopeHighShown = slopeHigh->isDown();
        dim = onBtn->on() ? 0.0f : 1.0f;
        for (auto& k : knobs) k->setAlpha (1.0f - 0.45f * dim);
        for (juce::Component* c : std::initializer_list<juce::Component*> { faderIn.get(), faderOut.get(), slopeLow.get(), slopeHigh.get(), clip.get(), lcdLow.get(), lcdHigh.get() })
            c->setAlpha (1.0f - 0.45f * dim);
        for (auto* l : { lcdLow.get(), lcdHigh.get() }) l->shown = l->text();
        status.alpha = 0.0f; statusUntil = 0.0;
        rebuildCache();
        setVisible (true);
        toFront (true);
        grabKeyboardFocus();
        startTimerHz (30);
        repaint();
    }
    void close() { stopTimer(); setVisible (false); backdrop = {}; if (onClose) onClose(); }

    // ======================================================================== disposition
    void resized() override
    {
        const float s = (float) getWidth() / lv::kMw, ref = s * mfv::kK;
        auto R = [&] (float x0, float y0, float x1, float y1)
        {
            const auto a = mfv::mock (x0, y0), b = mfv::mock (x1, y1);
            return juce::Rectangle<float> (a.x * s, a.y * s, (b.x - a.x) * s, (b.y - a.y) * s).toNearestInt();
        };
        size_t i = 0;
        for (const auto& k : knobDefs())
        {
            const float h = k.r * 1.4f;                          // potard = 800 / 1120 du composant (place pour l'ombre)
            knobs[i++]->setBounds (R (k.x - h, k.y - h, k.x + h, k.y + h));
        }
        const float fw = mfv::Fader::kCapW * 0.5f + mfv::Fader::kPad;
        const float fy0 = mfv::Fader::kMax - (mfv::Fader::kCapH * 0.5f + mfv::Fader::kPad), fy1 = mfv::Fader::kMin + (mfv::Fader::kCapH * 0.5f + mfv::Fader::kPad);
        faderIn->ref = faderOut->ref = ref;
        faderIn->setBounds (R (278 - fw, fy0, 278 + fw, fy1));
        faderOut->setBounds (R (1823 - fw, fy0, 1823 + fw, fy1));
        const float hs = 1600.0f / 482.49f * 22.0f * 0.5f;
        slopeLow->setBounds (R (534 - hs, 634 - hs, 534 + hs, 634 + hs));
        slopeHigh->setBounds (R (1566 - hs, 634 - hs, 1566 + hs, 634 + hs));
        clip->ref = ref;
        clip->setBounds (R (mfv::ClipSelector::kX - 40, mfv::ClipSelector::kY[0] - 40, mfv::ClipSelector::kX + 40, mfv::ClipSelector::kY[3] + 40));
        onBtn->ref = ref;
        onBtn->setBounds (R (mfv::OnButton::kX0 - mfv::OnButton::kPad, mfv::OnButton::kY0 - mfv::OnButton::kPad,
                             mfv::OnButton::kX1 + mfv::OnButton::kPad, mfv::OnButton::kY1 + mfv::OnButton::kPad));
        lcdLow->setBounds (R (487, 729, 621, 775));
        lcdHigh->setBounds (R (1479, 729, 1613, 775));
        closeBtn.setBounds (lv::box (1390 * s, 56 * s, 1434 * s, 100 * s).toNearestInt());
        status.setBounds (R (520, 839, 920, 877));
        resizeSettle = cache.isValid() ? 3 : 1;
    }

    // ======================================================================== dessin
    void paint (juce::Graphics& g) override
    {
        g.setOpacity (1.0f);
        if (cache.isValid()) g.drawImage (cache, getLocalBounds().toFloat());
        else g.fillAll (lv::BG);
        if (dim > 0.001f)                                      // MixForm coupe : facade estompee (la touche ON reste nette)
        {
            const float s = (float) getWidth() / lv::kMw;
            juce::Path pp; pp.addRoundedRectangle (lv::box (40 * s, 36 * s, 1454 * s, 558 * s), 16 * s);
            g.setColour (juce::Colours::black.withAlpha (0.42f * dim));
            g.fillPath (pp);
        }
    }

    void timerCallback() override
    {
        // cache reconstruit par le timer seulement (apres un changement de taille ou d'echelle)
        if (++scaleTick >= 8)
        {
            scaleTick = 0;
            const float sc = juce::jmax (1.0f, juce::Component::getApproximateScaleFactorForComponent (this));
            if (std::abs (sc - cacheScale) > 0.01f && resizeSettle == 0) resizeSettle = 1;
        }
        if (resizeSettle > 0 && --resizeSettle == 0) { rebuildCache(); repaint(); }

        // lumieres
        if (clip->animate()) clip->repaint();
        if (onBtn->animate()) onBtn->repaint();
        const float targetDim = onBtn->on() ? 0.0f : 1.0f;
        if (std::abs (targetDim - dim) > 0.001f)
        {
            dim += (targetDim - dim) * 0.35f;
            if (std::abs (targetDim - dim) < 0.01f) dim = targetDim;
            const float a = 1.0f - 0.45f * dim;
            for (auto& k : knobs) k->setAlpha (a);
            for (juce::Component* c : std::initializer_list<juce::Component*> { faderIn.get(), faderOut.get(), slopeLow.get(), slopeHigh.get(), clip.get(), lcdLow.get(), lcdHigh.get() })
                c->setAlpha (a);
            repaint();
        }
        for (auto* l : { lcdLow.get(), lcdHigh.get() })
        {
            const auto t = l->text();
            if (t != l->shown) { l->shown = t; l->repaint(); }
        }
        if (slopeLow->isDown() != slopeLowShown || slopeHigh->isDown() != slopeHighShown)
        {
            slopeLowShown = slopeLow->isDown(); slopeHighShown = slopeHigh->isDown();
            rebuildCache(); repaint();                         // 12 / 48 en ambre : dans le fond
        }

        // ligne d'etat : un seul reglage qui bouge -> sa valeur ; plusieurs en meme temps (preset) -> rien
        int moved = 0; juce::RangedAudioParameter* last = nullptr;
        for (auto& w : watched)
        {
            const float v = w.first->getValue();
            if (std::abs (v - w.second) > 0.0005f) { w.second = v; ++moved; last = w.first; }
        }
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        if (moved == 1 && last != nullptr)
        {
            auto name = last->getName (64).fromFirstOccurrenceOf ("MixForm ", false, true).toUpperCase();
            status.text = name + "   " + last->getCurrentValueAsText() + (last->getLabel().isNotEmpty() ? " " + last->getLabel() : juce::String());
            statusUntil = now + 2.5;
            status.repaint();
        }
        const float target = now < statusUntil ? 1.0f : 0.0f;
        if (status.alpha != target)
        {
            status.alpha += (target - status.alpha) * (target > status.alpha ? 0.4f : 0.15f);
            if (std::abs (status.alpha - target) < 0.01f) status.alpha = target;     // arrive : ne bouge plus (pas de scintillement)
            status.repaint();
        }
    }

    // ======================================================================== souris / clavier
    void mouseDown (const juce::MouseEvent& e) override
    {
        const float k = lv::kMw / (float) juce::jmax (1, getWidth());
        if (! lv::box (40, 36, 1454, 558).contains (e.position * k)) close();   // clic hors du cadre
    }
    bool keyPressed (const juce::KeyPress& kp) override
    {
        if (kp == juce::KeyPress::escapeKey) { close(); return true; }
        return false;
    }

private:
    struct KnobDef { const char* id; float x, y, r, start, end; };
    static const std::vector<KnobDef>& knobDefs()
    {
        static const std::vector<KnobDef> d {
            { mixform::kPick,   102, 500, 36, -120, 120 }, { mixform::kTight, 102, 705, 36, -120, 120 },
            { mixform::kSub,    553, 312, 92, -135, 135 }, { mixform::kDepth, 762, 236, 55, -135, 135 },
            { mixform::kFocus,  953, 232, 55, -135, 135 }, { mixform::kEdge, 1146, 232, 55, -135, 135 },
            { mixform::kSparkle, 1338, 240, 55, -135, 135 }, { mixform::kAir, 1553, 306, 92, -135, 135 },
            { mixform::kChar,  1053, 600, 165, -135, 135 },
            { mixform::kLowCut, 700, 630, 50, -135, 135 }, { mixform::kHighCut, 1397, 630, 50, -135, 135 } };
        return d;
    }

    juce::RangedAudioParameter* param (const char* id) const { return proc.apvts.getParameter (id); }

    // fond fige : plugin assombri autour, ombre du cadre, facade, textes et graduations (vectoriel, resolution physique)
    void rebuildCache()
    {
        const float phys = juce::jmax (1.0f, juce::Component::getApproximateScaleFactorForComponent (this));
        const int w = juce::roundToInt ((float) getWidth() * phys), h = juce::roundToInt ((float) getHeight() * phys);
        if (w <= 0 || h <= 0) return;
        juce::Image im (juce::Image::RGB, w, h, true);
        {
            juce::Graphics g (im);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.fillAll (lv::BG);
            g.setOpacity (1.0f);
            if (backdrop.isValid()) g.drawImage (backdrop, juce::Rectangle<float> (0, 0, (float) w, (float) h));
            g.addTransform (juce::AffineTransform::scale ((float) w / lv::kMw));
            g.setColour (juce::Colours::black.withAlpha (110.0f / 255.0f));
            g.fillRect (lv::box (0, 0, lv::kMw, lv::kMh));
            const auto panel = lv::box (40, 36, 1454, 558);
            juce::Path pp; pp.addRoundedRectangle (panel, 16.0f);
            juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 26, { 6, 12 }).drawForPath (g, pp);
            {
                juce::Graphics::ScopedSaveState ss (g);
                g.reduceClipRegion (pp);
                g.setOpacity (1.0f);                           // drawImage prend l'opacite de la couleur en cours
                g.drawImage (bg, panel);
                paintStatic (g);
            }
            lv::rr (g, panel, 16, {}, lv::BORDER, 2);
        }
        cache = im;
        cacheScale = phys;
    }

    void paintStatic (juce::Graphics& g)
    {
        using namespace mfv;
        juce::Graphics::ScopedSaveState ss (g);
        g.addTransform (juce::AffineTransform::scale (kK).translated (kOX, 36.0f - kY0 * kK));   // repere du visuel MixForm
        auto text = [&] (float x, float y, const juce::String& s, int weight, float size, juce::Colour c)
        {
            g.setColour (c); g.setFont (font (weight, size));
            g.drawText (s, juce::Rectangle<float> (900.0f, size * 2.0f).withCentre ({ x, y }), juce::Justification::centred, false);
        };
        auto ticks = [&] (float cx, float cy, float r0, float r1, int n, float a0, float a1, std::initializer_list<int> majors, juce::Colour c, float w, float rmaj)
        {
            g.setColour (c);
            for (int i = 0; i < n; ++i)
            {
                const bool maj = std::find (majors.begin(), majors.end(), i) != majors.end();
                const float a = juce::degreesToRadians (a0 + (a1 - a0) * (float) i / (float) (n - 1)), rr1 = r1 + (maj ? rmaj : 0.0f);
                g.drawLine (cx + r0 * std::sin (a), cy - r0 * std::cos (a), cx + rr1 * std::sin (a), cy - rr1 * std::cos (a), w * (maj ? 1.4f : 1.0f));
            }
        };
        auto arcText = [&] (float cx, float cy, float R, const juce::String& s, float size, juce::Colour c, float centreDeg, bool bottom)
        {
            const auto f = font (1, size);
            g.setFont (f); g.setColour (c);
            std::vector<float> ws; float total = 0.0f;
            for (auto ch : s) { const float wch = juce::GlyphArrangement::getStringWidth (f, juce::String::charToString (ch)); ws.push_back (wch); total += wch; }
            const float angTotal = juce::radiansToDegrees (total / R);
            float a = centreDeg + (bottom ? angTotal * 0.5f : -angTotal * 0.5f);
            for (int i = 0; i < s.length(); ++i)
            {
                const float da = juce::radiansToDegrees (ws[(size_t) i] / R), mid = bottom ? a - da * 0.5f : a + da * 0.5f;
                const float rad = juce::degreesToRadians (mid), x = cx + R * std::sin (rad), y = cy - R * std::cos (rad);
                juce::Graphics::ScopedSaveState s2 (g);
                g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (bottom ? mid - 180.0f : mid), x, y));
                g.drawText (juce::String::charToString (s[i]), juce::Rectangle<float> (60.0f, 40.0f).withCentre ({ x, y }), juce::Justification::centred, false);
                a = bottom ? a - da : a + da;
            }
        };
        auto arcPath = [] (float cx, float cy, float rx, float ry, float a0, float a1)
        {
            juce::Path p; p.addCentredArc (cx, cy, rx, ry, 0.0f, juce::degreesToRadians (a0 + 90.0f), juce::degreesToRadians (a1 + 90.0f), true); return p;
        };
        const auto minus = juce::String::fromUTF8 ("\xe2\x88\x92");

        // ----- RIG IN / RIG OUT
        text (102, 247, "RIG", 2, 56, WHITE); text (102, 296, "IN", 2, 56, WHITE);
        text (1997, 248, "RIG", 2, 56, WHITE); text (1997, 297, "OUT", 2, 56, WHITE);
        for (float ky : { 500.0f, 705.0f })
        {
            text (102, ky - 102, ky < 600 ? "PICK" : "TIGHTNESS", 1, 21, WHITE);
            ticks (102, ky, 44, 56, 7, -120, 120, {}, juce::Colour (215, 215, 210), 1.5f, 0);
            text (102, ky - 73, "0", 1, 16, AMBER); text (41, ky + 47, minus + "6", 1, 16, AMBER); text (164, ky + 47, "6", 1, 16, AMBER);
        }
        for (float x : { 278.0f, 1823.0f })
        {
            g.setColour (juce::Colour (200, 200, 196));
            for (int side : { -1, 1 })
            {
                const float xs = x + (float) side * 18.0f;
                for (int i = 0; i < 61; ++i)
                {
                    const float yy = 155.0f + 615.0f * (float) i / 60.0f;
                    g.drawLine (xs, yy, xs + (float) side * (i % 5 == 0 ? 10.0f : 6.0f), yy, 1.3f);
                }
                g.drawLine (xs, 155, xs, 770, 1.3f);
            }
            const float ys[3] = { 155, 462, 770 };
            const juce::String labs[3] = { "+18", "0", minus + "18" };
            for (int j = 0; j < 3; ++j)
            {
                g.setColour (juce::Colour (225, 225, 220)); g.drawLine (x - 80, ys[j], x + 80, ys[j], 2.2f);
                text (x + 60 + (j == 1 ? 12.0f : 0.0f), ys[j] - 12, labs[j], 1, 19, AMBER);
            }
        }
        text (1997, 406, "SOFT CLIP", 1, 21, WHITE);
        const char* clipNames[4] = { "OFF", "CLEAN", "TAPE A", "TAPE B" };
        for (int i = 0; i < 4; ++i) arcText (1997, mfv::ClipSelector::kY[i], 36, clipNames[i], 14, WHITE, 0, false);

        // ----- CHARACTER (rangee du haut)
        const struct { float x, y, r; int n; const char* top; const char* bottom; } row[] = {
            { 553, 312, 92, 41, "SUB", "EXCITER - LOW" }, { 762, 236, 55, 31, "DEPTH", "LOW MIDS" }, { 953, 232, 55, 31, "FOCUS", "MIDS" },
            { 1146, 232, 55, 31, "EDGE", "HIGH MIDS" }, { 1338, 240, 55, 31, "SPARKLE", "TREBLE" }, { 1553, 306, 92, 41, "AIR", "EXCITER - HIGH" } };
        for (const auto& k : row)
        {
            ticks (k.x, k.y, k.r + 9, k.r + 19, k.n, -135, 135, { 0, k.n / 2, k.n - 1 }, TICK, 1.6f, 5);
            text (k.x, k.y - k.r - 43, "0", 1, 17, AMBER);
            text (k.x, k.y - k.r - 76, k.top, 1, 24, WHITE);
            arcText (k.x, k.y, k.r + 31, k.bottom, k.r < 70 ? 16.0f : 17.0f, AMBER, 180, true);
        }
        text (1050, 350, "C H A R A C T E R", 1, 25, WHITE);
        g.setColour (juce::Colour (110, 110, 106));
        g.drawLine (700, 374, 905, 352, 1.6f); g.drawLine (1190, 352, 1400, 374, 1.6f);
        ticks (1053, 600, 175, 189, 81, -135, 135, { 0, 40, 80 }, TICK, 1.6f, 8);
        arcText (1053, 600, 212, "NEUTRAL", 17, AMBER, 0, false);
        arcText (1053, 600, 209, "VINTAGE", 17, AMBER, -152, true);
        arcText (1053, 600, 209, "MODERN", 17, AMBER, 150, true);

        // ----- LOW CUT / HIGH CUT (zones descendues de 20 le 6 dec. 2026 ; milieu du potard = centre de la plage du parametre d'Ampire : 70 Hz / 6,5 kHz)
        text (705, 502, "LOW CUT", 1, 24, WHITE); text (1397, 502, "HIGH CUT", 1, 24, WHITE);
        for (int t = 0; t < 2; ++t)
        {
            const float sx = t == 0 ? 534.0f : 1566.0f;
            const bool down = t == 0 ? slopeLowShown : slopeHighShown;
            text (sx, 546, "SLOPE", 1, 18, WHITE);
            text (sx, 576, "12", 1, 19, down ? GREY : AMBER);
            text (sx, 682, "48", 1, 19, down ? AMBER : GREY);
            text (sx, 707, "dB/oct", 1, 18, WHITE);
        }
        ticks (700, 630, 60, 72, 31, -135, 135, { 0, 15, 30 }, TICK, 1.6f, 4);
        text (700, 543, "70", 1, 17, AMBER); text (633, 702, "10", 1, 17, AMBER); text (772, 702, "500", 1, 17, AMBER); text (700, 714, "Hz", 1, 17, GREY);
        ticks (1397, 630, 60, 72, 31, -135, 135, { 0, 15, 30 }, TICK, 1.6f, 4);
        text (1397, 543, "6.5", 1, 17, AMBER); text (1331, 702, "2", 1, 17, AMBER); text (1465, 702, "20", 1, 17, AMBER); text (1397, 714, "kHz", 1, 17, GREY);
        g.setColour (TICK);
        g.drawLine (636, 753, 692, 753, 2.0f);
        g.strokePath (arcPath (695, 740, 11, 14, 0, 90), juce::PathStrokeType (2.0f));
        g.drawLine (1404, 753, 1464, 753, 2.0f);
        g.strokePath (arcPath (1405, 740, 11, 14, 90, 180), juce::PathStrokeType (2.0f));
        g.setColour (juce::Colour (92, 92, 88));
        g.drawLine (455, 858, 985, 858, 1.6f); g.drawLine (1117, 858, 1645, 858, 1.6f);
    }

    AmpireProcessor& proc;
    juce::Image bg, backdrop, cache;
    float cacheScale = 0.0f, dim = 1.0f;
    int resizeSettle = 0, scaleTick = 0;
    bool slopeLowShown = false, slopeHighShown = false;
    double statusUntil = 0.0;
    std::vector<std::unique_ptr<nh::Knob>> knobs;
    std::unique_ptr<mfv::Fader> faderIn, faderOut;
    std::unique_ptr<mfv::Toggle> slopeLow, slopeHigh;
    std::unique_ptr<mfv::ClipSelector> clip;
    std::unique_ptr<mfv::OnButton> onBtn;
    std::unique_ptr<mfv::Lcd> lcdLow, lcdHigh;
    mfv::CloseButton closeBtn;
    mfv::Status status;
    std::vector<std::pair<juce::RangedAudioParameter*, float>> watched;
};
