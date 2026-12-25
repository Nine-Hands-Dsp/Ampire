#include "PluginEditor.h"
#include "NhdStack.h"
#include <BinaryData.h>
#include "WigaWindowSize.h"
#include "ColourPicker.h"
#include "MenuStyle.h"
#include <complex>
#include <map>
#include "Facade.h"

// ---- niveaux des vu-metres (NINE HANDS | DSP) ---------------------------------------------------------------
// Lit le niveau crete accumule par le thread audio depuis la derniere image. REAPER envoie l'audio par paquets :
// une image sans paquet recu lisait 0 et faisait retomber le vu-metre, qui remontait a l'image suivante
// (scintillement). -1 = aucun bloc audio depuis la derniere lecture : on redonne la derniere valeur recue
// pendant ~5 images (~165 ms), puis 0 (transport arrete, piste muette).
#include <unordered_map>
#include <atomic>
static float nhTakeLevel (std::atomic<float>& a)
{
    struct Hold { float last = 0.0f; int idle = 0; };
    static auto* holds = new std::unordered_map<const void*, Hold>();      // thread de messages uniquement, jamais detruit
    auto& h = (*holds)[(const void*) &a];
    const float v = a.exchange (-1.0f);
    if (v >= 0.0f) { h.last = v; h.idle = 0; return v; }
    if (++h.idle < 5) return h.last;
    h.last = 0.0f;
    return 0.0f;
}
// --------------------------------------------------------------------------------------------------------------


// ============================================================================
// AMPIRE - facade v036 (repere 3600 x 1440). Le fond (assets/bg.png, calcule par tools/design_v036.py) porte la peinture,
// les fenetres avec le reflet de leur vitre, l'ombre des potards et les logos ; le plugin dessine tout le reste : textes,
// chiffres et graduations, boutons, potards (corps et repere qui tournent, reflet fixe), ecran, vu-metres.
// Repere logique 750 x 300 points (taille « 60 % ») ; anti-gel v2 (fond mis en cache par le timer).
// ============================================================================
namespace
{
    constexpr int kW = 750, kH = 300;
    constexpr float kVisX = 0.0f, kVisY = 0.0f, kVisW = (float) kW, kVisH = (float) kH;
    constexpr int kWin = 747, kWinH = 299;      // fenetre « 60 % » (meme largeur qu'Impulse)
    const float kScales[3] = { 1.0f, 1.25f, 5.0f / 3.0f };   // 60 % (defaut) / 75 % / 100 %

    namespace col
    {
        const juce::Colour outer   (0xff151618), tolex (0xff1a1b1d), goldHi (0xffd8d6d0), gold (0xffb9b7b0), goldLo (0xff6f6e6a),
                           ink     (0xff101112), bay (0xff161719), bayLo (0xff111214), lcd (0xff0b0c0d),
                           header  (0xff1a1b1d), nameBox (0xff0b0c0d), btnHi (0xff2f3033), btnLo (0xff1f2022),
                           panelLo (0xff141517), waveTop (0xff0b0c0d), label (0xffa9aaa8), text (0xffeceae4),
                           dim     (0xff6a6b6a), knobTrack (0xff0b0c0d), err (0xffe05a4a), ruby (0xffffa040);
        juce::Colour accent (AmpireSettings::kDefaultAccent);   // couleur des afficheurs (nuancier)
    }

    struct Fonts
    {
        juce::Typeface::Ptr semi, bold, medium;
        Fonts()
        {
            semi   = juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_otf, BinaryData::InterSemiBold_otfSize);
            bold   = juce::Typeface::createSystemTypefaceFor (BinaryData::InterBold_otf,     BinaryData::InterBold_otfSize);
            medium = juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf,   BinaryData::InterMedium_otfSize);
        }
        static const Fonts& get() { static const Fonts& f = *new Fonts(); return f; }   // jamais detruit (voir plus bas)
    };
    juce::Font fSemi (float h)   { return juce::Font (juce::FontOptions (Fonts::get().semi).withHeight (h)); }
    juce::Font fBold (float h)   { return juce::Font (juce::FontOptions (Fonts::get().bold).withHeight (h)); }
    juce::Font fMedium (float h) { return juce::Font (juce::FontOptions (Fonts::get().medium).withHeight (h)); }
    juce::Font emSemi (float px)   { return juce::Font (juce::FontOptions (Fonts::get().semi).withPointHeight (px)); }
    juce::Font emMedium (float px) { return juce::Font (juce::FontOptions (Fonts::get().medium).withPointHeight (px)); }
    juce::Font fName (float h)
    {
        auto f = fSemi (h);
        f.setFeatureSetting ({ juce::FontFeatureTag ("calt"), juce::FontFeatureSetting::featureDisabled });
        return f;
    }
    juce::String dotSep() { return juce::String (juce::CharPointer_UTF8 (" \xe2\x80\xa2 ")); }          // point present dans Orbitron

    // ---- geometrie : points logiques = unites de la maquette (3600 de large) x 750 / 3600
    constexpr float kDs = (float) kW / 3600.0f;
    constexpr float D (float v) { return v * kDs; }
    const juce::Rectangle<float> R (float x0, float y0, float x1, float y1) { return { D (x0), D (y0), D (x1 - x0), D (y1 - y0) }; }

    // potards : INPUT, BASS, MIDDLE, TREBLE, OUTPUT, GAIN (ordre du code ; sur la facade, GAIN est avant OUTPUT)
    constexpr float kKnobXd[6] = { 720.0f, 1152.0f, 1584.0f, 2016.0f, 2880.0f, 2448.0f };
    constexpr float kKnobYd = 1114.5f, kKnobSize = 200.0f, kKnobBox = 220.0f;
    constexpr float kSweep = 135.0f;                   // course du repere : 0 a 10, un chiffre tous les 27 degres
    constexpr float kTitleCy = 872.0f, kTitleCap = 29.0f, kDigitR = 157.0f, kDigitCap = 21.5f;
    // boutons : centre des capuchons
    constexpr float kBtnScale = 1.22f, kBtnXl = 352.0f, kBtnXr = 3248.0f, kBtnY1 = 996.0f, kBtnY2 = 1118.0f;
    // proportions d'Impulse v1.5 (design v005, repere 3600 x 1440, 2,5 : 1) pour le mode stack
    constexpr float kImpulseAspect = 3600.0f / 1440.0f;
    // ecran : infos de la capture a gauche, etat a droite du filet, puis le menu (bibliotheque, precedent, suivant)
    const juce::Rectangle<float> rLcd[1] = { R (552, 192, 3048, 618) };
    const juce::Rectangle<float> rRow[1] = { R (536, 176, 3064, 634) };
    constexpr float kInfoX = 632.0f, kDividerX = 2130.0f, kStatusCx = 2513.0f, kStatusW = 730.0f, kStatusLineCy = 405.0f;      // milieu de l'ecran
    constexpr float kLcdMidY = 405.0f;
    const juce::Rectangle<float> rStatus = R (2134, 194, 2894, 616), rStatusText = R (2163, 200, 2863, 560);
    const juce::Rectangle<float> rMenu = R (2901, 213, 3027, 597), rLib = R (2929, 241, 2999, 311), rPrev = R (2929, 407, 2999, 477), rNext = R (2929, 499, 2999, 569);
    // vu-metres : segments, reflet de chaque LED sur le bord de la fenetre ; ecretage = haut de la barre en rouge vif
    const juce::Rectangle<float> rMeterWinIn = R (254, 176, 421, 634), rMeterWinOut = R (3179, 176, 3346, 634);
    const juce::Rectangle<float> rMeterIn = R (300, 255, 330, 586.5f), rMeterOut = R (3270, 255, 3300, 586.5f);
    // biseau exterieur de chaque fenetre : x du bord cote facade, puis cote verre (IN : a gauche, OUT : a droite)
    struct Bevel { float outer, inner; };
    const Bevel kBevelIn { 258.0f, 270.0f }, kBevelOut { 3342.0f, 3330.0f };
    constexpr float kBevelMidY = 405.0f, kBevelSpread = 1.0243f;       // ouverture du trapeze : 20 degres aux extremites de la barre
    constexpr float kGlowRough = 0.5f;                                          // rugosite du biseau
    // eclat de chaque LED dans le reflet (bas -> haut) : irregulier d'une LED a l'autre, sans tendance du haut en bas
    const float kGlowVis[48] = { 0.48f, 0.90f, 0.49f, 0.33f, 0.58f, 0.89f, 0.89f, 0.68f, 0.46f, 0.89f, 0.91f, 0.60f, 0.58f, 0.73f, 0.78f, 0.71f, 0.58f, 0.60f, 0.76f, 0.94f, 0.30f, 0.35f, 0.90f, 0.67f, 0.88f, 0.69f, 0.59f, 0.91f, 0.56f, 0.82f, 0.77f, 0.38f, 0.43f, 0.93f, 0.71f, 0.82f, 0.70f, 1.00f, 0.98f, 0.61f, 0.39f, 0.67f, 0.45f, 0.55f, 0.62f, 0.50f, 0.82f, 0.53f };
    // echelle gravee (dBFS -> position 0..1 sur la hauteur de la barre)
    inline float meterPos (float db)
    {
        static const float Dd[] = { -50.0f, -40.0f, -30.0f, -20.0f, -12.0f, -6.0f, 0.0f };
        static const float Pp[] = { 0.0f, 0.121f, 0.248f, 0.411f, 0.605f, 0.793f, 1.0f };
        if (db <= Dd[0]) return 0.0f;
        for (int i = 1; i < 7; ++i)
            if (db <= Dd[i]) return Pp[i - 1] + (Pp[i] - Pp[i - 1]) * (db - Dd[i - 1]) / (Dd[i] - Dd[i - 1]);
        return 1.0f;
    }
    const juce::Colour kSilk (0xfff7f7f5);           // serigraphie blanche de la maquette

    // images de la facade (tools/design_v036.py)
    struct Art
    {
        juce::Image bg, body, shine, mark, button, buttonShadow;
        Art()
        {
            auto ld = [] (const void* d, int n) { return juce::ImageCache::getFromMemory (d, n); };
            bg = ld (BinaryData::bg_png, BinaryData::bg_pngSize);
            body = ld (BinaryData::knob_body_png, BinaryData::knob_body_pngSize);
            shine = ld (BinaryData::knob_shine_png, BinaryData::knob_shine_pngSize);
            mark = ld (BinaryData::knob_mark_png, BinaryData::knob_mark_pngSize);
            button = ld (BinaryData::button_png, BinaryData::button_pngSize);
            buttonShadow = ld (BinaryData::button_shadow_png, BinaryData::button_shadow_pngSize);
        }
        static const Art& get() { static Art a; return a; }
    };

    juce::Rectangle<int> toInt (juce::Rectangle<float> r) { return r.getSmallestIntegerContainer(); }

}

static void showContextMenu (juce::Component& c, int learnIdx);
static juce::LookAndFeel* menuLookFor (juce::Component* c);
static void showGearMenu (juce::Component& c);

// ============================================================================ commandes de base
struct LearnBlink
{
    static bool shown (AmpireProcessor& p, int idx)
    {
        return idx >= 0 && p.learnTarget.load() == idx && (juce::Time::getMillisecondCounter() / 250) % 2 == 0;
    }
    static void draw (juce::Graphics& g, juce::Rectangle<float> r, float radius)
    {
        g.setColour (col::accent);
        g.drawRoundedRectangle (r.reduced (1.0f), radius, 1.6f);
    }
};

class ParamControl : public juce::Component
{
public:
    ParamControl (AmpireProcessor& p, const char* paramId, int learn)
        : proc (p), param (*p.apvts.getParameter (paramId)), learnIdx (learn),
          attachment (param, [this] (float) { repaint(); if (onValue) onValue(); }, nullptr)
    {
        attachment.sendInitialUpdate();
    }
    void useAccent() const { col::accent = juce::Colour (proc.accentColour.load()); }
    float norm() const { return param.getValue(); }
    float value() const { return param.convertFrom0to1 (param.getValue()); }
    void setNorm (float n) { attachment.setValueAsPartOfGesture (param.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n))); }
    std::function<void()> onValue;
    AmpireProcessor& proc;
    juce::RangedAudioParameter& param;
    int learnIdx;
    juce::ParameterAttachment attachment;
};

// ---- potard : corps et repere tournent ensemble, le reflet reste fixe (lumiere en haut a gauche) ; l'ombre est dans le fond.
//      Image composee mise en cache (recalculee seulement quand la valeur ou la resolution changent).
class Knob : public ParamControl
{
public:
    Knob (AmpireProcessor& p, const char* id, int learn) : ParamControl (p, id, learn) {}
    float startNormValue = -1.0f;                  // double-clic : valeur de depart de la capture (< 0 : celle du parametre)
    bool locked = false;                           // GAIN sans reglage dans la capture : reste a 5, sans effet
    std::function<float (float)> dial;             // valeur 0..1 -> position sur la graduation, 0..10 (nullptr : 10 x valeur)
    float position() const { return locked ? 5.0f : dial ? dial (norm()) : 10.0f * norm(); }

    void paint (juce::Graphics& g) override
    {
        const float ps = facade::pixelScale (g);
        const int n = juce::jmax (8, juce::roundToInt (D (kKnobSize) * ps));
        const float pos = position();
        if (! cache.isValid() || cache.getWidth() != n || pos != cachePos)
        {
            const auto& art = Art::get();
            const auto body = facade::sized (art.body, 2 * n, 2 * n); const auto shine = facade::sized (art.shine, 2 * n, 2 * n);
            const auto mark = facade::sized (art.mark, 2 * n, 2 * n);
            juce::Image big (juce::Image::ARGB, 2 * n, 2 * n, true);
            {
                juce::Graphics cg (big);
                cg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                const auto rot = juce::AffineTransform::rotation (juce::degreesToRadians (-kSweep + 2.0f * kSweep * pos / 10.0f), (float) n, (float) n);
                cg.drawImageTransformed (body, rot);
                cg.drawImageAt (shine, 0, 0);
                cg.drawImageTransformed (mark, rot);
            }
            cache = facade::shrink (big, n, n);
            cachePos = pos;
        }
        const float half = 0.5f * (float) n / ps;
        facade::blit (g, cache, D (centre.x) - (float) getX() - half, D (centre.y) - (float) getY() - half, ps, getPosition().toFloat());
        if (LearnBlink::shown (proc, learnIdx)) LearnBlink::draw (g, getLocalBounds().toFloat().reduced (1.0f), getWidth() * 0.5f);
    }
    juce::Point<float> centre;                     // centre du potard (unites de la maquette)
    bool hitTest (int x, int y) override
    {
        const float r = (float) getWidth() * 0.5f;
        return juce::Point<float> ((float) x, (float) y).getDistanceFrom ({ r, r }) <= r;
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showContextMenu (*this, learnIdx); return; }
        if (locked) { if (onValue) onValue(); return; }
        dragging = true; startNorm = norm();
        attachment.beginGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const float sens = e.mods.isShiftDown() ? 900.0f : 200.0f;
        setNorm (startNorm - (float) e.getDistanceFromDragStartY() / sens + (float) e.getDistanceFromDragStartX() / (sens * 2.0f));
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragging) attachment.endGesture(); dragging = false; }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (! locked) attachment.setValueAsCompleteGesture (param.convertFrom0to1 (startNormValue >= 0.0f ? startNormValue : param.getDefaultValue())); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (locked) return;
        attachment.beginGesture(); setNorm (norm() + w.deltaY * 0.05f); attachment.endGesture();
    }
private:
    bool dragging = false;
    float startNorm = 0.0f;
    juce::Image cache;
    float cachePos = -1.0f;
};

// ---- bouton de la facade : capuchon noir, nom gris (eteint) ou blanc avec halo (allume). Fondu de 150 ms ; a l'appui, le
//      capuchon descend en 50 ms et remonte en 120 ms (au moins 90 ms enfonce). Le timer ne tourne que pendant un mouvement.
class PushBtn : public juce::Component, private juce::Timer
{
public:
    PushBtn (AmpireProcessor& p, juce::String text, int learn) : proc (p), name (std::move (text)), learnIdx (learn) {}
    std::function<void()> onClick;
    void place (float cxUnits, float cyUnits)
    {
        centre = { cxUnits, cyUnits };
        const float w = 199.0f * kBtnScale, h = 115.0f * kBtnScale;
        setBounds (toInt (R (cxUnits - 0.5f * w, cyUnits - 0.5f * h, cxUnits + 0.5f * w, cyUnits + 0.5f * h)).expanded (1));
    }
    void setLit (bool on) { if (on != lit) { lit = on; go(); } }
    bool isLit() const { return lit; }
    void setGlow (juce::Colour c, float amount) { if (c != litColour || amount != glow) { litColour = c; glow = amount; halo = {}; repaint(); } }
    void settle() { fade = lit ? 1.0f : 0.0f; repaint(); }      // etat affiche tout de suite (ouverture de la fenetre)

    void paint (juce::Graphics& g) override
    {
        const float ps = facade::pixelScale (g);
        const auto org = getPosition().toFloat();
        const auto& art = Art::get();
        auto image = [&] (const juce::Image& src, float wu, float hu, float k, float dy)
        {
            const int w = juce::roundToInt (D (wu * kBtnScale * k) * ps), h = juce::roundToInt (D (hu * kBtnScale * k) * ps);
            facade::blit (g, facade::sized (src, w, h), D (centre.x) - org.x - 0.5f * (float) w / ps, D (centre.y) - org.y - 0.5f * (float) h / ps + dy, ps, org);
        };
        image (art.buttonShadow, 199.0f, 115.0f, 1.0f, 0.0f);
        image (art.button, 181.0f, 97.0f, 1.0f, 0.0f);
        const auto cap = R (centre.x - 79.5f * kBtnScale, centre.y - 37.5f * kBtnScale, centre.x + 79.5f * kBtnScale, centre.y + 37.5f * kBtnScale).translated (-org.x, -org.y);
        const float dy = press > 0.5f ? juce::jmax (D (1.2f), 1.0f / ps) : 0.0f;
        if (press > 0.0f)
        {
            g.setColour (juce::Colours::black.withAlpha (0.34f * press));
            g.fillRoundedRectangle (cap, D (10.0f * kBtnScale));
        }
        // nom : halo (sous le texte), puis texte net
        const float cap0 = D (18.6f * kBtnScale), cx = D (centre.x) - org.x, cy = D (centre.y) - org.y + dy;
        if (fade > 0.0f && glow > 0.01f)
        {
            const int w = juce::roundToInt ((float) getWidth() * ps), h = juce::roundToInt ((float) getHeight() * ps);
            if (! halo.isValid() || halo.getWidth() != w || halo.getHeight() != h) halo = makeHalo (w, h, ps, cap0);
            g.setOpacity (fade);
            facade::blit (g, halo, 0.0f, dy, ps, org);
            g.setOpacity (1.0f);
        }
        g.setColour (juce::Colour (0xffbabcbe).interpolatedWith (litColour, fade));
        facade::draw (g, name, facade::orbitronBold, cap0, 5, cx, cy, juce::Justification::horizontallyCentred, cap.getWidth() - D (12.0f), org);
        if (isMouseOver() && press <= 0.0f) { g.setColour (juce::Colours::white.withAlpha (0.035f)); g.fillRoundedRectangle (cap, D (10.0f * kBtnScale)); }
        if (LearnBlink::shown (proc, learnIdx)) LearnBlink::draw (g, cap.expanded (2.0f), 3.0f);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showContextMenu (*this, learnIdx); return; }
        down = true; downAt = juce::Time::getMillisecondCounter(); go();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! down) return;
        down = false; go();
        if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

private:
    juce::Image makeHalo (int w, int h, float ps, float cap0) const
    {
        juce::Image m (juce::Image::ARGB, w, h, true);
        {
            juce::Graphics mg (m);
            mg.addTransform (juce::AffineTransform::scale (ps));
            mg.setColour (juce::Colours::white);
            const auto org = getPosition().toFloat();
            facade::draw (mg, name, facade::orbitronBold, cap0, 5, D (centre.x) - org.x, D (centre.y) - org.y, juce::Justification::horizontallyCentred,
                          D (159.0f * kBtnScale - 12.0f), org);
        }
        std::vector<float> a ((size_t) (w * h)), b;
        {
            const juce::Image::BitmapData bd (m, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) a[(size_t) (y * w + x)] = bd.getPixelColour (x, y).getFloatAlpha();
        }
        b = a;
        facade::blur (a, w, h, juce::jmax (0.8f, D (4.0f) * ps)); facade::blur (b, w, h, juce::jmax (1.6f, D (11.0f) * ps));
        juce::Image out (juce::Image::ARGB, w, h, true);
        {
            juce::Image::BitmapData bd (out, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
                bd.setPixelColour (x, y, litColour.withAlpha (juce::jlimit (0.0f, 0.9f, glow * (0.42f * a[(size_t) (y * w + x)] + 0.55f * b[(size_t) (y * w + x)]))));
        }
        return out;
    }
    void go() { last = juce::Time::getMillisecondCounterHiRes(); startTimerHz (60); }
    void timerCallback() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes(); const float dt = (float) juce::jlimit (1.0, 60.0, now - last); last = now;
        const float of = fade, op = press;
        fade = lit ? juce::jmin (1.0f, fade + dt / 150.0f) : juce::jmax (0.0f, fade - dt / 150.0f);
        const bool held = down || juce::Time::getMillisecondCounter() - downAt < 90;
        press = held ? juce::jmin (1.0f, press + dt / 50.0f) : juce::jmax (0.0f, press - dt / 120.0f);
        if (fade != of || press != op) repaint();
        else if (! held) stopTimer();
    }
    AmpireProcessor& proc;
    juce::String name;
    int learnIdx;
    juce::Point<float> centre;
    bool lit = false, down = false;
    float fade = 0.0f, press = 0.0f, glow = 1.0f;
    juce::uint32 downAt = 0;
    double last = 0.0;
    juce::Colour litColour { 0xffffffff };
    juce::Image halo;
};

// ---- bouton du menu de l'ecran (bibliotheque, capture precedente, capture suivante). A l'appui : fond blanc a 14 %, trait
//      blanc et halo, en 40 ms, puis effacement en 250 ms ; aucun mouvement.
class ScreenBtn : public juce::Component, private juce::Timer
{
public:
    enum Kind { library, prev, next };
    ScreenBtn (AmpireProcessor& p, Kind k, juce::Rectangle<float> face, int learn = -1) : proc (p), kind (k), box (face), learnIdx (learn)
    {
        setBounds (toInt (face.expanded (D (14.0f))));
    }
    std::function<void()> onClick;
    void paint (juce::Graphics& g) override
    {
        const float ps = facade::pixelScale (g);
        const auto org = getPosition().toFloat();
        // cadre cale sur les pixels
        auto snap = [ps] (float v) { return std::round (v * ps) / ps; };
        const float x0 = snap (box.getX()) - org.x, y0 = snap (box.getY()) - org.y, w = snap (box.getWidth());
        const juce::Rectangle<float> r (x0, y0, w, w);
        const float line = juce::jmax (1.0f, std::round (D (2.0f) * ps)) / ps, icon = juce::jmax (1.0f, std::round (D (3.0f) * ps)) / ps;
        const float a = juce::jmax (amount, isMouseOver() ? 0.25f : 0.0f);
        if (amount > 0.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.10f * amount));
            for (float e : { D (3.0f), D (7.0f) }) g.drawRoundedRectangle (r.expanded (e * 0.5f), D (6.0f), e);
            g.setColour (juce::Colours::white.withAlpha (0.14f * amount));
            g.fillRoundedRectangle (r, D (3.4f));
        }
        g.setColour (juce::Colour (0xff58595b).interpolatedWith (juce::Colours::white, a));
        g.drawRoundedRectangle (r.reduced (0.5f * line), D (3.4f), line);
        g.setColour (juce::Colour (0xffd0d1d3).interpolatedWith (juce::Colours::white, a));
        const auto c = r.getCentre();
        if (kind == library)
        {
            const float half = snap (D (20.0f)), gap = juce::jmax (icon + 1.0f / ps, snap (D (14.3f))), y = std::floor ((c.y + org.y) * ps - 0.5f * icon * ps) / ps - org.y;
            for (int i = -1; i <= 1; ++i) g.fillRect (juce::Rectangle<float> (std::round ((c.x + org.x - half) * ps) / ps - org.x, y + (float) i * gap, 2.0f * half, icon));
        }
        else
        {
            const float s = kind == prev ? 1.0f : -1.0f;
            juce::Path p; p.addTriangle (c.x, c.y - s * D (14.2f), c.x + D (20.0f), c.y + s * D (14.2f), c.x - D (20.0f), c.y + s * D (14.2f));
            g.strokePath (p, juce::PathStrokeType (juce::jmax (icon, 1.15f / ps), juce::PathStrokeType::curved));
        }
        if (LearnBlink::shown (proc, learnIdx)) LearnBlink::draw (g, r.expanded (1.0f), 2.0f);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showContextMenu (*this, learnIdx); return; }
        down = true; last = juce::Time::getMillisecondCounterHiRes(); startTimerHz (60);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! down) return;
        down = false; amount = 1.0f; repaint();
        if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
private:
    void timerCallback() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes(); const float dt = (float) juce::jlimit (1.0, 60.0, now - last); last = now;
        const float o = amount;
        amount = down ? juce::jmin (1.0f, amount + dt / 40.0f) : juce::jmax (0.0f, amount - dt / 250.0f);
        if (amount != o) repaint(); else if (! down) stopTimer();
    }
    AmpireProcessor& proc;
    Kind kind;
    juce::Rectangle<float> box;
    int learnIdx;
    bool down = false;
    float amount = 0.0f;
    double last = 0.0;
};

#include "LibraryView.h"
#include "MixFormView.h"

// ============================================================================ contenu de la fenetre
// ---- reglage d'une capture parametrique affiche dans l'ecran (ce qui n'a pas de potard sur la facade) :
//      interrupteur = point bleu + nom, un clic l'allume ou l'eteint ; reglage continu = nom + valeur, on glisse vers le
//      haut ou le bas (molette, double-clic = valeur de depart). Clic droit : MIDI Learn.
class LcdControl : public ParamControl
{
public:
    LcdControl (AmpireProcessor& p, int capSlot) : ParamControl (p, kCapIds[capSlot], AmpireProcessor::learnForCap (capSlot)) {}
    CapControl spec;
    static constexpr float kCap = 27.0f;                                   // capitales (unites de la maquette)
    // largeur la plus grande possible (la ligne ne bouge pas quand la valeur change)
    float widthFor (float ps, float cap) const
    {
        auto w = [&] (const juce::String& t) { return facade::layout (ps, t, facade::orbitronBold, D (cap), 6, 0.0f).width; };
        if (spec.isSwitch && spec.onIndex >= 0) return D (37.0f) + w (spec.label);
        float m = juce::jmax (w (value (0.0f)), w (value (1.0f)), w (spec.label + "  " + "8.8"));
        for (int i = 1; spec.isSwitch && i < spec.options.size(); ++i) m = juce::jmax (m, w (spec.label + "  " + spec.options[i].toUpperCase()));
        return m;
    }
    juce::String value (float n) const { return spec.label + "  " + spec.text (n); }
    float cap = kCap;
    void paint (juce::Graphics& g) override
    {
        const float ps = facade::pixelScale (g);
        const auto org = getPosition().toFloat();
        const float cy = 0.5f * (float) getHeight();
        const float hover = isMouseOver() || isMouseButtonDown() ? 1.0f : 0.92f;
        if (spec.isSwitch && spec.onIndex >= 0)
        {
            const bool on = norm() > 0.5f;
            const float d = std::round (juce::jmax (5.0f, D (22.0f) * ps)) / ps;
            const auto l = facade::layout (ps, "X", facade::orbitronBold, D (cap), 6, cy, org);
            const float y = std::round ((l.base - 0.5f * l.cap - 0.5f * d + org.y) * ps) / ps - org.y;
            g.setColour (on ? juce::Colour (0xff4fc3f7) : kSilk.withAlpha (0.28f));
            g.fillEllipse (0.0f, y, d, d);
            g.setColour (kSilk.withAlpha ((on ? 1.0f : 0.5f) * hover));
            facade::draw (g, spec.label, facade::orbitronBold, D (cap), 6, D (37.0f), cy, juce::Justification::left, 0.0f, org, true);
        }
        else { g.setColour (kSilk.withAlpha (hover)); facade::draw (g, value (norm()), facade::orbitronBold, D (cap), 6, 0.0f, cy, juce::Justification::left, 0.0f, org, true); }
        if (LearnBlink::shown (proc, learnIdx)) LearnBlink::draw (g, getLocalBounds().toFloat(), 3.0f);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showContextMenu (*this, learnIdx); return; }
        if (spec.isSwitch)
        {
            const int n = spec.options.size();
            const float next = spec.onIndex >= 0 ? (norm() > 0.5f ? 0.0f : 1.0f)
                                                 : (float) (((int) std::lround (spec.toFile (norm())) + 1) % n) / (float) juce::jmax (1, n - 1);
            attachment.setValueAsCompleteGesture (next);
            return;
        }
        dragging = true; startNorm = norm(); attachment.beginGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging) setNorm (startNorm - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 900.0f : 200.0f));
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragging) attachment.endGesture(); dragging = false; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (! spec.isSwitch) attachment.setValueAsCompleteGesture (spec.defNorm()); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (spec.isSwitch) return;
        attachment.beginGesture(); setNorm (norm() + w.deltaY * 0.05f); attachment.endGesture();
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
private:
    bool dragging = false;
    float startNorm = 0.0f;
};

class AmpireContent : public juce::Component,
                      public juce::FileDragAndDropTarget,
                      private juce::Timer
{
public:
    explicit AmpireContent (AmpireProcessor& p)
        : proc (p),
          library (p)
    {
        setSize (kW, kH);
        setOpaque (true);

        meterMain = juce::Colour (AmpireSettings::meterColour (JucePlugin_Name));
        meterSat  = juce::Colour (AmpireSettings::saturationColour (JucePlugin_Name));
        // pas de bouton de reglages : le menu complet (reglages, presets, couleurs, MIDI, taille) s'ouvre au clic droit

        // ---- plaque : potards (les commandes du plugin NAM officiel, ou celles de l'ampli d'une capture parametrique)
        for (int i = 0; i < 6; ++i) makeKnob (i, -1);
        // ---- facade : boutons. BYPASS allume = effet coupe ; A2 LITE allume = petite taille des captures A2 ; MIXFORM ouvre
        //      le panneau, allume quand MixForm agit sur le son ; STACK colle l'Impulse de la piste sous Ampire (REAPER)
        for (auto* b : { &bypass, &lite, &mixBtn, &stackBtn }) addAndMakeVisible (*b);
        bypass.place (kBtnXl, kBtnY1); lite.place (kBtnXl, kBtnY2); mixBtn.place (kBtnXr, kBtnY1); stackBtn.place (kBtnXr, kBtnY2);
        bypass.onClick = [this] { const bool on = ! bypassed(); gesture ("active", on ? 0.0f : 1.0f); showStatus (on ? "BYPASS   ON" : "BYPASS   OFF"); };
        lite.onClick = [this]
        {
            if (numSizes() != 2) { showStatus ("A2 LITE   only one size in this capture"); return; }
            gesture ("size", sizeStep() == 1 ? 0.0f : 1.0f);
            showStatus (sizeStep() == 1 ? "A2 FULL   (best quality)" : "A2 LITE   (less CPU)");
        };
        mixBtn.onClick = [this] { showMixFormMenu(); };
        stackBtn.onClick = [this] { if (auto* ed = findParentComponentOfClass<AmpireEditor>()) ed->toggleStack(); };

        // ---- ecran : menu (bibliotheque, capture precedente / suivante)
        for (auto* b : { &libBtn, &prevBtn, &nextBtn }) addAndMakeVisible (*b);
        libBtn.onClick = [this] { openLibrary (0); };
        prevBtn.onClick = [this] { proc.stepCapture (0, -1); };
        nextBtn.onClick = [this] { proc.stepCapture (0, +1); };

        // ---- ecran : reglages d'une capture parametrique sans potard (BOOST, PRESENCE, MASTER...)
        for (int c = capBoost; c < numCapSlots; ++c)
        {
            auto& l = lcdCtl[c - capBoost];
            l = std::make_unique<LcdControl> (proc, c);
            addChildComponent (*l);
            l->onValue = [this, k = l.get()] { if (k->isVisible() && ! proc.isApplyingDefaults()) showStatus (k->spec.label + "   " + k->spec.text (k->norm())); };
        }

        addChildComponent (library);
        library.setBounds (0, 0, kW, kH);
        library.onClose = [this] { askRepaint (getLocalBounds()); };
        addChildComponent (mixPanel);
        mixPanel.setBounds (0, 0, kW, kH);
        mixPanel.onClose = [this] { askRepaint (getLocalBounds()); };

        updateKnobSet();
        refreshInfos();
        applyGlow();
        refreshButtons();
        for (auto* b : { &bypass, &lite, &mixBtn, &stackBtn }) b->settle();
        startTimerHz (30);
    }

    ~AmpireContent() override = default;
    void openLibrary (int s) { if (mixPanel.isVisible()) mixPanel.close(); library.open (s); }
    // bouton MixForm (design v006) : ouvre le panneau MixForm (meme fenetre que la bibliotheque)
    void showMixFormMenu() { if (library.isVisible()) library.close(); mixPanel.open(); }
   #if AMPIRE_TOOL
    juce::Component* previewExpanded (bool scrolling) { library.previewExpanded (scrolling); return &library; }
    void previewMixForm() { mixPanel.open(); }
    void previewLibrary (int tab, bool signedIn) { library.previewDemo (signedIn); library.open (0); library.setTab (tab % 10); if (tab >= 10) library.previewDialog (tab / 10); }
   #endif

    // ---------------------------------------------------------------- dessin
    void paint (juce::Graphics& g) override
    {
        useAccent();
        lastPaintMs = juce::Time::getMillisecondCounter();
        repaintAskedMs = 0;
        g.fillAll (col::outer);
        if (bgCache.isValid())
        {
            g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
            g.drawImageTransformed (bgCache, juce::AffineTransform::scale ((float) kW / (float) bgCache.getWidth(), (float) kH / (float) bgCache.getHeight()));
        }
        else drawStatic (g, false);

        if (g.clipRegionIntersects (toInt (R (400.0f, 840.0f, 3200.0f, 905.0f)))) drawTitles (g);
        if (g.clipRegionIntersects (toInt (rRow[0]))) drawSlot (g, 0);
        drawStrip (g);
    }

    // ---- noms des potards (ceux de la capture parametrique quand elle a ses propres reglages)
    void drawTitles (juce::Graphics& g)
    {
        static const char* const names[6] = { "INPUT", "BASS", "MIDDLE", "TREBLE", "OUTPUT", "GAIN" };
        g.setColour (juce::Colours::white);
        for (int i = 0; i < 6; ++i)
        {
            const auto* c = knobControl (i);
            facade::draw (g, c != nullptr ? c->label : juce::String (names[i]), facade::orbitronBold, D (kTitleCap), 6, D (kKnobXd[i]), D (kTitleCy),
                          juce::Justification::horizontallyCentred, D (400.0f));
        }
    }
    // ---- inscriptions et traits fixes (dans le fond mis en cache) : graduations 0 a 10, echelles des vu-metres, filet, menu
    void drawFixed (juce::Graphics& g)
    {
        const float ps = facade::pixelScale (g);
        auto snap = [ps] (float v) { return std::round (v * ps) / ps; };
        const juce::Colour grey (0xffd8d9db);
        for (int i = 0; i < 6; ++i)
            for (int d = 0; d <= 10; ++d)
            {
                const float a = juce::degreesToRadians (-kSweep + 27.0f * (float) d), sn = std::sin (a), cs = -std::cos (a);
                g.setColour (grey.withAlpha (0.9f));
                g.drawLine (D (kKnobXd[i] + 114.0f * sn), D (kKnobYd + 114.0f * cs), D (kKnobXd[i] + 128.0f * sn), D (kKnobYd + 128.0f * cs), juce::jmax (D (3.0f), 1.0f / ps));
                g.setColour (grey);
                facade::draw (g, juce::String (d), facade::orbitronRegular, D (kDigitCap), 5, D (kKnobXd[i] + kDigitR * sn), D (kKnobYd + kDigitR * cs), juce::Justification::horizontallyCentred);
            }
        // vu-metres
        g.setColour (juce::Colours::white);
        facade::draw (g, "in", facade::orbitronBold, D (21.0f), 5, rMeterIn.getCentreX(), D (218.5f), juce::Justification::horizontallyCentred);
        facade::draw (g, "out", facade::orbitronBold, D (21.0f), 5, rMeterOut.getCentreX(), D (218.5f), juce::Justification::horizontallyCentred);
        const float ticks[7] = { 0.0f, -6.0f, -12.0f, -20.0f, -30.0f, -40.0f, -50.0f };
        for (float db : ticks)
        {
            const float y = rMeterIn.getBottom() - meterPos (db) * rMeterIn.getHeight();
            const juce::String lab ((int) db);
            const float th = 1.0f / ps * juce::jmax (1.0f, std::round (D (2.4f) * ps));
            g.setColour (grey.withAlpha (0.8f));
            g.fillRect (juce::Rectangle<float> (snap (D (334.0f)), snap (y - 0.5f * th), snap (D (6.0f)), th));
            g.fillRect (juce::Rectangle<float> (snap (D (3260.0f)), snap (y - 0.5f * th), snap (D (6.0f)), th));
            g.setColour (grey);
            // toujours deux pixels au moins entre le trait et le chiffre
            const float labIn = juce::jmax (D (345.0f), snap (D (334.0f)) + snap (D (6.0f)) + 2.0f / ps), labOut = juce::jmin (D (3255.0f), snap (D (3260.0f)) - 2.0f / ps);
            facade::drawTag (g, lab, D (18.0f) * ps < 5.5f ? facade::orbitronBold : facade::orbitronRegular, D (18.0f), 5, labIn, y, false, D (402.0f) - labIn, snap (y - 0.5f * th), th);
            facade::drawTag (g, lab, D (18.0f) * ps < 5.5f ? facade::orbitronBold : facade::orbitronRegular, D (18.0f), 5, labOut, y, true, labOut - D (3198.0f), snap (y - 0.5f * th), th);
        }
        // ecran : filet et cadre du menu
        g.setColour (juce::Colour (0xff3c3e40));
        const float lw = juce::jmax (1.0f, std::round (D (3.0f) * ps)) / ps;
        g.fillRect (juce::Rectangle<float> (snap (D (kDividerX)), snap (D (262.0f)), lw, snap (D (286.0f))));
        g.setColour (juce::Colour (0xff58595b));
        const float mw = juce::jmax (1.0f, std::round (D (2.0f) * ps)) / ps;
        const auto mr = juce::Rectangle<float>::leftTopRightBottom (snap (rMenu.getX()), snap (rMenu.getY()), snap (rMenu.getRight()), snap (rMenu.getBottom()));
        g.drawRoundedRectangle (mr.reduced (0.5f * mw), D (10.4f), mw);
    }

    // ---- captures A2 en plusieurs tailles : 2 = bouton A2 LITE ; 3 et plus (captures en paliers) = potard GAIN
    int numSizes() const { return info[0].loaded && info[0].meta.slimmable ? (int) info[0].meta.breakpoints.size() + 1 : 0; }
    const char* sizeParamId() const { return numSizes() > 2 ? "gainstep" : "size"; }
    bool bypassed() const { return proc.apvts.getRawParameterValue ("active")->load() < 0.5f; }
    void gesture (const char* id, float norm)
    {
        if (auto* prm = proc.apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (norm); prm->endChangeGesture(); }
    }
    void refreshButtons()
    {
        bypass.setLit (bypassed());
        lite.setLit (numSizes() == 2 && sizeStep() == 0);
        mixBtn.setLit (mixFormOn());
        refreshStack();
    }
    // ---- captures parametriques : reglage de l'ampli capture tenu par un potard (BASS, MIDDLE, TREBLE, GAIN), sinon nullptr
    static int capOfKnob (int i) { return i == 1 ? capBass : i == 2 ? capMiddle : i == 3 ? capTreble : i == 5 ? capGain : -1; }
    const CapControl* knobControl (int i) const { return capOfKnob (i) >= 0 && info[0].loaded ? info[0].meta.control (capOfKnob (i)) : nullptr; }
    juce::Rectangle<int> titleArea (int i) const { return toInt (R (kKnobXd[i] - 205.0f, 845.0f, kKnobXd[i] + 205.0f, 900.0f)); }

    // parametre commande par le potard i (depend de la capture chargee)
    const char* knobParam (int i) const
    {
        static const char* const ids[6] = { "input", "bass", "middle", "treble", "output", "gainstep" };
        const auto* c = knobControl (i);
        return c != nullptr ? kCapIds[c->slot] : ids[i];
    }
    // (re)cree le potard i ; z = rang parmi les composants, -1 = au-dessus
    void makeKnob (int i, int z)
    {
        static const int learns[6] = { AmpireProcessor::lInput, AmpireProcessor::lBass, AmpireProcessor::lMiddle, AmpireProcessor::lTreble, AmpireProcessor::lOutput, AmpireProcessor::lGainStep };
        const auto* c = knobControl (i);
        const char* id = knobParam (i);
        const bool vis = knobs[i] != nullptr && knobs[i]->isVisible();
        if (knobs[i] != nullptr) removeChildComponent (knobs[i].get());
        knobs[i] = std::make_unique<Knob> (proc, id, c != nullptr ? AmpireProcessor::learnForCap (c->slot) : learns[i]);
        knobIds[i] = id;
        auto* k = knobs[i].get();
        k->centre = { kKnobXd[i], kKnobYd };
        k->setBounds (toInt (R (kKnobXd[i] - 0.5f * kKnobBox, kKnobYd - 0.5f * kKnobBox, kKnobXd[i] + 0.5f * kKnobBox, kKnobYd + 0.5f * kKnobBox)));
        k->onValue = [this, i, k]
        {
            if (proc.isApplyingDefaults()) return;
            if (const auto* cc = knobControl (i)) { showStatus (cc->label + "   " + cc->text (k->norm())); return; }
            if (i == 5)
            {
                if (numSizes() > 2) showStatus ("GAIN   step " + juce::String (sizeStep() + 1) + " / " + juce::String (numSizes()));
                else if (k->isMouseButtonDown()) showStatus ("GAIN   fixed in this capture");
                return;
            }
            static const char* const names[5] = { "INPUT", "BASS", "MIDDLE", "TREBLE", "OUTPUT" };
            const auto& prm = k->param;
            showStatus (juce::String (names[i]) + "   " + ((i == 0 || i == 4) && prm.convertFrom0to1 (prm.getValue()) > 0.04f ? "+" : "") + prm.getText (prm.getValue(), 32) + " " + prm.getLabel());
        };
        addChildComponent (*k, z);
        k->setVisible (vis);
    }

    // chaque potard est rattache au bon parametre a chaque changement de capture (ses reglages, son MIDI Learn)
    void rebindKnobs()
    {
        for (int i : { 1, 2, 3, 5 })
        {
            const auto* c = knobControl (i);
            if (knobIds[i] != knobParam (i)) makeKnob (i, getIndexOfChildComponent (knobs[i].get()));   // meme rang : jamais par-dessus la bibliotheque ou MixForm
            auto& k = *knobs[i];
            k.startNormValue = c != nullptr ? c->defNorm() : -1.0f;
            k.locked = i == 5 && c == nullptr && numSizes() < 3;
            // le repere montre la valeur de l'ampli sur la graduation 0..10 (ex. 1 a 10 : le minimum est sur 1)
            if (c != nullptr && c->lo >= 0.0 && c->hi <= 10.0 && c->hi > 2.0) k.dial = [cc = *c] (float n) { return cc.toFile (n); };
            else k.dial = nullptr;
            k.repaint();
            askRepaint (titleArea (i));
        }
        placeLcdControls (pixels);
    }
    // reglages sans potard : une ligne en bas de l'ecran, a gauche du filet (4 au plus), les suivants a droite
    bool rightRow = false;                                  // des reglages a droite du filet (plus de quatre)
    void placeLcdControls (float ps)
    {
        std::vector<LcdControl*> v;
        for (int c = capBoost; c < numCapSlots; ++c)
        {
            auto& l = *lcdCtl[c - capBoost];
            const auto* cc = info[0].loaded ? info[0].meta.control (c) : nullptr;
            if (cc != nullptr) { l.spec = *cc; v.push_back (&l); }
            l.setVisible (cc != nullptr);
        }
        const float rowCy = infoRows (ps).row;
        auto row = [ps, rowCy] (std::vector<LcdControl*> r, float x0, float w)
        {
            if (r.empty()) return;
            float cap = LcdControl::kCap, total = 0.0f;
            float gap = D (56.0f);
            for (;; cap -= 1.0f)
            {
                total = gap * (float) (r.size() - 1);
                for (auto* l : r) total += l->widthFor (ps, cap);
                if (total <= D (w) || cap <= 20.0f) break;
            }
            if (total > D (w) && r.size() > 1)                       // toujours trop large : on resserre
                gap = juce::jmax (D (30.0f), gap - (total - D (w)) / (float) (r.size() - 1));
            float x = D (x0);
            for (auto* l : r)
            {
                const float lw = l->widthFor (ps, cap);
                l->cap = cap;
                l->setBounds (juce::Rectangle<int> (juce::roundToInt (x), juce::roundToInt (D (rowCy - 36.0f)), (int) std::ceil (lw * 1.03f) + 6, juce::roundToInt (D (72.0f))));
                l->repaint();
                x += lw + gap;
            }
        };
        const size_t left = juce::jmin ((size_t) 4, v.size());
        rightRow = v.size() > left;
        row ({ v.begin(), v.begin() + (long) left }, kInfoX, kDividerX - 40.0f - kInfoX);
        row ({ v.begin() + (long) left, v.end() }, 2170.0f, 690.0f);
    }
    int sizeStep() const
    {
        const auto& bp = info[0].meta.breakpoints;
        const double v = proc.apvts.getParameter (sizeParamId())->getValue();      // valeur deja a jour pendant onValue (plage 0..1)
        for (size_t i = 0; i < bp.size(); ++i) if (v < bp[i]) return (int) i;
        return (int) bp.size();
    }
    bool mixFormOn() const { auto* v = proc.apvts.getRawParameterValue (mixform::kOn); return v != nullptr && v->load() > 0.5f; }
public:
    // couleur et halo des boutons allumes (reglages « LED colour » et « LED glow »)
    juce::Colour ledColour { AmpireSettings::ledColour (JucePlugin_Name) };
    float ledGlow = AmpireSettings::glowAttr (JucePlugin_Name, "ledGlow", 1.0f);
    float screenGlow = 0.0f;
    void applyGlow() { for (auto* b : { &bypass, &lite, &mixBtn, &stackBtn }) b->setGlow (ledColour, ledGlow); }
    bool stackAvailable = false, stackOn = false;
    void refreshStack() { stackBtn.setLit (stackAvailable && stackOn); }
private:
public:
    // lignes de la case de gauche (milieu des capitales) : le bloc entier est centre en hauteur dans l'ecran, qu'il ait trois
    // ou quatre lignes (reglages d'une capture parametrique), et que le nom tienne sur une ligne ou sur deux
    struct InfoRows { float title, l2, l3, row; bool two; };
    InfoRows infoRows (float ps) const
    {
        const auto& m = info[0].meta;
        const float wInfo = D (kDividerX - 50.0f - kInfoX);
        const auto name = m.title.isNotEmpty() ? m.title : m.fileName;
        bool row = false;
        if (info[0].loaded) for (int c = capBoost; c < numCapSlots; ++c) row = row || m.control (c) != nullptr;
        InfoRows y { 23.0f, 101.0f, 163.0f, 231.0f, false };
        if (info[0].loaded && facade::layout (ps, name, facade::orbitronBold, D (36.0f), 8, 0.0f).width > wInfo) y = { 43.0f, 140.0f, 202.0f, 270.0f, true };
        const float top = kLcdMidY - 0.5f * (row ? y.row + 13.5f : y.l3 + 13.0f);
        y.title += top; y.l2 += top; y.l3 += top; y.row += top;
        return y;
    }
    void drawSlot (juce::Graphics& g, int s)
    {
        const auto& inf = info[s];
        const auto& m = inf.meta;
        const float ps = facade::pixelScale (g);
        const float x = D (kInfoX), wInfo = D (kDividerX - 50.0f - kInfoX);
        const bool showErr = inf.error.isNotEmpty() && juce::Time::getMillisecondCounter() < errUntil[s];
        const auto rows = infoRows (ps);
        auto title = [&] (const juce::String& t, float alpha)
        {
            g.setColour (kSilk.withAlpha (alpha));
            // nom trop long pour une ligne : deux lignes, plutot que des lettres minuscules
            if (! rows.two)
                facade::draw (g, t, facade::orbitronBold, D (46.0f), 8, x, D (rows.title), juce::Justification::left, wInfo, {}, true);
            else facade::drawLines (g, t, facade::orbitronBold, D (34.0f), 8, x, D (rows.title), juce::Justification::left, wInfo, 2, D (52.0f));
        };
        auto line2 = [&] (const juce::String& t, float alpha) { g.setColour (kSilk.withAlpha (alpha)); facade::draw (g, t, facade::lineFace (ps, D (27.0f)), D (27.5f), 6, x, D (rows.l2), juce::Justification::left, wInfo, {}, true); };
        auto line3 = [&] (const juce::String& t, float alpha) { g.setColour (kSilk.withAlpha (alpha)); facade::draw (g, t, facade::lineFace (ps, D (27.0f)), D (26.0f), 6, x, D (rows.l3), juce::Justification::left, wInfo, {}, true); };
        if (showErr)
        {
            g.setColour (col::err);
            facade::drawLines (g, inf.error, facade::orbitronBold, D (31.0f), 7, x, D (kLcdMidY), juce::Justification::left, wInfo, 4);
        }
        else if (inf.loaded)
        {
            title (m.title.isNotEmpty() ? m.title : m.fileName, 1.0f);
            const auto mk = m.gearMake.trim(), md = m.gearModel.trim();
            const auto gear = md.containsIgnoreCase (mk) ? md : mk.containsIgnoreCase (md) ? mk : mk + " " + md;      // marque deja dans le modele (ou l'inverse)
            juce::StringArray l2;
            if (gear.isNotEmpty()) l2.add (gear);
            if (m.gearType.isNotEmpty()) l2.add (m.gearType.replace ("_", " "));
            if (m.toneType.isNotEmpty()) l2.add (m.toneType.replace ("_", " "));
            line2 (l2.isEmpty() ? juce::String ("no gear information") : l2.joinIntoString (dotSep()), 0.92f);
            juce::String fmt = m.family;
            if (m.slimmable && ! m.breakpoints.empty())
            {
                const int idx = sizeStep(), nSizes = numSizes();
                fmt << (nSizes == 2 ? (idx == 1 ? " FULL" : " LITE") : " STEP " + juce::String (idx + 1) + "/" + juce::String (nSizes));
            }
            else if (m.variant.isNotEmpty()) fmt << " " << m.variant.toUpperCase();
            juce::String k = juce::String (m.sampleRate / 1000.0, 1); if (k.endsWith (".0")) k = k.dropLastCharacters (2);
            fmt << dotSep() << k << " kHz";
            if (inf.osFactor > 1) fmt << dotSep() << "AA " << inf.osFactor << "x";
            if (m.hasInputLevel) fmt << dotSep() << "cal " << juce::String (m.inputLevel, 1) << " dBu";
            if (m.esr >= 0.0) fmt << dotSep() << "ESR " << juce::String (m.esr, 4);
            if (inf.fromEmbedded) fmt << dotSep() << "project copy";
            line3 (fmt, 0.80f);
        }
        else if (inf.loading) title ("LOADING...", 0.92f);
        else
        {
            title ("EMPTY", 0.45f);
            line2 ("Click here to open the library, use the arrows,", 0.45f);
            line3 ("or drop a .nam or .pnam file (NAM A1 / A2)", 0.45f);
        }
        if (dropHover == s) { g.setColour (kSilk.withAlpha (0.8f)); g.drawRoundedRectangle (rLcd[s].reduced (D (14.0f)), D (12.0f), 1.5f); }
    }

    // teinte du reflet : l'ambre vire a l'orange dans le biseau sombre (sinon il parait olive) ; les autres couleurs ne changent pas
    static juce::Colour glowTint (juce::Colour c)
    {
        const float cr = c.getFloatRed(), cg = c.getFloatGreen(), cb = c.getFloatBlue();
        if (cr <= 0.0f || cg > cr || cb > cg) return c;
        const float t = cg / cr, limit = t < 0.8f ? 0.5f : 0.5f + 2.5f * (t - 0.8f);
        return juce::Colour::fromFloatRGBA (cr, juce::jmin (cg, cr * limit), cb, 1.0f);
    }

    // reflet de la barre dans le biseau de la fenetre, calcule pixel par pixel. Le biseau est en perspective : il s'ouvre du
    // verre vers la facade, donc le reflet est un trapeze (chaque LED s'ecarte du milieu en allant vers l'exterieur).
    // Meme intensite moyenne du haut en bas de la barre ; rugosite 0,5 : lignes fondues, de plus en plus vers l'exterieur.
    template <typename ColourOf>
    void drawBevelGlow (juce::Graphics& g, float ps, Bevel bevel, float bottomPx, float pitch, float gapPx, int numLeds, int lit, int pk, float peakAlpha, ColourOf&& colour)
    {
        if (lit <= 0 && pk < 0) return;
        const float xo = D (bevel.outer) * ps, xi = D (bevel.inner) * ps, mid = D (kBevelMidY) * ps;
        const float xl = juce::jmin (xo, xi), xr = juce::jmax (xo, xi);
        const int x0 = (int) std::floor (xl), x1 = (int) std::ceil (xr);
        const int highest = juce::jmax (lit - 1, pk);
        const float topPx = bottomPx - (float) (highest + 1) * pitch;
        const int y0 = (int) std::floor (mid + (topPx - mid) * kBevelSpread - 4.0f * pitch), y1 = (int) std::ceil (mid + (bottomPx - mid) * kBevelSpread + 3.0f * pitch);
        if (x1 <= x0 || y1 <= y0) return;
        juce::Image img (juce::Image::ARGB, x1 - x0, y1 - y0, true);
        {
            juce::Image::BitmapData d (img, juce::Image::BitmapData::writeOnly);
            static const auto* smooth = []                                       // integrale de la gaussienne, de -4 a 4 (jamais detruite)
            {
                auto* t = new std::array<float, 514>();
                for (int i = 0; i < 514; ++i) (*t)[(size_t) i] = 0.5f * (1.0f + (float) std::erf (((double) i / 64.0 - 4.0) * 0.70710678));
                return t;
            }();
            auto step = [] (float v)
            {
                const float p = juce::jlimit (0.0f, 511.99f, (v + 4.0f) * 64.0f);
                const int i = (int) p;
                return (*smooth)[(size_t) i] + (p - (float) i) * ((*smooth)[(size_t) i + 1] - (*smooth)[(size_t) i]);
            };
            struct Rgb { float r, g, b; };
            std::vector<Rgb> tint ((size_t) numLeds);
            for (int i = 0; i < numLeds; ++i) { const auto c = glowTint (colour (i)); tint[(size_t) i] = { c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() }; }
            for (int x = x0; x < x1; ++x)
            {
                const float cover = juce::jmin (xr, (float) (x + 1)) - juce::jmax (xl, (float) x);          // bord du biseau : part du pixel
                const float u = juce::jlimit (0.0f, 1.0f, ((float) x + 0.5f - xi) / (xo - xi));             // 0 cote verre, 1 cote facade
                const float open = 1.0f + (kBevelSpread - 1.0f) * u, sigma = juce::jmax (0.6f, pitch * kGlowRough * (0.56f + 0.66f * u));
                const float side = cover * std::exp (-0.5f * (u - 0.20f) * (u - 0.20f) / (0.62f * 0.62f));   // s'eteint doucement vers la facade
                for (int y = y0; y < y1; ++y)
                {
                    const float yy = mid + ((float) y + 0.5f - mid) / open;                                  // meme point, ramene sur la barre
                    float cr = 0.0f, cg = 0.0f, cb = 0.0f, sum = 0.0f;
                    auto add = [&] (int i, float a) { const auto& c = tint[(size_t) i]; cr += a * c.r; cg += a * c.g; cb += a * c.b; sum += a; };
                    const int near = (int) std::floor ((bottomPx - yy) / pitch);
                    for (int i = juce::jmax (0, near - 4); i <= juce::jmin (lit - 1, near + 4); ++i)
                    {
                        const float b = bottomPx - (float) i * pitch, t = b - pitch + gapPx;
                        add (i, 0.504f * kGlowVis[juce::jlimit (0, 47, i * 48 / numLeds)] * (step ((yy - t) / sigma) - step ((yy - b) / sigma)));
                    }
                    if (pk >= 0)
                    {
                        const float e = (yy - (bottomPx - ((float) pk + 0.5f) * pitch + 0.5f * gapPx)) / (1.35f * pitch);
                        if (std::abs (e) < 3.5f) add (pk, 0.324f * peakAlpha * std::exp (-0.5f * e * e));
                    }
                    if (sum <= 0.002f) continue;
                    const float a = juce::jmin (1.0f, sum) * side, k = 255.0f * a / sum;
                    auto* px = reinterpret_cast<juce::PixelARGB*> (d.getPixelPointer (x - x0, y - y0));
                    px->setARGB ((juce::uint8) juce::roundToInt (255.0f * a), (juce::uint8) juce::roundToInt (k * cr), (juce::uint8) juce::roundToInt (k * cg), (juce::uint8) juce::roundToInt (k * cb));
                }
            }
        }
        g.drawImageTransformed (img, juce::AffineTransform::scale (1.0f / ps).translated ((float) x0 / ps, (float) y0 / ps));
    }

    void drawMeter (juce::Graphics& g, juce::Rectangle<float> r, Bevel bevel, float level, float peak, float peakAlpha, bool clip)
    {
        // Segments cales sur les pixels : pas entier d'au moins 3 pixels (2 allumes, 1 noir), donc jamais flous ;
        // environ 51 segments, comme la maquette, des que la fenetre est assez grande.
        const float ps = facade::pixelScale (g);
        const int hPx = juce::roundToInt (r.getHeight() * ps), pitch = juce::jmax (3, juce::roundToInt (r.getHeight() * ps / 51.0f)), N = juce::jmax (1, hPx / pitch);
        const int gapPx = juce::jmax (1, juce::roundToInt ((float) pitch * 0.30f));
        const float bottom = std::round (r.getBottom() * ps), x0 = std::round (r.getX() * ps) / ps, w = std::round (r.getWidth() * ps) / ps;
        const float h = (float) pitch / ps, ledH = (float) (pitch - gapPx) / ps;
        auto led = [&] (int i) { return juce::Rectangle<float> (x0, (bottom - (float) ((i + 1) * pitch) + (float) gapPx) / ps, w, ledH); };
        auto colour = [&] (int i) { const float t = juce::jlimit (0.0f, 1.0f, ((float) i / (float) N - 0.84f) / 0.10f); return meterMain.interpolatedWith (meterSat, t); };
        const int lit = juce::jlimit (0, N, juce::roundToInt (meterPos (juce::Decibels::gainToDecibels (level, -100.0f)) * (float) hPx / (float) pitch));
        const int pk = juce::jlimit (-1, N - 1, juce::roundToInt (meterPos (juce::Decibels::gainToDecibels (peak, -100.0f)) * (float) hPx / (float) pitch) - 1);
        const bool showPk = pk >= lit && peakAlpha > 0.01f && peak > 0.0f;
        const int top = juce::jmax (2, N / 17);                              // ecretage : haut de la barre

        drawBevelGlow (g, ps, bevel, bottom, (float) pitch, (float) gapPx, N, lit, showPk ? pk : -1, peakAlpha, colour);
        // LEDs eteintes
        for (int i = 0; i < N; ++i)
            if (! (i < lit || (showPk && i == pk) || (clip && i >= N - top))) { g.setColour (colour (i).withMultipliedBrightness (0.17f)); g.fillRect (led (i)); }
        // lueur douce autour de la barre
        if (lit > 0)
        {
            const float y = led (lit - 1).getY(), b = led (0).getBottom();
            for (float e : { D (7.0f), D (4.0f) }) { g.setColour (meterMain.withAlpha (0.07f)); g.fillRoundedRectangle (x0 - e, y - e, w + 2 * e, b - y + 2 * e, e); }
        }
        for (int i = 0; i < lit; ++i) { g.setColour (colour (i)); g.fillRect (led (i)); }
        if (showPk) { g.setColour (colour (pk).interpolatedWith (juce::Colour (0xfffff8e6), 0.85f).withAlpha (peakAlpha)); g.fillRect (led (pk)); }
        if (clip) for (int i = N - top; i < N; ++i) { g.setColour (juce::Colour (0xffff2a1a)); g.fillRect (led (i)); }
    }

    void drawStrip (juce::Graphics& g)
    {
        drawMeter (g, rMeterIn, kBevelIn, shownIn, peakIn, peakAlphaIn, clipIn);
        drawMeter (g, rMeterOut, kBevelOut, shownOut, peakOut, peakAlphaOut, clipOut);

        if (! g.clipRegionIntersects (toInt (rStatus))) return;
        // etat : message (reglage en cours, preset, MIDI Learn), sinon CPU / latence
        const auto st = statusText();
        const float midY = rightRow ? kStatusLineCy - 45.0f : kStatusLineCy;          // des reglages dessous : on remonte
        if (st.isNotEmpty())
        {
            g.setColour (kSilk);
            const float ps = facade::pixelScale (g);
            if (facade::layout (ps, st, facade::orbitronBold, D (33.0f), 7, 0.0f).width <= D (610.0f))
                facade::draw (g, st, facade::orbitronBold, D (33.0f), 7, D (kStatusCx), D (midY), juce::Justification::horizontallyCentred, 0.0f, {}, true);
            else facade::drawLines (g, st, facade::orbitronBold, D (30.0f), 7, D (kStatusCx), D (midY), juce::Justification::horizontallyCentred, D (680.0f), 3);
        }
        else
        {
            g.setColour (kSilk.withAlpha (0.92f));
            const int lat = proc.getReportedLatency();
            const double ms = 1000.0 * lat / juce::jmax (1.0, proc.getHostRate());
            juce::String k = juce::String (proc.getHostRate() / 1000.0, 1); if (k.endsWith (".0")) k = k.dropLastCharacters (2);
            const auto rate = dotSep() + k + " kHz" + (osShown > 1 ? dotSep() + "AA " + juce::String (osShown) + "x" : juce::String());
            const auto delay = "LATENCY " + (lat == 0 ? juce::String ("0 (none added)") : juce::String (lat) + " smp " + juce::String (ms, 2) + " ms");
            const float ps = facade::pixelScale (g);
            // une seule taille pour les deux lignes, calculee sur la charge la plus large : elle ne bouge pas quand le CPU change
            const auto face = facade::lineFace (ps, D (27.0f));
            const float cap = juce::jmin (facade::fitCap (ps, "CPU 88.8 %" + rate, face, D (26.0f), 6, D (kStatusW)),
                                          facade::fitCap (ps, delay, face, D (26.0f), 6, D (kStatusW)));
            facade::draw (g, "CPU " + juce::String (shownCpu, 1) + " %" + rate, face, cap, 6, D (kStatusCx), D (midY - 34.0f), juce::Justification::horizontallyCentred, D (kStatusW), {}, true);
            facade::draw (g, delay, face, cap, 6, D (kStatusCx), D (midY + 34.0f), juce::Justification::horizontallyCentred, D (kStatusW), {}, true);
        }
    }

    // ---------------------------------------------------------------- fond (sans cache : premiere image, avant le timer)
    void drawStatic (juce::Graphics& g, bool)
    {
        const auto& bg = Art::get().bg;
        const float ps = facade::pixelScale (g);
        const auto img = facade::sized (bg, juce::jmax (64, juce::roundToInt ((float) kW * ps)), juce::jmax (32, juce::roundToInt ((float) kH * ps)), true);
        g.drawImage (img, juce::Rectangle<float> (0, 0, (float) kW, (float) kH));
        drawFixed (g);
    }

    // ---------------------------------------------------------------- souris / fichiers
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        if (e.mods.isPopupMenu())
        {
            showGearMenu (*this);
            return;
        }
        if (rLcd[0].contains (p)) { openLibrary (0); return; }
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (auto& f : files) if (juce::File (f).hasFileExtension ("nam;pnam") || juce::File (f).isDirectory()) return true;
        return false;
    }
    void fileDragMove (const juce::StringArray&, int x, int y) override
    {
        const int s = slotAt ({ (float) x, (float) y });
        if (s != dropHover) { dropHover = s; repaint(); }
    }
    void fileDragExit (const juce::StringArray&) override { dropHover = -1; repaint(); }
    void filesDropped (const juce::StringArray& files, int x, int y) override
    {
        int s = slotAt ({ (float) x, (float) y });
        dropHover = -1;
        juce::Array<juce::File> nams;
        for (auto& f : files)
        {
            const juce::File file (f);
            if (file.isDirectory()) { for (auto& c : file.findChildFiles (juce::File::findFiles, false, "*.nam;*.pnam")) nams.add (c); }
            else if (file.hasFileExtension ("nam;pnam")) nams.add (file);
        }
        auto byName = [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; };
        std::sort (nams.begin(), nams.end(), byName);
        if (! nams.isEmpty())
        {
            juce::ignoreUnused (s, y);
            proc.loadCapture (0, nams[0]);
        }
        repaint();
    }

    void editorResized() { resizeSettle = 4; }
    void useAccent() const { col::accent = juce::Colour (proc.accentColour.load()); }
    void showStatus (const juce::String& s) { statusMsg = s; statusUntil = juce::Time::getMillisecondCounter() + 1800; askRepaint (toInt (rStatus)); }

private:
    void updateKnobSet()
    {
        for (int i = 0; i < 6; ++i) knobs[i]->setVisible (true);
        bgCache = {};                                   // gravures (PRESENCE / DI LOW) : fond recalcule par le timer
        resizeSettle = juce::jmax (resizeSettle, 1);
        askRepaint (getLocalBounds());
    }

    int slotAt (juce::Point<float> p) const
    {
        if (rRow[0].contains (p) || rMeterWinIn.contains (p) || rMeterWinOut.contains (p)) return 0;
        return -1;
    }

    void chooseFile (int s)
    {
        chooser = std::make_unique<juce::FileChooser> (juce::String ("Load NAM capture ") + (s == 0 ? "A" : "B"), proc.startFolder (s), "*.nam;*.pnam");
        juce::Component::SafePointer<AmpireContent> sp (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [sp, s] (const juce::FileChooser& fc)
        {
            if (sp == nullptr) return;
            const auto f = fc.getResult();
            if (f.existsAsFile()) sp->proc.loadCapture (s, f);
        });
    }

    void slotMenu (int s)
    {
        juce::PopupMenu m;
        const auto inf = proc.getSlotInfo (s);
        m.addSectionHeader (juce::String ("Capture ") + (s == 0 ? "A" : "B"));
        m.addItem (1, "Open Library...");
        m.addItem (2, "Load File...");
        m.addItem (3, "Previous Capture In Folder", inf.loaded);
        m.addItem (4, "Next Capture In Folder", inf.loaded);
        m.addItem (5, "Show In Folder", inf.loaded && juce::File (inf.meta.path).existsAsFile());
        m.addItem (6, "Favourite", inf.loaded, proc.library.isFavourite (inf.meta.path));
        m.addItem (7, "Clear", inf.loaded);
        if (inf.loaded) { m.addSeparator(); m.addItem (8, inf.meta.formatLine(), false); }
        juce::Component::SafePointer<AmpireContent> sp (this);
        MenuStyle::styled (m, menuLookFor (this)).showMenuAsync (juce::PopupMenu::Options(), [sp, s, path = inf.meta.path] (int r)
        {
            if (sp == nullptr) return;
            if (r == 1) sp->openLibrary (s);
            else if (r == 2) sp->chooseFile (s);
            else if (r == 3) sp->proc.stepCapture (s, -1);
            else if (r == 4) sp->proc.stepCapture (s, +1);
            else if (r == 5) juce::File (path).revealToUser();
            else if (r == 6) sp->proc.library.toggleFavourite (path);
            else if (r == 7) sp->proc.clearCapture (s);
        });
    }

    void presetMenuAt (juce::Component* near)
    {
        juce::PopupMenu m;
        const auto names = proc.getPresetNames();
        const auto cur = proc.getPresetName();
        m.addItem (1, "Init (Empty)");
        m.addSeparator();
        if (names.isEmpty()) m.addItem (2, "No preset saved yet", false);
        for (int i = 0; i < names.size(); ++i) m.addItem (100 + i, names[i], true, names[i] == cur);
        m.addSeparator();
        m.addItem (3, "Save Preset As...");
        m.addItem (4, "Save \"" + cur + "\"", cur.isNotEmpty());
        m.addItem (5, "Delete \"" + cur + "\"", cur.isNotEmpty());
        m.addItem (6, "Open Presets Folder");
        juce::Component::SafePointer<AmpireContent> sp (this);
        MenuStyle::styled (m, menuLookFor (this)).showMenuAsync (juce::PopupMenu::Options(), [sp, names, cur] (int r)
        {
            if (sp == nullptr) return;
            auto& p = sp->proc;
            if (r == 1) p.initPreset();
            else if (r == 3) sp->askPresetName();
            else if (r == 4) p.savePreset (cur);
            else if (r == 5) p.deletePreset (cur);
            else if (r == 6) { AmpireProcessor::presetFolder().createDirectory(); AmpireProcessor::presetFolder().startAsProcess(); }
            else if (r >= 100 && r - 100 < names.size()) p.loadPreset (names[r - 100]);
            sp->repaint();
        });
    }

    void askPresetName()
    {
        auto* aw = new juce::AlertWindow ("Save Preset", "Preset name (captures and IR are saved inside the preset):", juce::MessageBoxIconType::NoIcon);
        aw->addTextEditor ("name", proc.getPresetName().isNotEmpty() ? proc.getPresetName() : juce::String ("My rig"));
        if (auto* te = aw->getTextEditor ("name")) te->setLookAndFeel (menuLookFor (this));   // clic droit : menu standard du plugin
        aw->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<AmpireContent> sp (this);
        aw->enterModalState (true, juce::ModalCallbackFunction::create ([sp, aw] (int r)
        {
            if (r == 1 && sp != nullptr)
            {
                sp->proc.savePreset (aw->getTextEditorContents ("name"));
                sp->showStatus ("Preset saved: " + sp->proc.getPresetName());
            }
        }), true);
    }

    juce::String statusText() const
    {
        const int lt = proc.learnTarget.load();
        if (lt >= 0) return juce::String ("MIDI LEARN: move a control for ") + proc.learnName (lt);
        const auto now = juce::Time::getMillisecondCounter();
        if (learnMsg.isNotEmpty() && now < learnMsgUntil) return learnMsg;
        if (statusMsg.isNotEmpty() && now < statusUntil) return statusMsg;
        return {};
    }

    void refreshInfos()
    {
        for (int s = 0; s < 1; ++s)
        {
            const auto old = info[s].error;
            info[s] = proc.getSlotInfo (s);
            if (info[s].error.isNotEmpty() && info[s].error != old) errUntil[s] = juce::Time::getMillisecondCounter() + 5000;
            rebindKnobs();
            refreshButtons();
        }
        drawnInfoVersion = proc.getInfoVersion();
    }

    void askRepaint (juce::Rectangle<int> r)
    {
        repaint (r);
        if (repaintAskedMs == 0) repaintAskedMs = juce::Time::getMillisecondCounter();
    }

    void updateBackgroundCache (AmpireEditor& ed, juce::uint32 now)
    {
        if (now - lastScaleCheck >= 250)
        {
            lastScaleCheck = now;
            const float sc = juce::Component::getApproximateScaleFactorForComponent (&ed);
            if (std::abs (sc - displayScale) > 0.001f) { displayScale = sc; resizeSettle = juce::jmax (resizeSettle, 1); }
        }
        if (resizeSettle > 0 && --resizeSettle == 0)
        {
            const float px = (float) ed.getWidth() / kVisW * displayScale;
            const int tw = juce::jlimit (64, kW * 4, (int) std::lround (kW * px));
            const int th = juce::jlimit (32, kH * 4, (int) std::lround (kH * px));
            if (! bgCache.isValid() || bgCache.getWidth() != tw || bgCache.getHeight() != th)
            {
                juce::Image img (juce::Image::RGB, tw, th, true);
                {
                    juce::Graphics g (img);
                    g.drawImageAt (facade::shrink (Art::get().bg, tw, th, true), 0, 0);
                    g.addTransform (juce::AffineTransform::scale ((float) tw / (float) kW, (float) th / (float) kH));
                    drawFixed (g);
                }
                bgCache = img;
                pixels = px;
                placeLcdControls (px);
                askRepaint (getLocalBounds());
            }
        }
    }

    void timerCallback() override
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (auto* ed = findParentComponentOfClass<AmpireEditor>())
        {
            ed->checkRenderer();
            updateBackgroundCache (*ed, now);
            if (++stackTick >= 15) { stackTick = 0; ed->updateStack(); }   // Impulse sur la piste ? (2 fois par seconde)
            if (repaintAskedMs != 0 && now - repaintAskedMs > 1500 && isShowing())
            {
                repaintAskedMs = 0;
                ed->resetRenderer();
                repaint();
            }
        }

        refreshButtons();

        if (proc.getInfoVersion() != drawnInfoVersion)
        {
            refreshInfos();
            askRepaint (toInt (rRow[0]));
        }
        for (int s = 0; s < 1; ++s)
            if (errUntil[s] != 0 && now > errUntil[s]) { errUntil[s] = 0; askRepaint (toInt (rRow[s])); }

        const auto pv = proc.getPresetVersion();
        if (pv != drawnPresetVersion)
        {
            drawnPresetVersion = pv;
            const auto pn = proc.getPresetName();
            if (pn.isNotEmpty()) showStatus ("PRESET   " + pn);
        }

        // vu-metres, CPU
        auto decay = [] (float& shown, float peak) { shown = juce::jmax (peak, shown * 0.80f); };
        const float pin = nhTakeLevel (proc.meterIn), pout = nhTakeLevel (proc.meterOut);
        const float oi = shownIn, oo = shownOut;
        decay (shownIn, pin); decay (shownOut, pout);
        // memoire de crete : maintenue 2 s puis effacee en fondu (0,5 s) ; un nouveau maximum la remplace
        auto hold = [now] (float& pk, float& alpha, juce::uint32& until, float v)
        {
            if (v >= pk || alpha <= 0.0f) { if (v > 1e-5f) { pk = v; until = now + 2000; alpha = 1.0f; } return; }
            if (now > until) { alpha = juce::jmax (0.0f, 1.0f - (float) (now - until) / 500.0f); if (alpha <= 0.0f) pk = 0.0f; }
        };
        const float opi = peakIn, opo = peakOut, oai = peakAlphaIn, oao = peakAlphaOut;
        hold (peakIn, peakAlphaIn, peakInUntil, shownIn); hold (peakOut, peakAlphaOut, peakOutUntil, shownOut);
        if (proc.clipIn.exchange (false)) { clipIn = true; clipInUntil = now + 1500; }
        if (proc.clipOut.exchange (false)) { clipOut = true; clipOutUntil = now + 1500; }
        if (clipIn && now > clipInUntil) clipIn = false;
        if (clipOut && now > clipOutUntil) clipOut = false;
        if (std::abs (oi - shownIn) > 1e-4f || std::abs (oo - shownOut) > 1e-4f || std::abs (opi - peakIn) > 1e-4f || std::abs (opo - peakOut) > 1e-4f
            || oai != peakAlphaIn || oao != peakAlphaOut || clipIn || clipOut || clipDrawn)
        {
            askRepaint (toInt (rMeterWinIn));
            askRepaint (toInt (rMeterWinOut));
            clipDrawn = clipIn || clipOut;
        }
        if (now - lastCpuMs > 500)
        {
            lastCpuMs = now;
            const float c = juce::jlimit (0.0f, 999.0f, proc.cpuLoad.load() * 100.0f);
            const int os = (int) std::lround (proc.apvts.getRawParameterValue ("oversample")->load());
            const int osf = os == 2 ? 4 : os == 1 ? 2 : 1;
            const int lat = proc.getReportedLatency();
            if (std::abs (c - shownCpu) > 0.05f || osf != osShown || lat != shownLat)
            {
                shownCpu = c; osShown = osf; shownLat = lat;
                askRepaint (toInt (rStatus));
            }
        }

        const int learned = proc.lastLearned.exchange (-1);
        if (learned >= 0)
        {
            learnMsg = proc.learnName (learned) + " = " + proc.learnAssignText (learned);
            learnMsgUntil = now + 2000;
        }
        const int lt = proc.learnTarget.load();
        const bool blink = lt >= 0 && (now / 250) % 2 == 0;
        if (lt != drawnLearn || blink != drawnBlink)
        {
            for (auto* c : getChildren()) if (c != &library) c->repaint();
            drawnLearn = lt; drawnBlink = blink;
        }

        const auto st = statusText();
        if (st != drawnStatus) { drawnStatus = st; askRepaint (toInt (rStatus)); }
    }

    AmpireProcessor& proc;
    std::unique_ptr<Knob> knobs[6];
    juce::String knobIds[6];                 // parametre commande par chaque potard (depend de la capture chargee)
    std::unique_ptr<LcdControl> lcdCtl[numCapSlots - capBoost];   // reglages parametriques dans l'ecran
    PushBtn bypass { proc, "BYPASS", AmpireProcessor::lActive }, lite { proc, "A2 LITE", AmpireProcessor::lSize }, mixBtn { proc, "MIXFORM", -1 }, stackBtn { proc, "STACK", -1 };
    ScreenBtn libBtn { proc, ScreenBtn::library, rLib }, prevBtn { proc, ScreenBtn::prev, rPrev, AmpireProcessor::lPrev }, nextBtn { proc, ScreenBtn::next, rNext, AmpireProcessor::lNext };
    LibraryPanel library;
    MixFormPanel mixPanel { proc };
    int stackTick = 0;
    std::unique_ptr<juce::FileChooser> chooser;
    SlotInfo info[1];
    juce::uint32 errUntil[1] {};
    juce::uint32 drawnInfoVersion = 0, drawnPresetVersion = 0;
    juce::String drawnPresetName, drawnStatus, statusMsg, learnMsg;
    juce::uint32 statusUntil = 0, learnMsgUntil = 0, clipInUntil = 0, clipOutUntil = 0, lastCpuMs = 0;
    int drawnLearn = -1, dropHover = -1, osShown = 1, shownLat = -1;
    bool drawnBlink = false, clipIn = false, clipOut = false;
    float shownIn = 0.0f, shownOut = 0.0f, shownCpu = 0.0f, peakIn = 0.0f, peakOut = 0.0f;
    juce::uint32 peakInUntil = 0, peakOutUntil = 0;
    float peakAlphaIn = 0.0f, peakAlphaOut = 0.0f;
    bool clipDrawn = false;
public:
    juce::Colour meterMain, meterSat;                  // couleurs des LEDs (reglage commun, nuancier)
    void presetMenu (juce::Component* near) { presetMenuAt (near); }
    void askPresetNamePublic() { askPresetName(); }
private:

    // anti-gel v2
    juce::Image bgCache;
    int resizeSettle = 2;
    float displayScale = 1.0f, pixels = 1.0f;         // pixels = pixels de l'ecran par point du repere 750 x 300
    juce::uint32 lastScaleCheck = 0, lastPaintMs = 0, repaintAskedMs = 0;
};

// ============================================================================ editeur
AmpireEditor::AmpireEditor (AmpireProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    MenuStyle::TextField::lookFor = [] (juce::Component* c) { return menuLookFor (c); };   // clic droit des champs de texte = menu standard
    setOpaque (true);
    menuLook = std::make_unique<MenuStyle::MenuLnf>();
    setLookAndFeel (menuLook.get());               // menus clic droit (et menus des champs de texte) au design d'Octopus
    content = std::make_unique<AmpireContent> (proc);
    addAndMakeVisible (*content);
    setResizable (true, true);
    // jamais plus petit que la taille par defaut (« 60 % »)
    setResizeLimits (kWin, kWinH, (int) std::lround (kWin * 2.5f), (int) std::lround (kWinH * 2.5f));   // jusqu'a 150 %
    hostLock.setLimits (kWin, kWinH, (int) std::lround (kWin * 2.5f), (int) std::lround (kWinH * 2.5f));
    getConstrainer()->setFixedAspectRatio ((double) kVisW / (double) kVisH);
    // taille choisie au menu de cette instance, sinon celle de « Default size »
    applyScaleIndex (NineHandsWindow::openIndex (JucePlugin_Name, proc.uiScaleIdx.load(), numSizes));
}

AmpireEditor::~AmpireEditor()
{
    juce::PopupMenu::dismissAllActiveMenus();
    setLookAndFeel (nullptr);
    if (stackView != 0)
        if (auto* api = proc.stackApi()) api->destroyView (stackView);
    stackView = 0;
}

void AmpireEditor::useSoftwareRenderer()
{
    auto* peer = getPeer();
    if (peer == nullptr) return;
   #if JUCE_WINDOWS
    int sw = peer->getAvailableRenderingEngines().indexOf ("Software Renderer");
    if (sw < 0) sw = 0;
    if (peer->getCurrentRenderingEngine() != sw)
        peer->setCurrentRenderingEngine (sw);
   #endif
    if ((void*) peer != lastPeer) { lastPeer = (void*) peer; repaint(); }
    lastRendererCheck = juce::Time::getMillisecondCounter();
}

void AmpireEditor::checkRenderer()
{
    if ((void*) getPeer() != lastPeer || juce::Time::getMillisecondCounter() - lastRendererCheck >= 1000)
        useSoftwareRenderer();
    hostLock.track (*this);
    sizeKeeper.tick (*this, getWidth(), [this] { return scaleWidth (NineHandsWindow::openIndex (JucePlugin_Name, proc.uiScaleIdx.load(), numSizes)); },
                     [this] (int) { applyScaleIndex (NineHandsWindow::openIndex (JucePlugin_Name, proc.uiScaleIdx.load(), numSizes)); });
}

void AmpireEditor::resetRenderer()
{
    lastPeer = nullptr;
    useSoftwareRenderer();
    repaint();
}

void AmpireEditor::paint (juce::Graphics& g) { g.fillAll (col::outer); }

void AmpireEditor::openLibrary (int slot) { content->openLibrary (slot); }
#if AMPIRE_TOOL
void AmpireEditor::previewMixForm() { content->previewMixForm(); }
void AmpireEditor::previewLibrary (int tab, bool signedIn) { content->previewLibrary (tab, signedIn); }
juce::Component* AmpireEditor::previewExpanded (bool scrolling) { return content->previewExpanded (scrolling); }
#endif
void AmpireEditor::showStatus (const juce::String& msg) { content->showStatus (msg); }

void AmpireEditor::chooseFolder (bool lib)
{
    const auto cur = lib ? proc.library.getRoot() : AmpireSettings::irFolder (JucePlugin_Name);
    folderChooser = std::make_unique<juce::FileChooser> (lib ? "Default capture folder (.nam files, subfolders included)" : "Default cab IR folder",
                                                         cur.isDirectory() ? cur : proc.lastFolder);
    juce::Component::SafePointer<AmpireEditor> sp (this);
    folderChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [sp, lib] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.isDirectory() || sp == nullptr) return;
        if (lib) { sp->proc.library.setRoot (f); sp->content->showStatus ("Default capture folder: " + f.getFileName()); }
        else { AmpireSettings::setIrFolder (JucePlugin_Name, f); sp->content->showStatus ("IR folder: " + f.getFileName()); }
    });
}

void AmpireEditor::openPresetMenu (juce::Component* near) { content->presetMenu (near); }
float AmpireEditor::getScreenGlow() const { return content->screenGlow; }
float AmpireEditor::getLedGlow() const { return content->ledGlow; }
void AmpireEditor::setScreenGlow (float v)
{
    content->screenGlow = v;
    AmpireSettings::setGlowAttr (JucePlugin_Name, "screenGlow", v);
    content->repaint();
}
void AmpireEditor::setLedGlow (float v)
{
    content->ledGlow = v;
    AmpireSettings::setGlowAttr (JucePlugin_Name, "ledGlow", v);
    content->applyGlow();
}
void AmpireEditor::askPresetName() { content->askPresetNamePublic(); }

void AmpireEditor::exportPresetFile()
{
    const auto name = proc.getPresetName().isNotEmpty() ? proc.getPresetName() : juce::String ("Ampire preset");
    folderChooser = std::make_unique<juce::FileChooser> ("Export Ampire preset",
                        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (juce::File::createLegalFileName (name) + ".ampire"), "*.ampire");
    juce::Component::SafePointer<AmpireEditor> sp (this);
    folderChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
        [sp] (const juce::FileChooser& fc)
        {
            if (sp == nullptr) return;
            auto f = fc.getResult();
            if (f == juce::File()) return;
            f = NineHandsSettings::withExtension (f, "ampire");
            sp->content->showStatus (sp->proc.exportPreset (f) ? "Preset exported: " + f.getFileName() : juce::String ("Export failed"));
        });
}

void AmpireEditor::importPresetFile()
{
    folderChooser = std::make_unique<juce::FileChooser> ("Import Ampire preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.ampire");
    juce::Component::SafePointer<AmpireEditor> sp (this);
    folderChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [sp] (const juce::FileChooser& fc)
        {
            if (sp == nullptr) return;
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            sp->content->showStatus (sp->proc.importPreset (f) ? "Preset imported: " + sp->proc.getPresetName() : juce::String ("Not an Ampire preset"));
            sp->content->repaint();
        });
}

void AmpireEditor::openColourPicker (juce::Component* near, int which)
{
    const float s = (float) getWidth() / (float) kWin;
    const juce::Colour start = which == 1 ? content->meterMain : which == 2 ? content->meterSat : which == 3 ? content->ledColour : juce::Colour (proc.accentColour.load());
    const char* title = which == 1 ? "Meter LED colour" : which == 2 ? "Meter LED colour (top)" : which == 3 ? "Lit button colour" : "Screen text colour";
    auto picker = std::make_unique<WigaColourPicker> (title, start, juce::jlimit (0.85f, 1.6f, s), JucePlugin_Name);
    juce::Component::SafePointer<AmpireEditor> sp (this);
    auto apply = [sp, which] (juce::Colour c)
    {
        if (sp == nullptr) return;
        if (which == 1) sp->content->meterMain = c;
        else if (which == 2) sp->content->meterSat = c;
        else if (which == 3) { sp->content->ledColour = c; sp->content->applyGlow(); }
        else sp->proc.accentColour = c.getARGB();
        sp->content->repaint();
    };
    picker->onChange = apply;
    picker->onCommit = [which] (juce::Colour c)
    {
        if (which == 1 || which == 2) AmpireSettings::setMeterColour (JucePlugin_Name, which == 2, c.getARGB());
        else if (which == 3) AmpireSettings::setColourAttr (JucePlugin_Name, "litButtonColour", c.getARGB());
        else AmpireSettings::setAccent (JucePlugin_Name, c.getARGB());
    };
    const juce::uint32 def = which == 1 ? AmpireSettings::kDefaultMeter : which == 2 ? AmpireSettings::kDefaultSaturation
                           : which == 3 ? AmpireSettings::kDefaultLed : AmpireSettings::kDefaultAccent;
    picker->onDefault = [apply, which, def]
    {
        apply (juce::Colour (def));
        if (which == 1 || which == 2) AmpireSettings::setMeterColour (JucePlugin_Name, which == 2, def);
        else if (which == 3) AmpireSettings::setColourAttr (JucePlugin_Name, "litButtonColour", def);
    };
    // en mode stack, la vue d'Impulse (fenetre enfant native, toujours au-dessus) occupe le bas de la fenetre :
    // le nuancier et son calque restent dans la partie Ampire, sinon ils seraient caches dessous
    const auto zone = stackView != 0 ? getLocalBounds().withHeight (juce::jmin (getHeight(), ampireHeight (getWidth())))
                                     : getLocalBounds();
    auto area = near != nullptr ? getLocalArea (near, near->getLocalBounds()) : zone.withSizeKeepingCentre (10, 10);
    area = area.getIntersection (zone);
    if (area.isEmpty()) area = zone.withSizeKeepingCentre (10, 10);
    auto* layer = new WigaPickerLayer (std::move (picker), area, zone);
    addAndMakeVisible (layer);
    layer->toFront (true);
}
void AmpireEditor::parentHierarchyChanged() { useSoftwareRenderer(); hostLock.track (*this); }
void AmpireEditor::visibilityChanged() { useSoftwareRenderer(); if (isShowing()) repaint(); }

void AmpireEditor::resized()
{
    const float s = (float) getWidth() / kVisW;
    content->setTransform (juce::AffineTransform::translation (-kVisX, -kVisY).scaled (s));
    content->setBounds (0, 0, kW, kH);
    content->editorResized();            // jamais de setSize ici (boucle avec l'hote a 125 / 150 %)
    placeStackView();
}

// ============================================================================ mode « stack » (NhdStack.h)
int AmpireEditor::ampireHeight (int w) const { return (int) std::lround ((double) w * kVisH / kVisW); }
int AmpireEditor::impulseHeight (int w) const { return (int) std::lround ((double) w / kImpulseAspect); }

void AmpireEditor::setStackConstraints (bool stacked)
{
    const double aspect = stacked ? (double) kVisW / ((double) kVisH + (double) kVisW / kImpulseAspect) : (double) kVisW / (double) kVisH;
    const int minH = stacked ? kWinH + impulseHeight (kWin) : kWinH;
    setResizeLimits (kWin, minH, (int) std::lround (kWin * 2.5f), (int) std::lround (minH * 2.5f));
    hostLock.setLimits (kWin, minH, (int) std::lround (kWin * 2.5f), (int) std::lround (minH * 2.5f));
    getConstrainer()->setFixedAspectRatio (aspect);
    // pas de poignee d'agrandissement en mode stack (elle tomberait entre Ampire et Impulse) ;
    // la fenetre reste redimensionnable par ses bords et par Plugin size
    setResizable (true, ! stacked);
}

void AmpireEditor::placeStackView()
{
    if (stackView == 0) return;
    if (auto* api = proc.stackApi())
    {
        const int w = getWidth(), hA = ampireHeight (w);
        api->setViewBounds (stackView, 0, hA, w, juce::jmax (1, getHeight() - hA),
                            (double) juce::Component::getApproximateScaleFactorForComponent (this));
    }
}

void AmpireEditor::toggleStack()
{
    if (! proc.isReaper()) { content->showStatus ("IMPULSE STACK   REAPER only"); return; }
    if (stackInst == 0) updateStack();
    if (stackInst == 0) { content->showStatus ("IMPULSE STACK   load Impulse on this track"); return; }
    proc.stackOn = ! proc.stackOn.load();
    applyStack();
    content->showStatus (proc.stackOn ? "IMPULSE STACK   ON" : "IMPULSE STACK   OFF");
}

void AmpireEditor::updateStack()
{
    if (stackPreview) return;
    auto* api = proc.stackApi();
    void* track = proc.reaperTrack();
    const int inst = api != nullptr && track != nullptr ? api->findOnTrack (track) : 0;
    // vue perimee (Impulse retire, autre Impulse, module decharge) : on la lache
    if (stackView != 0 && (api == nullptr || api->viewAlive (stackView) == 0 || inst != stackInst))
    {
        if (api != nullptr && api->viewAlive (stackView) != 0) api->destroyView (stackView);
        stackView = 0;
    }
    stackInst = inst;
    applyStack();
}

void AmpireEditor::applyStack()
{
    const bool avail = stackInst != 0;
    const bool want = avail && proc.stackOn.load() && getWindowHandle() != nullptr;
    content->stackAvailable = avail; content->stackOn = proc.stackOn.load(); content->refreshStack();
    const int w = getWidth();
    if (want && stackView == 0)
    {
        auto* api = proc.stackApi();
        if (api == nullptr) return;
        stackShown = true;
        setStackConstraints (true);
        setSize (w, ampireHeight (w) + impulseHeight (w));
        stackView = api->createView (stackInst, getWindowHandle(), 0, ampireHeight (w), w, impulseHeight (w),
                                     (double) juce::Component::getApproximateScaleFactorForComponent (this));
        if (stackView == 0) { stackShown = false; setStackConstraints (false); setSize (w, ampireHeight (w)); }
        else placeStackView();
    }
    else if (! want && stackShown)
    {
        if (stackView != 0)
            if (auto* api = proc.stackApi()) api->destroyView (stackView);
        stackView = 0;
        stackShown = false;
        setStackConstraints (false);
        setSize (w, ampireHeight (w));
    }
}

void AmpireEditor::previewStackButton (bool available, bool on)
{
    stackPreview = true;
    content->stackAvailable = available; content->stackOn = on; content->refreshStack();
}

int AmpireEditor::getScaleIndex() const
{
    const float s = (float) getWidth() / (float) kWin;
    for (int i = 0; i < numSizes; ++i) if (std::abs (s - kScales[i]) < 0.02f) return i;
    return -1;
}

void AmpireEditor::setScaleIndex (int idx)
{
    idx = juce::jlimit (-1, numSizes - 1, idx);
    proc.uiScaleIdx = idx;
    applyScaleIndex (idx < 0 ? WigaWindowSize::defaultIndex (JucePlugin_Name, numSizes) : idx);
}

int AmpireEditor::scaleWidth (int idx) { return (int) std::lround (kWin * kScales[juce::jlimit (0, numSizes - 1, idx)]); }

void AmpireEditor::applyScaleIndex (int idx)
{
    const int w = scaleWidth (idx);
    setSize (w, ampireHeight (w) + (stackShown ? impulseHeight (w) : 0));
    hostLock.enforce();
}

// ============================================================================ menus clic droit
static juce::LookAndFeel* menuLookFor (juce::Component* c)
{
    if (c == nullptr) return nullptr;
    if (auto* ed = dynamic_cast<AmpireEditor*> (c)) return ed->getMenuLook();
    if (auto* ed = c->findParentComponentOfClass<AmpireEditor>()) return ed->getMenuLook();
    return nullptr;
}

static AmpireProcessor* procFor (juce::Component* c)
{
    if (c == nullptr) return nullptr;
    if (auto* ed = dynamic_cast<AmpireEditor*> (c)) return &ed->getProc();
    if (auto* ed = c->findParentComponentOfClass<AmpireEditor>()) return &ed->getProc();
    return nullptr;
}

static void addSizeItems (juce::PopupMenu& m, juce::Component& c)
{
    auto* ed = c.findParentComponentOfClass<AmpireEditor>();
    if (ed == nullptr) ed = dynamic_cast<AmpireEditor*> (&c);
    const int cur = ed != nullptr ? ed->getScaleIndex() : -1;
    const int def = WigaWindowSize::defaultIndex (JucePlugin_Name, AmpireEditor::numSizes);
    const char* names[AmpireEditor::numSizes] = { "60 %", "75 %", "100 %" };
    juce::PopupMenu defSizes;
    for (int i = 0; i < AmpireEditor::numSizes; ++i)
    {
        m.addItem (NineHandsWindow::idSize + i, juce::String (names[i]) + (i == def ? "  (Default)" : ""), true, cur == i);
        defSizes.addItem (NineHandsWindow::idDefault + i, names[i], true, i == def);
    }
    m.addSeparator();
    m.addSubMenu ("Default Size", defSizes);
}

static bool handleSizeChoice (int r, juce::Component* c)
{
    if (c == nullptr) return false;
    auto* ed = c->findParentComponentOfClass<AmpireEditor>();
    if (ed == nullptr) ed = dynamic_cast<AmpireEditor*> (c);
    if (ed == nullptr) return false;
    int inst = ed->getProc().uiScaleIdx.load();
    const int sz = NineHandsWindow::handleSize (r, JucePlugin_Name, AmpireEditor::numSizes, inst);
    if (sz < 0) return false;
    ed->setScaleIndex (inst);                  // -1 = suit la taille par defaut (ne fige pas l'instance)
    return true;
}

static void addMidiItems (juce::PopupMenu& midi, AmpireProcessor& p)
{
    auto assign = [&p] (int i) { const auto a = p.learnAssignText (i); return a == "none" ? juce::String ("Not Assigned") : a; };
    midi.addSectionHeader ("MIDI Learn");
    for (int k = 0; k < AmpireProcessor::numLearn; ++k)
    {
        const int pw = AmpireProcessor::lActive;
        const int i = k == AmpireProcessor::numLearn - 1 ? pw : (k >= pw ? k + 1 : k);       // Power en dernier
        // reglages d'une capture parametrique : seulement ceux de la capture chargee, ou deja assignes
        const int cap = AmpireProcessor::capForLearn (i);
        if (cap >= 0 && i != AmpireProcessor::lBass && i != AmpireProcessor::lMiddle && i != AmpireProcessor::lTreble
            && ! p.capInUse (cap) && p.learnAssignText (i) == "none") continue;
        NineHandsMenu::addItem (midi, 1000 + i, "Learn: " + p.learnName (i) + " (" + assign (i) + ")",
                                i == pw ? NineHandsMenu::icoSwitch : NineHandsMenu::icoMidi, true, p.learnTarget.load() == i);
    }
    midi.addSeparator();
    midi.addItem (1200, "Cancel MIDI Learn", p.learnTarget.load() >= 0);
    midi.addItem (1201, "Clear All MIDI Assignments");
}

static bool handleLearnChoice (int r, AmpireProcessor* p)
{
    if (r < 1000 || r > 1299 || p == nullptr) return false;
    if (r < 1000 + AmpireProcessor::numLearn) p->learnTarget.store (p->learnTarget.load() == r - 1000 ? -1 : r - 1000);
    else if (r >= 1100 && r < 1100 + AmpireProcessor::numLearn) p->clearLearn (r - 1100);
    else if (r == 1200) p->learnTarget.store (-1);
    else if (r == 1201) p->resetMidiMap();
    else if (r == 1202) p->toggleMomentary = true;
    else if (r == 1203) p->toggleMomentary = false;
    return true;
}

// menu d'une commande (tronc commun) : en-tete, MIDI Learn, Clear MIDI, Cancel MIDI learn
static juce::PopupMenu buildControlMenu (AmpireProcessor& p, int learnIdx)
{
    juce::PopupMenu m;
    const juce::String name = p.learnName (learnIdx);
    const auto a = p.learnAssignText (learnIdx);
    MenuStyle::header (m, MenuStyle::icoParams, name, "MIDI: " + (a == "none" ? juce::String ("Not Assigned") : a));
    m.addItem (1000 + learnIdx, "MIDI Learn: " + name, true, p.learnTarget.load() == learnIdx);
    m.addItem (1100 + learnIdx, "Clear MIDI: " + name, a != "none");
    m.addItem (1200, "Cancel MIDI Learn", p.learnTarget.load() >= 0);
    return m;
}

static juce::PopupMenu buildGearMenu (juce::Component& c, AmpireProcessor* p);

static void showContextMenu (juce::Component& c, int learnIdx)
{
    // un seul menu dans tout le plugin : clic droit n'importe ou = menu des reglages (MIDI Learn de chaque commande
    // dans son sous-menu MIDI)
    if (learnIdx < 0) { showGearMenu (c); return; }
    auto* p = procFor (&c);
    if (p == nullptr) return;
    auto m = buildControlMenu (*p, learnIdx);
    juce::Component::SafePointer<juce::Component> sp (&c);
    MenuStyle::styled (m, menuLookFor (&c)).showMenuAsync (juce::PopupMenu::Options(), [sp, p] (int r)
    {
        if (sp == nullptr) return;
        if (r == 2) { if (auto* ed = sp->findParentComponentOfClass<AmpireEditor>()) ed->openColourPicker (sp.getComponent()); return; }
        if (! handleLearnChoice (r, p)) handleSizeChoice (r, sp.getComponent());
    });
}

static juce::PopupMenu buildGearMenu (juce::Component& c, AmpireProcessor* p)
{
    auto& ap = p->apvts;
    auto val = [&ap] (const char* id) { return ap.getRawParameterValue (id)->load(); };
    const int lows[] = { 20, 40, 60, 80, 100, 120, 150 };
    const int highs[] = { 20000, 12000, 10000, 8000, 7000, 6000, 5000 };

    juce::PopupMenu m, engine, aaM, outM, inM, calM, lowM, highM, sizeM, midi;
    MenuStyle::header (m, MenuStyle::icoParams, "Ampire", "NAM loader  v" JucePlugin_VersionString);
    {
        // presets utilisateur (nommes) : Load user preset / Save user preset
        juce::PopupMenu loadM, saveM;
        const auto names = p->getPresetNames();
        const auto cur = p->getPresetName();
        loadM.addItem (800, "Init (Empty)");
        loadM.addSeparator();
        if (names.isEmpty()) loadM.addItem (899, "No preset saved yet", false);
        for (int i = 0; i < juce::jmin (names.size(), 99); ++i) loadM.addItem (900 + i, names[i], true, names[i] == cur);
        loadM.addSeparator();
        NineHandsMenu::addItem (loadM, 806, "Import Preset From File...", NineHandsMenu::icoLoad);
        saveM.addItem (801, "Save Preset As...");
        saveM.addItem (802, cur.isNotEmpty() ? "Save \"" + cur + "\"" + (p->isPresetDirty() ? "  *" : "") : juce::String ("Save Preset"), cur.isNotEmpty());
        NineHandsMenu::addItem (saveM, 803, cur.isNotEmpty() ? "Delete \"" + cur + "\"" : juce::String ("Delete Preset"), NineHandsMenu::icoClear, cur.isNotEmpty());
        saveM.addSeparator();
        saveM.addItem (805, "Export Preset To File...");
        saveM.addItem (804, "Open Presets Folder");
        m.addSubMenu ("Load User Preset", loadM);
        m.addSubMenu ("Save User Preset", saveM);
        m.addSeparator();
    }
    // Engine : anti-repliement, niveaux, entree, filtres, tone stack
    const int os = (int) std::lround (val ("oversample"));
    engine.addSectionHeader ("Engine");
    aaM.addSectionHeader ("quality");
    NineHandsMenu::addItem (aaM, 30, "Off (Low CPU Load)", NineHandsMenu::icoDot, true, os == 0);
    NineHandsMenu::addItem (aaM, 31, "2x (Recommended)", NineHandsMenu::icoDot, true, os == 1);
    NineHandsMenu::addItem (aaM, 32, "4x (High CPU Load)", NineHandsMenu::icoDot, true, os == 2);
    NineHandsMenu::addSubMenu (engine, "Anti-Aliasing (Oversampling)", aaM, NineHandsMenu::icoDot);
    const int om = (int) std::lround (val ("outmode"));
    outM.addItem (33, "Raw (Capture As Recorded)", true, om == 0);
    outM.addItem (34, "Normalized (All Captures At The Same Loudness)", true, om == 1);
    outM.addItem (35, "Calibrated (dBu Levels Of The Capture)", true, om == 2);
    engine.addSubMenu ("Output Level", outM);
    calM.addItem (36, "Calibrate Input To Each Capture", true, val ("calin") > 0.5f);
    calM.addSeparator();
    const float cl = val ("callevel");
    const float levels[] = { 0.0f, 6.0f, 9.0f, 12.0f, 15.0f, 18.0f, 20.0f, 24.0f };
    for (int i = 0; i < 8; ++i) calM.addItem (40 + i, "Interface: 0 dBFS = +" + juce::String ((int) levels[i]) + " dBu", true, std::abs (cl - levels[i]) < 0.05f);
    engine.addSubMenu ("Input Calibration", calM);
    const int is = (int) std::lround (val ("inputsel"));
    inM.addItem (50, "Left", true, is == 0); inM.addItem (51, "Right", true, is == 1); inM.addItem (52, "L + R (Sum)", true, is == 2);
    engine.addSubMenu ("Input Channel", inM);
    engine.addSeparator();
    for (int i = 0; i < 7; ++i) lowM.addItem (10 + i, i == 0 ? juce::String ("Off") : juce::String (lows[i]) + " Hz", true, std::abs (val ("lowcut") - (float) lows[i]) < 1.0f);
    for (int i = 0; i < 7; ++i) highM.addItem (20 + i, i == 0 ? juce::String ("Off") : juce::String (highs[i] / 1000.0, 1).replace (".0", "") + " kHz", true, std::abs (val ("highcut") - (float) highs[i]) < 10.0f);
    engine.addSubMenu ("High Cut", highM);
    engine.addSubMenu ("Low Cut", lowM);
    engine.addSeparator();
    if (p->capInUse (capBass) && p->capInUse (capMiddle) && p->capInUse (capTreble))
        engine.addItem (38, "Tone Stack (Replaced By The Amp's Own Controls)", false, false);
    else engine.addItem (38, "Tone Stack (Bass / Middle / Treble)", true, val ("tonestack") > 0.5f);
    m.addSubMenu ("Settings", engine);
    m.addItem (81, "MixForm On", true, val (mixform::kOn) > 0.5f);
    m.addSeparator();
    addMidiItems (midi, *p);
    m.addSubMenu ("MIDI", midi);
    m.addSeparator();
    addSizeItems (sizeM, c);
    m.addSubMenu ("Plugin Size", sizeM);
    {
        auto* edp = c.findParentComponentOfClass<AmpireEditor>();
        if (edp == nullptr) edp = dynamic_cast<AmpireEditor*> (&c);
        const float lg = edp != nullptr ? edp->getLedGlow() : 1.0f;
        const char* glowNames[4] = { "Off", "25 %", "50 % (default)", "100 %" };
        const float glowVals[4] = { 0.0f, 0.5f, 1.0f, 1.6f };
        juce::PopupMenu colM, lgM;
        NineHandsMenu::addItem (colM, 76, "Lit Button Colour...", NineHandsMenu::icoSettings);
        for (int i = 0; i < 4; ++i) NineHandsMenu::addItem (lgM, 77 + i, glowNames[i], i == 0 ? NineHandsMenu::icoDot : NineHandsMenu::icoSettings, true, std::abs (lg - glowVals[i]) < 0.01f);
        colM.addSubMenu ("Lit Button Glow", lgM);
        colM.addSeparator();
        colM.addItem (70, "Meter LED Colour...");
        colM.addItem (71, "Meter LED Colour (Top)...");
        m.addSubMenu ("Glow Intensity & Colour", colM);
    }
    return m;
}

static void showGearMenu (juce::Component& c)
{
    auto* p = procFor (&c);
    if (p == nullptr) return;
    const int lows[] = { 20, 40, 60, 80, 100, 120, 150 };
    const int highs[] = { 20000, 12000, 10000, 8000, 7000, 6000, 5000 };
    const float levels[] = { 0.0f, 6.0f, 9.0f, 12.0f, 15.0f, 18.0f, 20.0f, 24.0f };
    auto m = buildGearMenu (c, p);
    juce::Component::SafePointer<juce::Component> sp (&c);
    MenuStyle::styled (m, menuLookFor (&c)).showMenuAsync (juce::PopupMenu::Options(), [sp, p, lows, highs, levels] (int r)
    {
        if (sp == nullptr) return;
        auto set = [p] (const char* id, float v) { if (auto* prm = p->apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
        auto flip = [p, &set] (const char* id) { set (id, p->apvts.getRawParameterValue (id)->load() > 0.5f ? 0.0f : 1.0f); };
        auto* ed = sp->findParentComponentOfClass<AmpireEditor>();
        if (r == 70 || r == 71) { if (ed) ed->openColourPicker (sp.getComponent(), r == 70 ? 1 : 2); }
        else if (r == 76) { if (ed) ed->openColourPicker (sp.getComponent(), 3); }
        else if (r >= 77 && r <= 80) { const float v[4] = { 0.0f, 0.5f, 1.0f, 1.6f }; if (ed) ed->setLedGlow (v[r - 77]); }
        else if (r == 81) flip (mixform::kOn);
        else if (r == 800) p->initPreset();
        else if (r == 801) { if (ed) ed->askPresetName(); }
        else if (r == 802) p->savePreset (p->getPresetName());
        else if (r == 803) p->deletePreset (p->getPresetName());
        else if (r == 804) { AmpireProcessor::presetFolder().createDirectory(); AmpireProcessor::presetFolder().startAsProcess(); }
        else if (r == 805) { if (ed) ed->exportPresetFile(); }
        else if (r == 806) { if (ed) ed->importPresetFile(); }
        else if (r >= 900 && r < 999) { const auto names = p->getPresetNames(); if (r - 900 < names.size()) p->loadPreset (names[r - 900]); }
        else if (r >= 30 && r <= 32) set ("oversample", (float) (r - 30));
        else if (r >= 33 && r <= 35) set ("outmode", (float) (r - 33));
        else if (r == 36) flip ("calin");
        else if (r == 38) flip ("tonestack");
        else if (r >= 40 && r < 48) set ("callevel", levels[r - 40]);
        else if (r >= 50 && r <= 52) set ("inputsel", (float) (r - 50));
        else if (r == 60) { if (ed) ed->chooseFolder (true); }
        else if (r == 61) p->library.rescan();
        else if (r == 62)
        {
            const auto dir = juce::File (p->getSlotInfo (0).meta.path).getParentDirectory();
            if (dir.isDirectory()) { p->library.setRoot (dir); if (ed) ed->showStatus ("Default capture folder: " + dir.getFileName()); }
        }
        else if (r >= 10 && r < 17) set ("lowcut", (float) lows[r - 10]);
        else if (r >= 20 && r < 27) set ("highcut", (float) highs[r - 20]);
        else if (! handleLearnChoice (r, p)) handleSizeChoice (r, sp.getComponent());
    });
}

juce::PopupMenu AmpireEditor::buildContextMenu (int learnIdx)
{
    return learnIdx >= 0 ? buildControlMenu (proc, learnIdx) : buildGearMenu (*this, &proc);
}
