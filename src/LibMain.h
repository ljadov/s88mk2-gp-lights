#pragma once
#include "KontrolDevice.h"
#include "Zones.h"
#include <atomic>
#include <mutex>
#include "gigperformer/sdk/GigPerformerAPI.h"

class LibMain : public gigperformer::sdk::GigPerformerAPI
{
  public:
    explicit LibMain(LibraryHandle handle) : GigPerformerAPI(handle) {}
    ~LibMain() override;

    void Initialization() override;
    std::string GetProductDescription() override;

    int RequestGPScriptFunctionSignatureList(GPScript_AllowedLocations location,
                                             ExternalAPI_GPScriptFunctionDefinition **list) override;

    void OnOpen() override;
    void OnClose() override;
    void OnRackspaceActivated() override;
    void OnVariationChanged(int oldIndex, int newIndex) override;
    void OnSongPartChanged(int oldIndex, int newIndex) override;
    void OnSongChanged(int oldIndex, int newIndex) override;
    void OnModeChanged(int mode) override;
    void OnWidgetValueChanged(const std::string &widgetName, double newValue) override;
    // Ecoute les widgets (avec handle) du rackspace et du rackspace global : quand un widget bouge
    // (note de split d'un bloc MIDI In, couleur d'une carte...), les zones sont relues tout de suite.
    void listenToWidgets();
    std::vector<std::string> listenedWidgets;
    // Voyants "song parts" (mode setlist) : sombre = song part existante, vif = song part active,
    // eteint = pas de song part. Les boutons envoient toujours leurs CC (choix par le Rig Manager).
    void updateSongButtons();
    bool songPartButtons = true;
    std::atomic<bool> setlistMode{false};
    std::atomic<int> songPartCount{0};
    void OnMidiDeviceListChanged(std::vector<std::string> &inputs, std::vector<std::string> &outputs) override;

    // Boutons rotatifs -> CC MIDI injectes dans GP (le clavier ne les envoie plus en MIDI
    // tant que l'extension pilote le light guide).
    void onKnob(int knob, int delta);
    void onButton(int button, bool pressed);
    void findKnobMidiDevice();
    // Reglages du menu, enregistres dans %APPDATA%\KontrolLights.ini
    void loadSettings();
    void saveSettings();
    void adjustSetting(int menuIndex);
    int buttonHue = 17;  // couleur des boutons du haut (palette 1..17, 17 = blanc)
    int buttonIdle = 1;  // voyant au repos : 0 = eteint, 1..4 = nuance sombre..clair
    void applyButtonColors();
    bool buttonToggleAll = false;

    // Lit les blocs MIDI In du rackspace courant et affiche leurs zones.
    void refreshZones();
    std::vector<Zone> scanZones(bool logDetails);
    // Lit le plugin "Kontrol Lights Map" du rackspace (par son handle). false s'il n'y en a pas.
    bool readNoteMap(std::array<uint8_t, 128> &colors, bool &replace, bool &yield, bool logDetails);

    int GetMenuCount() override;
    std::string GetMenuName(int index) override;
    void InvokeMenu(int index) override;

    KontrolDevice device;
    bool autoClearOnRackspace = false;
    bool autoZones = true;      // affichage automatique des zones MIDI In
    bool layersInWhite = true;  // touches couvertes par plusieurs zones en blanc
    int zoneShade = 2;          // luminosité 0..3
    std::array<uint8_t, 8> mapButtons{}; // couleurs au repos des boutons du haut lues dans la carte
    bool pausedByMap = false; // pause posee par la case du plugin (et non par KK_SetYield)
    std::vector<std::pair<std::string, uint8_t>> colorOverrides; // handle -> couleur (GPScript)

    struct Knob
    {
        int cc;
        int channel; // 1..16
        int value = 0;
        int accum = 0;
    };
    std::mutex knobMutex;
    std::array<Knob, 8> knobs{{{14, 1}, {15, 1}, {16, 1}, {17, 1}, {18, 1}, {19, 1}, {20, 1}, {21, 1}}};
    bool knobsToMidi = true;
    int knobDivisor = 4;           // unites brutes par pas de CC (plus petit = plus sensible)
    std::string knobDevice;        // entree MIDI de GP ou injecter les CC
    std::string knobDeviceForced;  // choisie par KK_SetKnobMidiDevice

    // Les 8 boutons au-dessus des ecrans -> CC (127 appuye, 0 relache ; ou bascule)
    struct Button
    {
        int cc;
        int channel = 1;
        bool toggle = false;
        bool state = false;
    };
    std::array<Button, 8> buttons{{{112}, {113}, {114}, {115}, {116}, {117}, {118}, {119}}};
};
