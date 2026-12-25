// Outil de verification Linux : captures PNG de l'interface + rendu audio hors ligne + mesures.
//   AmpireTool render <out.png> <scale> [namA] [namB] [-] [instrument 0/1] [library 0/1]
//   AmpireTool process <in.wav|sine> <out.wav> <rate> <block> <namA> [namB] [series 0/1] [os 0/1/2] [size 0/1]
//   AmpireTool param <entree.wav> <sortie.wav> <pnam> <rate> <block> <os> <size 0..1> "<t> id=valeur;..." ... : capture
//       parametrique, reglages changes pendant le rendu (secondes, valeurs 0..1 ; "0-2 capgain=0>1" = rampe)
//   AmpireTool capstate <pnam> <nam> : projet, preset, valeurs de depart, changement de capture
//   AmpireTool bench <nam> <rate> <block> <os> <size>
#include "../MenuStyle.h"
#include "../PluginProcessor.h"
#include "../PluginEditor.h"
#include "../ColourPicker.h"
#include "../Tone3000.h"

static void setP (AmpireProcessor& p, const char* id, float v)
{
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) return 1;
    const juce::String mode (argv[1]);
    auto arg = [&] (int i) { return i < argc ? juce::String (argv[i]) : juce::String(); };

    if (mode == "render")
    {
        AmpireProcessor proc;
        const float scale = arg (3).isNotEmpty() ? arg (3).getFloatValue() : 2.0f;
        proc.prepareToPlay (48000.0, 256);
        if (arg (4).isNotEmpty()) proc.loadCapture (0, juce::File (arg (4)));
        if (arg (5).isNotEmpty() && arg (5) != "-") proc.loadCapture (1, juce::File (arg (5)));
        proc.waitForLoads (20000);
        setP (proc, "mix", -20.0f);
        // un peu de signal pour les vu-metres
        juce::AudioBuffer<float> buf (2, 256); juce::MidiBuffer mb;
        for (int k = 0; k < 40; ++k)
        {
            for (int i = 0; i < 256; ++i) { const float v = 0.3f * std::sin ((float) (k * 256 + i) * 0.05f); buf.setSample (0, i, v); buf.setSample (1, i, v); }
            proc.processBlock (buf, mb);
        }
        if (arg (9) == "0") setP (proc, "active", 0.0f);     // rendu POWER OFF
        for (auto kv : juce::StringArray::fromTokens (juce::SystemStats::getEnvironmentVariable ("AMPIRE_SET", {}), ";", {}))
            if (kv.contains ("=")) setP (proc, kv.upToFirstOccurrenceOf ("=", false, false).trim().toRawUTF8(), kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        if (const int ew = juce::SystemStats::getEnvironmentVariable ("AMPIRE_W", {}).getIntValue(); ew > 0)   // rendu a une taille donnee
        { ed->setSize (ew, juce::roundToInt ((float) ew * 0.4f)); juce::MessageManager::getInstance()->runDispatchLoopUntil (300); }
        if (arg (8) == "1") for (int w = 0; w < 400 && proc.library.isScanning(); ++w) juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        if (arg (8) == "1") if (auto* ae = dynamic_cast<AmpireEditor*> (ed.get())) ae->openLibrary (0);
        if (arg (8) == "m") if (auto* ae = dynamic_cast<AmpireEditor*> (ed.get())) ae->previewMixForm();
        if (arg (8) == "t" || arg (8) == "s") if (auto* ae = dynamic_cast<AmpireEditor*> (ed.get())) ae->previewLibrary (1, arg (8) == "t");
        if (const auto le = juce::SystemStats::getEnvironmentVariable ("AMPIRE_LEARN", {}); le.isNotEmpty()) proc.learnTarget = le.getIntValue();   // message MIDI Learn
        if (const auto st = juce::SystemStats::getEnvironmentVariable ("AMPIRE_STATUS", {}); st.isNotEmpty())                                        // message de la zone d'etat
            if (auto* ae = dynamic_cast<AmpireEditor*> (ed.get())) ae->showStatus (juce::String::fromUTF8 (st.toRawUTF8()));
        if (arg (8).startsWith ("d")) if (auto* ae = dynamic_cast<AmpireEditor*> (ed.get()))
        { const int dm = arg (8).getTrailingIntValue(); ae->previewLibrary ((dm >= 3 ? 0 : 1) + 10 * dm, true); }
        if (arg (10).isNotEmpty()) if (auto* ae = dynamic_cast<AmpireEditor*> (ed.get())) ae->previewStackButton (arg (10) != "na", arg (10) == "on");   // apparence du bouton IMPULSE
        // signal entretenu pendant l'affichage : vu-metres allumes sur la capture
        for (int k = 0; k < 24; ++k)
        {
            for (int i = 0; i < 256; ++i) { const float v = 0.5f * std::sin ((float) (k * 256 + i) * 0.05f); buf.setSample (0, i, v); buf.setSample (1, i, v); }
            proc.processBlock (buf, mb);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (25);
        }
        juce::Component* shotOf = ed.get();
        if (arg (11) == "x" || arg (11) == "y") if (auto* ae = dynamic_cast<AmpireEditor*> (ed.get())) { shotOf = ae->previewExpanded (arg (11) == "x"); juce::MessageManager::getInstance()->runDispatchLoopUntil (100); }
        auto img = shotOf->createComponentSnapshot (shotOf->getLocalBounds(), true, scale);
        juce::File out (arg (2));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::printf ("editor %d x %d -> %s\n", ed->getWidth(), ed->getHeight(), out.getFullPathName().toRawUTF8());
        for (int s = 0; s < 2; ++s)
        {
            const auto si = proc.getSlotInfo (s);
            std::printf ("slot %d: loaded=%d err=%s fmt=%s\n", s, (int) si.loaded, si.error.toRawUTF8(), si.meta.formatLine().toRawUTF8());
        }
        ed.reset();
        return 0;
    }

    if (mode == "import")       // AmpireTool import <dossier de captures> <dossier a importer>
    {
        t3k::Client c;
        c.setRoot (juce::File (arg (2)));
        for (int i = 0; i < 10; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        c.importFolder (juce::File (arg (3)));
        for (int i = 0; i < 40; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        std::printf ("%s\nsynced: %d\n", c.getNotice().toRawUTF8(), c.getList (t3k::synced).total);
        return 0;
    }

    if (mode == "scan")         // AmpireTool scan <dossier> : tones synchronises trouves (metadata.json)
    {
        t3k::Client c;
        c.setRoot (juce::File (arg (2)));
        for (int i = 0; i < 40; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        const auto l = c.getList (t3k::synced);
        std::printf ("synced: %d\n", l.total);
        for (auto& x : l.tones) std::printf ("  %s  %s\n", x.id.toRawUTF8(), x.title.toRawUTF8());
        return 0;
    }

    if (mode == "menu")         // AmpireTool menu <out.png> : le vrai menu du clic droit, premier niveau
    {
        AmpireProcessor proc; std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto* ae = dynamic_cast<AmpireEditor*> (ed.get());
        auto menu = ae->buildContextMenu (-1);
        MenuStyle::MenuLnf lf;
        const int W = 380;
        struct Row { juce::String text; bool sep, sub, tick, on; const juce::Drawable* icon; };
        std::vector<Row> rows; int H = 14 + 52;
        for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
        {
            auto& m = it.getItem();
            if (m.customComponent != nullptr) continue;                       // en-tete dessine plus bas
            rows.push_back ({ m.text, m.isSeparator, m.subMenu != nullptr, m.isTicked, m.isEnabled, m.image.get() });
            H += m.isSeparator ? 11 : 32;
        }
        if (! rows.empty() && ! rows.front().sep) { rows.insert (rows.begin(), Row { {}, true, false, false, true, nullptr }); H += 11; }
        juce::Image img (juce::Image::ARGB, W * 2, H * 2, true);
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        lf.drawPopupMenuBackground (g, W, H);
        MenuStyle::Header hd (MenuStyle::fonts(), MenuStyle::Badge::ofUi (MenuStyle::icoParams), "Ampire", "NAM loader  v" JucePlugin_VersionString);
        hd.setBounds (7, 7, W - 14, 52);
        { juce::Graphics::ScopedSaveState ss (g); g.setOrigin (7, 7); hd.paint (g); }
        int y = 7 + 52;
        for (auto& r : rows)
        {
            const int h = r.sep ? 11 : 32;
            lf.drawPopupMenuItem (g, { 7, y, W - 14, h }, r.sep, r.on, false, r.tick, r.sub, r.text, {}, r.icon, nullptr);
            y += h;
        }
        juce::File out (arg (2)); out.deleteFile();
        juce::FileOutputStream os (out); juce::PNGImageFormat().writeImageToStream (img, os);
        return 0;
    }
    if (mode == "reopen")       // AmpireTool reopen <nam> : reouverture de projet (setState puis prepareToPlay aussitot)
    {
        juce::MemoryBlock state;
        {
            AmpireProcessor a;
            a.prepareToPlay (48000.0, 256);
            a.loadCaptureNow (0, juce::File (arg (2)));
            a.getStateInformation (state);
        }
        AmpireProcessor b;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        b.setStateInformation (state.getData(), (int) state.getSize());
        b.prepareToPlay (44100.0, 512);                      // comme Reaper a l'ouverture : juste apres le setState
        while (juce::Time::getMillisecondCounterHiRes() - t0 < 15000)
        {
            const auto si = b.getSlotInfo (0);
            if (si.loaded && ! si.loading) break;
            juce::Thread::sleep (10);
        }
        const auto si = b.getSlotInfo (0);
        std::printf ("reopen: loaded=%d loading=%d err=%s  %.0f ms\n", (int) si.loaded, (int) si.loading, si.error.toRawUTF8(),
                     juce::Time::getMillisecondCounterHiRes() - t0);
        return si.loaded && ! si.loading ? 0 : 4;
    }

    if (mode == "param")
    {
        const double rate = arg (5).getDoubleValue(); const int block = arg (6).getIntValue();
        AmpireProcessor proc;
        setP (proc, "oversample", arg (7).getFloatValue()); setP (proc, "size", arg (8).getFloatValue());
        setP (proc, "outmode", 0.0f);
        proc.setPlayConfigDetails (2, 2, rate, block);
        proc.prepareToPlay (rate, block);
        if (! proc.loadCaptureNow (0, juce::File (arg (4)))) { std::printf ("load: %s\n", proc.getSlotInfo (0).error.toRawUTF8()); return 2; }
        struct Ev { double t0, t1; juce::String id; float a, b; };
        std::vector<Ev> evs;
        for (int i = 9; i < argc; ++i)
        {
            const auto e = arg (i); const auto when = e.upToFirstOccurrenceOf (" ", false, false);
            const double t0 = when.getDoubleValue(), t1 = when.contains ("-") ? when.fromFirstOccurrenceOf ("-", false, false).getDoubleValue() : t0;
            for (auto kv : juce::StringArray::fromTokens (e.fromFirstOccurrenceOf (" ", false, false), ";", {}))
            {
                const auto v = kv.fromFirstOccurrenceOf ("=", false, false);
                const float a = v.getFloatValue(), b = v.contains (">") ? v.fromFirstOccurrenceOf (">", false, false).getFloatValue() : a;
                evs.push_back ({ t0, t1, kv.upToFirstOccurrenceOf ("=", false, false).trim(), a, b });
            }
        }
        for (auto& e : evs) if (e.t0 == 0.0) setP (proc, e.id.toRawUTF8(), e.a);
        proc.prepareToPlay (rate + 1.0, block); proc.prepareToPlay (rate, block);     // voix construite avec les reglages de t = 0
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (arg (2))));
        juce::AudioBuffer<float> input (1, (int) r->lengthInSamples); r->read (&input, 0, input.getNumSamples(), 0, true, false);
        const int n = input.getNumSamples();
        juce::AudioBuffer<float> out (2, n), io (2, block); juce::MidiBuffer mb;
        double worst = 0.0, total = 0.0;
        for (int pos = 0; pos < n; pos += block)
        {
            const double t = pos / rate;
            for (auto& e : evs)
                if (t >= e.t0 && (t <= e.t1 + block / rate)) setP (proc, e.id.toRawUTF8(), e.t1 > e.t0 ? e.a + (e.b - e.a) * (float) juce::jlimit (0.0, 1.0, (t - e.t0) / (e.t1 - e.t0)) : e.a);
            const int len = juce::jmin (block, n - pos);
            io.setSize (2, len, false, false, true);
            io.copyFrom (0, 0, input, 0, pos, len); io.copyFrom (1, 0, input, 0, pos, len);
            const auto t0 = juce::Time::getHighResolutionTicks();
            proc.processBlock (io, mb);
            const double s = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
            total += s; worst = juce::jmax (worst, s);
            out.copyFrom (0, pos, io, 0, 0, len); out.copyFrom (1, pos, io, 1, 0, len);
        }
        std::printf ("%s | CPU %.2f %%  bloc le plus long %.0f us\n", proc.getSlotInfo (0).meta.formatLine().toRawUTF8(), 100.0 * total / (n / rate), worst * 1.0e6);
        juce::File f (arg (3)); f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), rate, 1, 32, {}, 0));
        w->writeFromAudioSampleBuffer (out, 0, n);
        return 0;
    }

    if (mode == "status")
    {
        // status <capture> <capture a beaucoup de reglages> <png> : chaque message de la zone d'etat, a plusieurs tailles, doit tenir dans
        // la zone redessinee (sinon il est coupe a l'ecran) : aucun pixel ne change en dehors
        AmpireProcessor proc; proc.prepareToPlay (48000.0, 256);
        auto run = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
        const char* msgs[] = { "GAIN   fixed in this capture", "GAIN   step 3 / 12", "A2 LITE   only one size in this capture", "A2 FULL   (best quality)", "A2 LITE   (less CPU)", "BYPASS   OFF",
            "OUTPUT   +40.0 dB", "PRESENCE BOOST   10.0", "IMPULSE STACK   load Impulse on this track", "IMPULSE STACK   REAPER only", "IMPULSE STACK   OFF",
            "Preset saved: Rythmique tres saturee pour morceau numero 12 version longue", "PRESET   Rythmique tres saturee pour morceau numero 12 version longue",
            "Default capture folder: Captures_personnelles_guitare_et_basse_2026", "Preset exported: Rythmique tres saturee.ampire", "Not an Ampire preset", "Export failed",
            "MIDI LEARN: move a control for A2 Full / Lite", "MIDI LEARN: move a control for Previous capture", "Power (bypass) = CC 127 channel 16", "Next capture = Program Change 127 channel 16" };
        int bad = 0, n = 0;
        for (int c = 0; c < 2; ++c)
        {
            proc.loadCapture (0, juce::File (arg (2 + c))); proc.waitForLoads (20000);
            for (int w : { 747, 800, 934, 1121, 1300, 1494, 1867, 2241 })
            {
                std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
                ed->setSize (w, juce::roundToInt ((float) w * 0.4f)); ed->setVisible (true); run (350);
                auto* ae = dynamic_cast<AmpireEditor*> (ed.get());
                const float k = (float) w / 3600.0f;
                const juce::Rectangle<int> cell ((int) std::ceil (2133.0f * k) + 1, (int) (180.0f * k), (int) (766.0f * k) - 1, (int) (450.0f * k));
                const auto zone = juce::Rectangle<float> (2134.0f * k, 194.0f * k, 760.0f * k, 422.0f * k).toNearestInt().reduced (1, 1);
                auto lit = [&] (const juce::Image& im, bool outside) { int t = 0; for (int y = cell.getY(); y < cell.getBottom(); ++y) for (int x = cell.getX(); x < cell.getRight(); ++x)
                    if (zone.contains (x, y) != outside && im.getPixelAt (x, y).getBrightness() > 0.45f) ++t; return t; };
                for (auto* m : msgs)
                {
                    ae->showStatus (m);
                    const auto im = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                    const int out = lit (im, true), in = lit (im, false); ++n;
                    if (out > 0 || in < 20) { std::printf ("NON  %d px, capture %d : %s (%d pixels dehors)\n", w, c, m, out); ++bad; }
                    if (w == 747 || w == 1494) { juce::File o (arg (4) + juce::String (c) + "_" + juce::String (w) + "_" + juce::String (n).paddedLeft ('0', 4) + ".png"); o.deleteFile(); juce::FileOutputStream os (o);
                        juce::PNGImageFormat().writeImageToStream (im.getClippedImage (cell.expanded (4, 2)), os); }
                }
            }
        }
        std::printf ("%d messages verifies, %d coupes\n", n, bad);
        return bad;
    }
    if (mode == "colours")
    {
        // colours <prefixe png> <capture> : menu « Glow intensity & Colour », nuancier (vrais clics), enregistrement, reouverture
        using juce::uint32;
        auto run = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
        int bad = 0;
        auto check = [&bad] (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok " : "NON", what.toRawUTF8()); if (! ok) ++bad; };
        const auto settings = WigaWindowSize::file ("Ampire");
        settings.getParentDirectory().createDirectory();
        settings.replaceWithText ("<StudioWigaSettings defaultSize=\"2\" ledGlow=\"1.0\" ledColour=\"ffeba947\" meterColour=\"ffff8014\"/>");       // reglages d'avant la 1.5
        AmpireProcessor proc; proc.prepareToPlay (48000.0, 256); proc.loadCapture (0, juce::File (arg (3))); proc.waitForLoads (20000);
        juce::AudioBuffer<float> buf (2, 256); juce::MidiBuffer mb;
        auto feed = [&] { for (int k = 0; k < 24; ++k) { for (int i = 0; i < 256; ++i) { const float v = 0.5f * std::sin ((float) (k * 256 + i) * 0.05f); buf.setSample (0, i, v); buf.setSample (1, i, v); } proc.processBlock (buf, mb); run (25); } };
        std::unique_ptr<juce::AudioProcessorEditor> ed;
        auto open = [&] { ed.reset(); ed.reset (proc.createEditor()); ed->setSize (1494, 598); ed->setVisible (true); run (300); feed(); };
        auto snap = [&] { return ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f); };
        auto shot = [&] (const char* n) { auto img = snap(); juce::File o (arg (2) + n + ".png"); o.deleteFile(); juce::FileOutputStream os (o); juce::PNGImageFormat().writeImageToStream (img, os); };
        auto led = [&] (float uy) { const auto img = snap(); uint32 best = 0; int top = 0; for (int y = -3; y <= 3; ++y) { const auto c = img.getPixelAt (juce::roundToInt (315 * 0.415f), juce::roundToInt (uy * 0.415f) + y); if (c.getRed() + c.getGreen() + c.getBlue() > top) { top = c.getRed() + c.getGreen() + c.getBlue(); best = c.getARGB(); } } return best; };
        open();
        auto* ae = dynamic_cast<AmpireEditor*> (ed.get());
        auto menu = ae->buildContextMenu (-1);
        juce::StringArray items;
        for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            if (it.getItem().text.containsIgnoreCase ("colour") && it.getItem().subMenu != nullptr)
                for (juce::PopupMenu::MenuItemIterator s (*it.getItem().subMenu); s.next();) if (s.getItem().text.isNotEmpty()) items.add (s.getItem().text + (s.getItem().isEnabled ? "" : " (grise)"));
        std::printf ("menu couleurs : %s\n", items.joinIntoString (" | ").toRawUTF8());
        check (items.size() == 4, "les 4 lignes du menu");
        check (led (560) == 0xffffb000, "ancien orange enregistre -> ambre  " + juce::String::toHexString ((juce::int64) led (560)));
        auto pick = [&] (int which, int swatchIndex, bool def)
        {
            dynamic_cast<AmpireEditor*> (ed.get())->openColourPicker (nullptr, which); run (200);
            WigaColourPicker* p = nullptr;
            std::function<void (juce::Component*)> find = [&] (juce::Component* c) { if (auto* w = dynamic_cast<WigaColourPicker*> (c)) p = w; for (auto* k : c->getChildren()) find (k); };
            find (ed.get());
            if (p == nullptr) { check (false, "nuancier ouvert"); return; }
            const float k = juce::jlimit (0.85f, 1.6f, 1494.0f / 747.0f);
            auto click = [&] (float x, float y) { const juce::Point<float> a (x * k, y * k); const auto now = juce::Time::getCurrentTime(); p->mouseDown (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), a, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, p, p, now, a, now, 1, false)); };
            if (def) { click (191.0f, 247.0f); run (300); return; }
            click (26.0f + 27.0f * (float) swatchIndex, 46.0f); run (150); feed(); shot (which == 1 ? "1_nuancier" : which == 2 ? "2_haut" : "3_bouton");
            click ((float) p->getWidth() / k - 45.0f, 247.0f); run (300);
        };
        pick (1, 0, false); check (led (560) == 0xff4fc3f7, "LEDs bleues tout de suite  " + juce::String::toHexString ((juce::int64) led (560)));
        pick (2, 2, false); pick (3, 5, false);
        std::printf ("reglages : %s\n", settings.loadFileAsString().replace ("\n", " ").toRawUTF8());
        open(); check (led (560) == 0xff4fc3f7, "couleur gardee a la reouverture"); shot ("4_reouvert");
        pick (1, 0, true); feed(); check (led (560) == 0xffffb000, "Default = ambre");
        AmpireSettings::setMeterColour ("Ampire", false, 0xffff8014); open(); check (led (560) == 0xffff8014, "orange choisi expres : garde");
        std::printf ("%d erreur(s)\n", bad);
        return bad;
    }
    if (mode == "ui")
    {
        // ui <prefixe png> <pnam> <nam A2 lite/full> <nam paliers> : clics sur la facade, etats affiches
        AmpireProcessor proc; proc.prepareToPlay (48000.0, 256);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto* ae = dynamic_cast<AmpireEditor*> (ed.get());
        ed->setVisible (true);
        auto run = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
        int bad = 0;
        auto check = [&bad] (bool ok, const juce::String& what) { std::printf ("%s  %s\n", ok ? "ok " : "NON", what.toRawUTF8()); if (! ok) ++bad; };
        auto get = [&proc] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
        auto shot = [&] (const char* n) { auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::File o (arg (2) + n + ".png"); o.deleteFile(); juce::FileOutputStream os (o); juce::PNGImageFormat().writeImageToStream (img, os); };
        auto at = [&] (float ux, float uy) { const float k = (float) ed->getWidth() / 3600.0f; return juce::Point<int> (juce::roundToInt (ux * k), juce::roundToInt (uy * k)); };
        auto mouse = [&] (float ux, float uy, float dyUnits, int clicks)
        {
            const auto p = at (ux, uy), q = at (ux, uy + dyUnits);
            auto* c = ed->getComponentAt (p);
            if (c == nullptr) { std::printf ("rien sous %.0f %.0f\n", ux, uy); return; }
            const auto now = juce::Time::getCurrentTime();
            const auto a = c->getLocalPoint (ed.get(), p).toFloat(), b = c->getLocalPoint (ed.get(), q).toFloat();
            auto ev = [&] (juce::Point<float> pos) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, c, c, now, a, now, clicks, dyUnits != 0.0f); };
            if (clicks == 2) { c->mouseDoubleClick (ev (a)); return; }
            c->mouseDown (ev (a)); if (dyUnits != 0.0f) c->mouseDrag (ev (b)); c->mouseUp (ev (b));
        };
        const juce::File pn (arg (3)), nam (arg (4)), ladder (arg (5));
        proc.loadCapture (0, nam); proc.waitForLoads (20000); run (500); shot ("1_a2");
        mouse (352, 996, 0, 1); run (300); check (get ("active") < 0.5f, "BYPASS : coupe"); shot ("2_bypass");
        mouse (352, 996, 0, 1); run (300); check (get ("active") > 0.5f, "BYPASS : remis en marche");
        mouse (352, 1118, 0, 1); run (400); check (get ("size") < 0.5f, "A2 LITE : LITE"); shot ("3_lite");
        mouse (352, 1118, 0, 1); run (300); check (get ("size") > 0.5f, "A2 LITE : FULL");
        mouse (2448, 1114, -300, 1); run (100); check (std::abs (get ("gainstep") - 0.5f) < 1e-4f, "GAIN bloque a 5 sur une capture ordinaire"); shot ("4_gain_sans");
        mouse (720, 1114, -120, 1); run (100); check (get ("input") > 0.5f, "INPUT tourne"); shot ("5_input");
        mouse (720, 1114, 0, 2); run (60); check (std::abs (get ("input")) < 1e-3f, "INPUT double-clic = 0");
        mouse (3248, 996, 0, 1); run (400); shot ("6_mixform"); check (ed->getComponentAt (at (352, 996)) != nullptr, "MIXFORM ouvre le panneau");
        if (auto* p = proc.apvts.getParameter ("mf_on")) p->setValueNotifyingHost (1.0f);
        proc.loadCapture (0, ladder); proc.waitForLoads (20000); run (400);
        ed.reset(); ed.reset (proc.createEditor()); ae = dynamic_cast<AmpireEditor*> (ed.get()); ed->setVisible (true); run (400);
        if (proc.getSlotInfo (0).meta.breakpoints.size() >= 2)
        {
            mouse (2448, 1114, -200, 1); run (300); check (get ("gainstep") > 0.6f, "GAIN choisit le palier"); shot ("7_paliers");
            proc.loadCapture (0, ladder); proc.waitForLoads (20000); run (300); check (std::abs (get ("gainstep") - 0.5f) < 1e-4f, "paliers : GAIN revient a 5 au chargement");
        }
        proc.loadCapture (0, pn); proc.waitForLoads (20000); run (500); shot ("8_pnam");
        const float b0 = get ("capboost"); mouse (650, 547, 0, 1); run (300); check (get ("capboost") != b0, "BOOST dans l'ecran"); 
        mouse (2448, 1114, -100, 1); run (60); check (get ("capgain") > 0.67f, "GAIN de l'ampli"); shot ("9_gain");
        mouse (2448, 1114, 0, 2); run (60); check (std::abs (get ("capgain") - proc.getSlotInfo (0).meta.control (capGain)->defNorm()) < 1e-3f, "GAIN double-clic = depart de la capture");
        mouse (2964, 276, 0, 1); run (400); shot ("10_biblio");
        ed.reset();
        return bad;
    }

    if (mode == "capstate")
    {
        auto run = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
        int bad = 0;
        auto check = [&bad] (bool ok, const char* what) { std::printf ("%s  %s\n", ok ? "ok " : "NON", what); if (! ok) ++bad; };
        auto get = [] (AmpireProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); };
        auto near = [] (float a, float b) { return std::abs (a - b) < 1.0e-4f; };
        juce::MemoryBlock state;
        const juce::File pn (arg (2)), nam (arg (3));
        {
            AmpireProcessor a; a.prepareToPlay (48000.0, 256);
            a.loadCapture (0, pn); a.waitForLoads (20000); run (100);
            const auto m = a.getSlotInfo (0).meta;
            for (auto& c : m.controls)
            {
                auto* p = a.apvts.getParameter (kCapIds[c.slot]);
                std::printf ("     %-12s -> %-12s %s  (%s .. %s)  hote : %s\n", c.name.toRawUTF8(), kCapIds[c.slot], c.text (get (a, kCapIds[c.slot])).toRawUTF8(),
                             c.text (0.0f).toRawUTF8(), c.text (1.0f).toRawUTF8(), p->getText (p->getValue(), 32).toRawUTF8());
                check (near (get (a, kCapIds[c.slot]), c.defNorm()), "valeur de depart");
                check (near (p->getValueForText (p->getText (p->getValue(), 32)), c.defNorm()), "texte -> valeur");
            }
            setP (a, "capgain", 0.2f); setP (a, "capboost", 0.0f);
            check (a.savePreset ("cap test"), "preset enregistre"); check (! a.isPresetDirty(), "preset propre");
            a.getStateInformation (state);
            // CC sur BASS : suit le potard en service
            a.ccMap[AmpireProcessor::lBass] = 20;
            juce::AudioBuffer<float> b (2, 256); b.clear(); juce::MidiBuffer mb; mb.addEvent (juce::MidiMessage::controllerEvent (1, 20, 127), 0);
            a.processBlock (b, mb); run (60);
            check (get (a, "capbass") > 0.99f && near (get (a, "bass"), 5.0f), "CC de BASS -> Bass de l'ampli capture");
            a.loadCapture (0, nam); a.waitForLoads (20000); run (100);
            check (near (get (a, "capgain"), 0.2f), "capture ordinaire : reglages gardes de cote");
            mb.clear(); mb.addEvent (juce::MidiMessage::controllerEvent (1, 20, 0), 0); b.clear(); a.processBlock (b, mb); run (60);
            check (get (a, "bass") < 0.1f && get (a, "capbass") > 0.99f, "CC de BASS -> tone stack");
            check (a.loadPreset ("cap test"), "preset relu"); run (100);
            check (near (get (a, "capgain"), 0.2f) && near (get (a, "capboost"), 0.0f) && ! a.isPresetDirty(), "preset : reglages retrouves, propre");
            a.loadCapture (0, pn); a.waitForLoads (20000); run (100);
            check (near (get (a, "capgain"), m.control (capGain)->defNorm()), "capture rechargee : valeurs de depart");
            a.loadCapture (0, juce::File ("/tmp/absent.pnam")); a.waitForLoads (20000); run (100);
            check (a.getSlotInfo (0).error.isNotEmpty() && a.getSlotInfo (0).loaded, "fichier absent : message, ancienne capture gardee");
            a.deletePreset ("cap test");
        }
        {
            AmpireProcessor b; b.setStateInformation (state.getData(), (int) state.getSize()); b.prepareToPlay (44100.0, 512);
            b.waitForLoads (20000); run (200);
            check (b.getSlotInfo (0).loaded && near (get (b, "capgain"), 0.2f) && near (get (b, "capboost"), 0.0f), "projet rouvert : reglages retrouves");
        }
        {
            // fichier introuvable : copie du projet
            const auto moved = pn.getSiblingFile (pn.getFileName() + ".x");
            pn.moveFileTo (moved);
            AmpireProcessor b; b.setStateInformation (state.getData(), (int) state.getSize()); b.prepareToPlay (48000.0, 256);
            b.waitForLoads (20000); run (200);
            const auto si = b.getSlotInfo (0);
            check (si.loaded && si.fromEmbedded && si.meta.parametric && near (get (b, "capgain"), 0.2f), "fichier deplace : copie du projet, reglages retrouves");
            moved.moveFileTo (pn);
        }
        return bad;
    }

    if (mode == "process" || mode == "bench")
    {
        const bool bench = mode == "bench";
        const double rate = (bench ? arg (3) : arg (4)).getDoubleValue();
        const int block = (bench ? arg (4) : arg (5)).getIntValue();
        AmpireProcessor proc;
        setP (proc, "oversample", (bench ? arg (5) : arg (9)).isNotEmpty() ? (bench ? arg (5) : arg (9)).getFloatValue() : 1.0f);
        setP (proc, "size", 1.0f - (bench ? arg (6) : arg (10)).getFloatValue());
        // reglages supplementaires : AMPIRE_SET="mf_on=1;mf_sub=6;..." (valeurs reelles)
        for (auto kv : juce::StringArray::fromTokens (juce::SystemStats::getEnvironmentVariable ("AMPIRE_SET", {}), ";", {}))
            if (kv.contains ("=")) setP (proc, kv.upToFirstOccurrenceOf ("=", false, false).trim().toRawUTF8(), kv.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
        proc.setPlayConfigDetails (2, 2, rate, block);
        proc.prepareToPlay (rate, block);
        proc.loadCaptureNow (0, juce::File (bench ? arg (2) : arg (6)));
        
        proc.prepareToPlay (rate, block);      // voix construites a la bonne frequence
        const auto si = proc.getSlotInfo (0);
        std::printf ("A: loaded=%d %s | os=%d err=%s\n", (int) si.loaded, si.meta.formatLine().toRawUTF8(), si.osFactor, si.error.toRawUTF8());

        // signal : fichier wav ou guitare synthetique (corde pincee)
        juce::AudioBuffer<float> input;
        const juce::String src = bench ? juce::String ("sine") : arg (2);
        if (src != "sine")
        {
            juce::AudioFormatManager fm; fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (src)));
            if (r == nullptr) { std::printf ("cannot read input\n"); return 2; }
            input.setSize (1, (int) r->lengthInSamples);
            r->read (&input, 0, (int) r->lengthInSamples, 0, true, false);
        }
        else
        {
            const int n = (int) (rate * (bench ? 4.0 : 3.0));
            input.setSize (1, n);
            juce::Random rnd (1);
            for (int i = 0; i < n; ++i)
            {
                const double t = (double) i / rate, tn = std::fmod (t, 0.75);
                double v = 0.0;
                for (int h = 1; h <= 8; ++h) v += std::sin (juce::MathConstants<double>::twoPi * 82.41 * h * t) / h * std::exp (-tn * (2.0 + h));
                input.setSample (0, i, (float) (0.25 * v));
            }
        }
        const int n = input.getNumSamples();
        juce::AudioBuffer<float> out (2, n);
        juce::AudioBuffer<float> io (2, block);
        juce::MidiBuffer mb;
        const auto t0 = juce::Time::getHighResolutionTicks();
        for (int pos = 0; pos < n; pos += block)
        {
            const int len = juce::jmin (block, n - pos);
            io.setSize (2, len, false, false, true);
            io.copyFrom (0, 0, input, 0, pos, len);
            io.copyFrom (1, 0, input, 0, pos, len);
            proc.processBlock (io, mb);
            out.copyFrom (0, pos, io, 0, 0, len);
            out.copyFrom (1, pos, io, 1, 0, len);
        }
        const double secs = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
        float peak = 0, rms = 0; bool finite = true;
        for (int i = 0; i < n; ++i) { const float v = out.getSample (0, i); if (! std::isfinite (v)) finite = false; peak = juce::jmax (peak, std::abs (v)); rms += v * v; }
        rms = std::sqrt (rms / (float) n);
        std::printf ("processed %.2f s in %.3f s  -> realtime x%.1f  (CPU %.1f %%)  peak %.2f dBFS  rms %.2f dBFS  finite=%d  latency=%d\n",
                     n / rate, secs, (n / rate) / secs, 100.0 * secs / (n / rate),
                     juce::Decibels::gainToDecibels (peak), juce::Decibels::gainToDecibels (rms), (int) finite, proc.getReportedLatency());
        if (! bench)
        {
            juce::File f (arg (3)); f.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), rate, 2, 24, {}, 0));
            if (w) w->writeFromAudioSampleBuffer (out, 0, n);
        }
        return finite ? 0 : 3;
    }
    return 1;
}
