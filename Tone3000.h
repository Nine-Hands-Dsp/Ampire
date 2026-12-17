#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>
#include <vector>

// ============================================================================
// TONE3000 (API officielle v1, offre gratuite non commerciale) : connexion OAuth 2.0 + PKCE par le navigateur
// (redirection vers un petit serveur local 127.0.0.1), listes Favorites / Created / Trending / Latest, flux
// « Select » (Browse TONE3000) et synchronisation des tones dans le dossier de captures, rangement compatible NAMMAN :
//   <dossier>/<Categorie>/<nom du tone>/  + metadata.json ; versions remplacees deplacees dans _Archive (rien n'est efface).
// La cle publique (client_id) est la seule cle embarquee : aucune cle secrete dans le plugin.
// Un seul client partage par toutes les fenetres d'Ampire (SharedResourcePointer).
// ============================================================================
namespace t3k
{
    struct Tone
    {
        juce::String id, title, gear, format, license, user, avatar, image, url, updatedAt;
        int a1 = 0, a2 = 0, irs = 0, models = 0;
        float match = -1.0f;                  // recherche par le son : ressemblance 0..1 (-1 = non renseignee)
        juce::var model;                      // recherche par le son : capture la plus proche (pour l'ecoute)
        static Tone fromVar (const juce::var& v);
        juce::String gearLabel() const;      // Amp + Cab, Amp, Pedal, Cabinet...
        juce::String formatBadge() const;    // A2, A1, IR
        juce::String category() const;       // dossier de rangement (NAMMAN)
    };

    struct Local                             // tone deja synchronise (metadata.json)
    {
        Tone tone;
        juce::File folder;
        juce::String syncedAt;
    };

    enum Tab { favorites, synced, created, trending, latest, bySound, numTabs };
    enum VersionMode { vBest, vA2, vA1, vCustom, vAll, numVersionModes };

    struct ListState
    {
        juce::Array<Tone> tones;
        int page = 0, totalPages = 1, total = 0;
        bool loading = false, loaded = false;
        juce::String error;
    };

    // recherche par le son (POST /uploads, PUT signe, POST /embeddings, POST /models/similar)
    struct SoundSearch
    {
        juce::String clipName, stage, error;   // stage : etape en cours (vide = rien en cours)
        double seconds = 0.0;
        bool busy = false, done = false;
    };

    // ecoute avant chargement : la premiere capture du tone, telechargee a part (jamais dans le dossier de captures)
    struct Audition
    {
        juce::String toneId, title, error;
        juce::File file;                       // pret quand non vide
        bool loading = false;
        juce::uint32 serial = 0;               // change a chaque nouvelle ecoute
    };

    struct Job
    {
        int done = 0, total = 0;
        bool running = false, failed = false;
        juce::String error;
    };

    class Client : public juce::ChangeBroadcaster,
                   private juce::AsyncUpdater
    {
    public:
        Client();
        ~Client() override;

        // ---- compte
        bool isSignedIn() const;
        bool isConnecting() const;
        juce::String getUsername() const;
        juce::String getAvatarUrl() const;
        juce::String getAuthError() const;
        void signIn (bool selectTone);       // ouvre le navigateur (selectTone = Browse TONE3000)
        void cancelSignIn();
        void signOut();

        // ---- listes
        ListState getList (Tab t) const;
        void refresh (Tab t);
        void loadMore (Tab t);

        // ---- dossier de captures et tones synchronises
        void setRoot (const juce::File& dir);
        juce::File getRoot() const;
        bool findLocal (const juce::String& toneId, Local& out) const;
        juce::String remoteUpdatedAt (const juce::String& toneId) const;   // derniere date connue en ligne
        juce::uint32 getLibraryVersion() const { return libraryVersion.load(); }   // change apres chaque synchronisation
        juce::uint32 getSelectCount() const { return selectCount.load(); }          // change apres chaque tone choisi par Browse

        // ---- synchronisation
        void sync (const Tone& t, const juce::String& folderName = {});   // folderName : nom du dossier d'un tone nouveau
        bool renameLocal (const juce::String& toneId, const juce::String& newName, juce::String& error);
        bool folderTaken (const Tone& t, const juce::String& folderName) const;   // un autre dossier porte deja ce nom
        bool getAskFolderName() const;
        bool isBusy (const juce::File& f) const;        // un telechargement en cours touche ce dossier / fichier
        void refreshLocal();
        void rescanAll();                                 // relit les metadata.json et revérifie les mises a jour
        void importFolder (const juce::File& src);        // tones deja synchronises ailleurs (NAMMAN...) ranges dans le dossier de captures
        void updateAll();                                 // telecharge les mises a jour de tous les tones synchronises
        juce::String getNotice() const;                   // message de resultat (quelques secondes)
        void setAskFolderName (bool b);
        Tone takeSelectedTone();             // tone choisi par Browse TONE3000 (une seule fois)
        Job getJob (const juce::String& toneId) const;
        int getVersionMode() const;
        void setVersionMode (int m);
        static juce::String versionModeName (int m);

        // ---- recherche par le son
        // fichier audio (WAV, AIFF, MP3 si le systeme sait le lire) : 2 a 30 s, mis en mono 48 kHz 24 bits
        void searchBySound (const juce::File& audioFile);
        // dernier riff deja en memoire (mono, a la frequence indiquee)
        void searchBySound (std::vector<float> mono, double sampleRate, const juce::String& name);
        SoundSearch getSoundSearch() const;
        static juce::String audioWildcard();

        // ---- ecoute avant chargement
        void audition (const Tone& t);
        void stopAudition();
        Audition getAudition() const;

        // ---- images (vignettes, avatars) : chargees en arriere-plan, nulles en attendant
        juce::Image getImage (const juce::String& url);

        static juce::String safeName (const juce::String& s);
       #if AMPIRE_TOOL
        void previewDemo (bool signedIn);     // outil Linux : donnees fictives pour les captures d'ecran
       #endif

    private:
        class Login;
        friend class Login;
        void handleAsyncUpdate() override { sendChangeMessage(); }
        void changed() { triggerAsyncUpdate(); }

        juce::String accessToken();                          // renouvelle le jeton si besoin (thread de travail)
        juce::var apiGet (const juce::String& pathAndQuery, int* statusOut = nullptr);
        bool exchangeCode (const juce::String& code, const juce::String& verifier, const juce::String& redirect);
        bool refreshToken();
        void fetchUser();
        void loginFinished (const juce::String& error, const juce::String& selectedToneId);
        void fetchPage (Tab t, int page);
        juce::var apiPostJson (const juce::String& path, const juce::String& json, int* statusOut = nullptr);
        void runSoundSearch (std::vector<float> mono, double rate, juce::String name);
        void runAudition (Tone t, juce::uint32 serial);
        juce::Array<juce::var> fetchModels (const juce::String& toneId, bool& anyAnswer);
        void runSync (Tone t, juce::String folderName);
        void scanLocal();
        void checkUpdates();
        void loadSettings();
        void saveSettings();

        mutable juce::CriticalSection lock;
        juce::String access, refresh_, username, avatarUrl, authError;
        juce::int64 expiresAt = 0;
        int versionMode = vBest;
        bool askFolderName = true;
        juce::String notice;
        juce::uint32 noticeUntil = 0;
        void setNotice (const juce::String& s);
        Tone selectedTone;
        juce::File root;
        ListState lists[numTabs];
        SoundSearch sound;
        Audition aud;
        juce::HashMap<juce::String, Local> local;            // cle : id du tone
        juce::HashMap<juce::String, juce::String> remoteDates;
        juce::HashMap<juce::String, Job> jobs;
        juce::HashMap<juce::String, juce::Image> images;
        juce::StringArray pendingImages, failedImages;
        std::unique_ptr<Login> login;
        std::atomic<bool> connecting { false }, quitting { false }, demo { false };
        std::atomic<juce::uint32> libraryVersion { 1 }, selectCount { 0 };
        juce::ThreadPool pool { 3 };
        juce::ThreadPool imagePool { 2 };
        JUCE_DECLARE_NON_COPYABLE (Client)
    };
}
