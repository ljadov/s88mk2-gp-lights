#pragma once
// Accès HID direct au light guide des Komplete Kontrol S-series MK2.
// Protocole (non officiel, documenté par SynthesiaKontrol / LightKontrol) :
//   VID 0x17CC, PID 0x1610 (S49), 0x1620 (S61), 0x1630 (S88)
//   init       : [0xA0, 0x00, 0x00]
//   light guide: [0x81, c0, c1, ... cN-1]   un octet de palette par touche
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

struct hid_device_;

class KontrolDevice
{
  public:
    static constexpr int kMaxKeys = 88;

    KontrolDevice();
    ~KontrolDevice();

    void start(); // lance le thread d'écriture (reconnexion auto)
    void stop();  // éteint les LEDs et ferme le périphérique

    // Toutes ces méthodes sont non bloquantes : elles modifient un tampon
    // que le thread d'écriture envoie au clavier (~30 fois/s max).
    void setNote(int midiNote, uint8_t color);
    void setRange(int lowNote, int highNote, uint8_t color);
    void clear();
    // Remplace tout le clavier d'un coup ; colorsByNote[n] = couleur de la note MIDI n.
    void setAllNotes(const std::array<uint8_t, 128> &colorsByNote);

    bool isConnected() const { return fConnected.load(); }
    std::string modelName() const;
    // Compte rendu de la derniere recherche du clavier (interfaces HID vues, erreurs).
    std::string probeReport() const;
    std::string errorReport() const;
    // En pause, l'extension n'ecrit plus rien : Komplete Kontrol garde le light guide.
    void setPaused(bool paused);

    // Couche "carte de notes" (plugin Kontrol Lights Map), posee par-dessus les zones.
    // Valeurs : 0 = transparent, 1 = eteint force, 4..71 = couleur. replace = la carte remplace les zones.
    void setOverlay(const std::array<uint8_t, 128> &colors, bool replace, bool active);
    // Ignore les donnees "en direct" deja presentes (appele au changement de rackspace).
    void markLiveSeen();
    // Publie l'image des zones pour l'editeur du plugin Kontrol Lights Map (Windows).
    void publishZones(const std::array<uint8_t, 128> &colorsByNote);
    int lowestNote() const { return fLowestNote.load(); }

    // Boutons rotatifs : en mode light guide (A0), le clavier n'envoie plus leurs CC en MIDI,
    // il les envoie en HID (rapport 0x01). Le gestionnaire recoit (bouton 0..7, delta brut).
    // Appele depuis le thread du peripherique, jamais pendant une pause (KK garde le clavier).
    using KnobHandler = std::function<void(int knob, int delta)>;
    void setKnobHandler(KnobHandler h);
    // Les 8 boutons au-dessus des ecrans : (bouton 0..7, appuye). Meme thread, meme regle de pause.
    using ButtonHandler = std::function<void(int button, bool pressed)>;
    void setButtonHandler(ButtonHandler h);
    // Voyant d'un des 8 boutons du haut (0..7). Rien n'est envoye tant qu'aucun voyant n'a ete regle.
    void setButtonLight(int button, bool on);
    // Eclair bref (plein eclat) sur le voyant d'un bouton du haut, puis retour a son etat.
    void flashButtonLight(int button);
    // Couleurs des voyants (meme palette que le light guide) : au repos et allume/eclair. button -1 = tous.
    void setButtonColors(int button, uint8_t idle, uint8_t active);
    // Couleurs au repos venant de la carte Kontrol Lights Map (0 = garder setButtonColors, 1 = eteint).
    void setButtonOverrides(const std::array<uint8_t, 8> &colors);
    // Boutons sans fonction (song part inexistante) : voyant eteint.
    void setButtonsVisible(const std::array<bool, 8> &visible);
    // Derniers rapports HID recus (diagnostic)
    std::string inputReport() const;
    std::string buttonLightsReport() const;
    int keyCount() const { return fKeyCount.load(); }

  private:
    void run();
    bool tryOpen();
    void closeDevice();
    void readInput(int timeoutMs); // lit un rapport HID entrant, s'il y en a un
    void waitAndRead(std::chrono::milliseconds maxWait, bool stopWhenDirty);
    void writeButtonLights(bool force);

    hid_device_ *fDev = nullptr;
    std::array<uint8_t, kMaxKeys> fKeys{};
    mutable std::mutex fMutex;
    std::condition_variable fCv;
    bool fDirty = true;
    std::atomic<bool> fRunning{false};
    std::atomic<bool> fConnected{false};
    std::atomic<int> fLowestNote{21}; // A0 sur un S88
    std::atomic<int> fKeyCount{88};
    std::string fModel;
    std::array<uint8_t, 128> fOverlay{};
    bool fOverlayReplace = false;
    bool fOverlayActive = false;
    uint32_t fLiveSeen = 0;
    void *fLiveMapping = nullptr;
    void *fZonesMapping = nullptr;
    void *fZonesView = nullptr;
    const void *fLiveView = nullptr;
    void pollLiveMap(); // lit le canal direct du plugin (Windows)
    bool fPaused = false;
    std::chrono::steady_clock::time_point fLastInit{};
    int fWriteErrors = 0;
    std::string fLastError;
    std::string fProbeReport = "(...)";
    std::thread fThread;
    KnobHandler fKnobHandler;
    ButtonHandler fButtonHandler;
    uint8_t fButtonsPrev[10]{};
    bool fButtonsValid = false;
    std::string fLastButton = "aucun";
    std::array<bool, 8> fButtonLights{};
    bool fLightsUsed = true; // voyants faiblement allumes des le depart
    std::array<uint8_t, 8> fIdleColor{68, 68, 68, 68, 68, 68, 68, 68};   // blanc sombre
    std::array<uint8_t, 8> fActiveColor{71, 71, 71, 71, 71, 71, 71, 71}; // blanc clair
    std::array<std::chrono::steady_clock::time_point, 8> fFlashUntil{};
    std::array<bool, 8> fFlashing{};
    std::array<uint8_t, 8> fButtonOverride{};
    std::array<bool, 8> fButtonVisible{true, true, true, true, true, true, true, true};
    std::string fLastLedFrame = "aucun";
    int fLiveUpdates = 0;
    bool fLightsDirty = false;
    std::array<int, 8> fKnobRaw{};
    bool fKnobRawValid = false;
    std::array<long, 8> fKnobTotal{};
    int fInputCount = 0;
    std::string fLastInputHex[2]; // [0] = rapport 0x01 (boutons rotatifs), [1] = autre
};
