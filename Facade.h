#pragma once
// ============================================================================
// AMPIRE (NINE HANDS | DSP) : outils de dessin de la facade v036 (inclus par PluginEditor.cpp seulement).
// Tout ce qui est ecrit est du vectoriel cale sur les pixels physiques : la hauteur des capitales est un nombre entier de
// pixels et leur ligne de base tombe sur un pixel. Les images sont reduites par moyenne de surface (ni flou, ni crenelage),
// une seule fois par taille de fenetre.
// ============================================================================
namespace facade
{
    enum Face { orbitronBold, orbitronRegular, interSemi, interMedium, numFaces };

    inline juce::Typeface::Ptr face (Face f)
    {
        static auto* t = new juce::Typeface::Ptr[numFaces] {          // jamais detruites (dechargement du plugin)
            juce::Typeface::createSystemTypefaceFor (BinaryData::OrbitronBold_ttf, BinaryData::OrbitronBold_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::OrbitronRegular_ttf, BinaryData::OrbitronRegular_ttfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBold_otf, BinaryData::InterSemiBold_otfSize),
            juce::Typeface::createSystemTypefaceFor (BinaryData::InterMedium_otf, BinaryData::InterMedium_otfSize) };
        return t[f];
    }
    inline float capRatio (Face f) { return f <= orbitronRegular ? 0.72f : 0.727f; }

    inline const juce::Font& font (Face f, float em)
    {
        static auto* cache = new std::map<std::pair<int, int>, juce::Font>();
        const auto key = std::make_pair ((int) f, juce::roundToInt (em * 256.0f));
        auto it = cache->find (key);
        if (it == cache->end())
        {
            if (cache->size() > 400) cache->clear();
            it = cache->emplace (key, juce::Font (juce::FontOptions (face (f)).withPointHeight (em))).first;
        }
        return it->second;
    }

    inline float pixelScale (juce::Graphics& g) { return juce::jmax (0.1f, g.getInternalContext().getPhysicalPixelScaleFactor()); }

    // un texte : cap = hauteur des capitales (points), minPx = hauteur minimale en pixels, cy = milieu des capitales.
    // org = position du composant dans la facade (pour tomber sur les pixels de l'ecran, pas sur ceux du composant)
    struct Text
    {
        const juce::Font* f = nullptr;
        float base = 0.0f, width = 0.0f, cap = 0.0f;
    };
    inline Text layout (float ps, const juce::String& t, Face fc, float cap, int minPx, float cy, juce::Point<float> org = {})
    {
        Text r;
        const int capPx = juce::jmax (minPx, juce::roundToInt (cap * ps));
        r.cap = (float) capPx / ps;
        r.f = &font (fc, r.cap / capRatio (fc));
        r.base = std::round ((cy + org.y) * ps + 0.5f * (float) capPx) / ps - org.y;
        r.width = juce::GlyphArrangement::getStringWidth (*r.f, t);
        return r;
    }
    inline float draw (juce::Graphics& g, const juce::String& t, Face fc, float cap, int minPx, float x, float cy,
                       juce::Justification j = juce::Justification::left, float maxW = 0.0f, juce::Point<float> org = {})
    {
        const float ps = pixelScale (g);
        auto l = layout (ps, t, fc, cap, minPx, cy, org);
        while (maxW > 0.0f && l.width > maxW && l.cap > cap * 0.72f)      // trop long : un pixel de moins, puis points de suspension
        {
            cap = l.cap - 1.0f / ps;
            l = layout (ps, t, fc, cap, 1, cy, org);
            if (cap * ps < 6.0f) break;
        }
        juce::GlyphArrangement ga;
        ga.addLineOfText (*l.f, t, 0.0f, 0.0f);
        float w = l.width;
        if (maxW > 0.0f && w > maxW)
        {
            ga.clear();
            ga.addCurtailedLineOfText (*l.f, t, 0.0f, 0.0f, maxW, true);
            w = ga.getBoundingBox (0, -1, true).getRight();
        }
        const float x0 = j.testFlags (juce::Justification::horizontallyCentred) ? x - 0.5f * w : j.testFlags (juce::Justification::right) ? x - w : x;
        g.setFont (*l.f);
        ga.moveRangeOfGlyphs (0, -1, std::round ((x0 + org.x) * ps) / ps - org.x, l.base);
        ga.draw (g);
        return w;
    }

    // reduction par moyenne de surface (exacte, alpha premultiplie)
    inline juce::Image shrink (const juce::Image& srcIn, int w, int h)
    {
        const auto src = srcIn.convertedToFormat (juce::Image::ARGB);
        const int sw = src.getWidth(), sh = src.getHeight();
        struct Span { int a, n; std::vector<float> k; };
        auto spans = [] (int s, int d)
        {
            std::vector<Span> v ((size_t) d);
            const double r = (double) s / d;
            for (int i = 0; i < d; ++i)
            {
                double lo = i * r, hi = (i + 1) * r;
                if (r < 1.0) { const double c = 0.5 * (lo + hi); lo = c - 0.5; hi = c + 0.5; }       // agrandissement : interpolation lineaire
                lo = juce::jmax (0.0, lo); hi = juce::jmin ((double) s, hi);
                auto& p = v[(size_t) i];
                p.a = (int) std::floor (lo); p.n = juce::jmax (1, (int) std::ceil (hi - 1.0e-9) - p.a);
                double sum = 0.0;
                for (int j = 0; j < p.n; ++j) { const double c = juce::jmin (hi, (double) (p.a + j + 1)) - juce::jmax (lo, (double) (p.a + j)); p.k.push_back ((float) c); sum += c; }
                for (auto& c : p.k) c = (float) (c / sum);
            }
            return v;
        };
        const auto hx = spans (sw, w), hy = spans (sh, h);
        std::vector<float> row ((size_t) w * 4), acc ((size_t) w * 4);
        juce::Image out (juce::Image::ARGB, w, h, true);
        const juce::Image::BitmapData in (src, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData od (out, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
        {
            std::fill (acc.begin(), acc.end(), 0.0f);
            const auto& sy = hy[(size_t) y];
            for (int j = 0; j < sy.n; ++j)
            {
                const auto* line = in.getLinePointer (juce::jmin (sh - 1, sy.a + j));
                const float ky = sy.k[(size_t) j];
                for (int x = 0; x < w; ++x)
                {
                    const auto& sx = hx[(size_t) x];
                    float c[4] = {};
                    for (int i = 0; i < sx.n; ++i)
                    {
                        const auto* p = line + (size_t) juce::jmin (sw - 1, sx.a + i) * (size_t) in.pixelStride;
                        const float k = sx.k[(size_t) i];
                        for (int q = 0; q < 4; ++q) c[q] += k * (float) p[q];
                    }
                    for (int q = 0; q < 4; ++q) acc[(size_t) (x * 4 + q)] += ky * c[q];
                }
            }
            auto* d = od.getLinePointer (y);
            for (int x = 0; x < w; ++x) for (int q = 0; q < 4; ++q) d[x * od.pixelStride + q] = (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (acc[(size_t) (x * 4 + q)]));
        }
        return out;
    }

    // image a la taille demandee, gardee en memoire (peu de tailles differentes : une par fenetre ouverte)
    inline juce::Image sized (const juce::Image& src, int w, int h)
    {
        struct Entry { const void* id; int w, h; juce::Image img; };
        static auto* cache = new std::vector<Entry>();
        const void* id = src.getPixelData().get();
        for (auto& e : *cache) if (e.id == id && e.w == w && e.h == h) return e.img;
        if (cache->size() > 40) cache->erase (cache->begin(), cache->begin() + 20);
        cache->push_back ({ id, w, h, shrink (src, w, h) });
        return cache->back().img;
    }

    // pose une image pixel pour pixel : (x, y) en points, arrondi au pixel de l'ecran
    inline void blit (juce::Graphics& g, const juce::Image& img, float x, float y, float ps, juce::Point<float> org = {})
    {
        const float px = std::round ((x + org.x) * ps) / ps - org.x, py = std::round ((y + org.y) * ps) / ps - org.y;
        g.drawImageTransformed (img, juce::AffineTransform::scale (1.0f / ps).translated (px, py));
    }

    // flou gaussien d'un masque (halo des boutons allumes)
    inline void blur (std::vector<float>& a, int w, int h, float sigma)
    {
        const int r = juce::jmax (1, (int) std::ceil (sigma * 3.0f));
        std::vector<float> k ((size_t) (2 * r + 1)), t (a.size(), 0.0f);
        float sum = 0.0f;
        for (int i = -r; i <= r; ++i) sum += (k[(size_t) (i + r)] = std::exp (-(float) (i * i) / (2.0f * sigma * sigma)));
        for (auto& v : k) v /= sum;
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
        { float c = 0.0f; for (int i = juce::jmax (-r, -x); i <= juce::jmin (r, w - 1 - x); ++i) c += k[(size_t) (i + r)] * a[(size_t) (y * w + x + i)]; t[(size_t) (y * w + x)] = c; }
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
        { float c = 0.0f; for (int i = juce::jmax (-r, -y); i <= juce::jmin (r, h - 1 - y); ++i) c += k[(size_t) (i + r)] * t[(size_t) ((y + i) * w + x)]; a[(size_t) (y * w + x)] = c; }
    }
}
