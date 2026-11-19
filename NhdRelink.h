#pragma once
// NINE HANDS | DSP - retrouver une capture NAM ou une IR dont le chemin enregistre dans le projet n'existe plus
// (projet ouvert sur un autre ordinateur, fichier deplace).
//
// Ordre de recherche :
//   1. la table de Session (application NINE HANDS | DSP d'export / import de projets REAPER) :
//        Windows : %APPDATA%\Nine Hands DSP\Session\relink.xml
//        macOS   : ~/Library/Nine Hands DSP/Session/relink.xml
//      <Relink><F orig="ancien chemin" name="capture.nam" size="123" path="nouveau chemin"/>...</Relink>
//   2. un fichier de meme nom (et de meme taille si connue) dans le dossier de la bibliotheque du plugin.
// Si rien n'est trouve, le plugin utilise la copie enregistree dans le projet.
#include <juce_core/juce_core.h>

namespace nhd
{
    struct Relink
    {
        static juce::File tableFile()
        {
            return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("Nine Hands DSP").getChildFile ("Session").getChildFile ("relink.xml");
        }

        // expectedSize < 0 : taille inconnue (seul le nom compte)
        static juce::File find (const juce::String& origPath, const juce::String& name, juce::int64 expectedSize,
                                const juce::File& libraryRoot)
        {
            const auto fileName = name.isNotEmpty() ? name : juce::File::createFileWithoutCheckingPath (origPath).getFileName();
            auto sizeOk = [expectedSize] (const juce::File& f) { return expectedSize < 0 || f.getSize() == expectedSize; };

            if (auto x = juce::XmlDocument::parse (tableFile()))
            {
                juce::File byName;
                for (auto* e : x->getChildWithTagNameIterator ("F"))
                {
                    const juce::File p (e->getStringAttribute ("path"));
                    if (! juce::File::isAbsolutePath (p.getFullPathName()) || ! p.existsAsFile()) continue;
                    if (origPath.isNotEmpty() && e->getStringAttribute ("orig") == origPath) return p;
                    if (byName == juce::File() && fileName.isNotEmpty()
                        && e->getStringAttribute ("name").equalsIgnoreCase (fileName) && sizeOk (p))
                        byName = p;
                }
                if (byName.existsAsFile()) return byName;
            }

            if (fileName.isNotEmpty() && libraryRoot.isDirectory())
            {
                int seen = 0;
                for (const auto& entry : juce::RangedDirectoryIterator (libraryRoot, true, "*", juce::File::findFiles))
                {
                    if (++seen > 50000) break;                       // tres grosse bibliotheque : on s'arrete la
                    const auto f = entry.getFile();
                    if (f.getFileName().equalsIgnoreCase (fileName) && sizeOk (f)) return f;
                }
            }
            return {};
        }
    };
}
