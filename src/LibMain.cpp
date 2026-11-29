#include "LibMain.h"
#include "Palette.h"
#include "LiveMap.h"
#include "Lang.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <sstream>

using namespace gigperformer::sdk;
using lang::tr;

static std::string colorName(int idx)
{
    return lang::french() ? palette::nameFr(idx) : palette::nameEn(idx);
}

namespace
{
LibMain *gLib = nullptr; // les fonctions GPScript sont des fonctions C libres

uint8_t toColor(int c)
{
    return static_cast<uint8_t>(std::clamp(c, 0, 127));
}

// --- Fonctions injectees dans GPScript -------------------------------------
// Les arguments sont depiles dans l'ordre inverse de leur declaration.

void KK_SetKey(GPRuntimeEngine *vm)
{
    const int color = GP_VM_PopInteger(vm);
    const int note = GP_VM_PopInteger(vm);
    gLib->device.setNote(note, toColor(color));
}

void KK_SetRange(GPRuntimeEngine *vm)
{
    const int color = GP_VM_PopInteger(vm);
    const int high = GP_VM_PopInteger(vm);
    const int low = GP_VM_PopInteger(vm);
    gLib->device.setRange(low, high, toColor(color));
}

void KK_Clear(GPRuntimeEngine *)
{
    gLib->device.clear();
}

void KK_Color(GPRuntimeEngine *vm)
{
    // hue 1..16 (1 = rouge ... 11 = bleu ...), 17 = blanc ; shade 0..3 (0 = sombre, 3 = clair)
    const int shade = std::clamp(GP_VM_PopInteger(vm), 0, 3);
    const int hue = std::clamp(GP_VM_PopInteger(vm), 0, 17);
    GP_VM_PushInteger(vm, hue == 0 ? 0 : hue * 4 + shade);
}

std::string popString(GPRuntimeEngine *vm)
{
    const int len = GP_VM_TopStringLength(vm);
    std::string s(static_cast<size_t>(len) + 1, '\0');
    GP_VM_PopString(vm, s.data(), len + 1);
    s.resize(static_cast<size_t>(len));
    return s;
}

void KK_ColorByName(GPRuntimeEngine *vm)
{
    // « bleu », « bleu clair », « red dark », « vert 1 »... ; 0 (eteint) si le nom est inconnu
    const int c = palette::findColor(popString(vm));
    GP_VM_PushInteger(vm, c < 0 ? 0 : c);
}

void KK_SetKeyByName(GPRuntimeEngine *vm)
{
    const std::string name = popString(vm);
    const int note = GP_VM_PopInteger(vm);
    const int c = palette::findColor(name);
    gLib->device.setNote(note, toColor(c < 0 ? 0 : c));
}

void KK_SetRangeByName(GPRuntimeEngine *vm)
{
    const std::string name = popString(vm);
    const int high = GP_VM_PopInteger(vm);
    const int low = GP_VM_PopInteger(vm);
    const int c = palette::findColor(name);
    gLib->device.setRange(low, high, toColor(c < 0 ? 0 : c));
}

void KK_IsConnected(GPRuntimeEngine *vm)
{
    GP_VM_PushBoolean(vm, gLib->device.isConnected());
}

void KK_SetAutoClear(GPRuntimeEngine *vm)
{
    gLib->autoClearOnRackspace = GP_VM_PopBoolean(vm);
}

void KK_SetAutoZones(GPRuntimeEngine *vm)
{
    gLib->autoZones = GP_VM_PopBoolean(vm);
    if (gLib->autoZones)
        gLib->refreshZones();
}

void KK_RefreshZones(GPRuntimeEngine *)
{
    gLib->refreshZones();
}

void KK_SetZoneColor(GPRuntimeEngine *vm)
{
    const int color = GP_VM_PopInteger(vm);
    const int len = GP_VM_TopStringLength(vm);
    std::string handle(static_cast<size_t>(len) + 1, '\0');
    GP_VM_PopString(vm, handle.data(), len + 1);
    handle.resize(static_cast<size_t>(len));
    auto &ov = gLib->colorOverrides;
    ov.erase(std::remove_if(ov.begin(), ov.end(), [&](auto &p) { return p.first == handle; }), ov.end());
    ov.emplace_back(handle, toColor(color));
    gLib->refreshZones();
}

void KK_SetYield(GPRuntimeEngine *vm)
{
    gLib->device.setPaused(GP_VM_PopBoolean(vm));
}

void KK_SetKnobCC(GPRuntimeEngine *vm)
{
    // knob 1..8, cc 0..127, channel 1..16
    const int channel = std::clamp(GP_VM_PopInteger(vm), 1, 16);
    const int cc = std::clamp(GP_VM_PopInteger(vm), 0, 127);
    const int knob = GP_VM_PopInteger(vm);
    if (knob < 1 || knob > 8)
        return;
    std::lock_guard<std::mutex> lock(gLib->knobMutex);
    gLib->knobs[knob - 1].cc = cc;
    gLib->knobs[knob - 1].channel = channel;
}

void KK_SetKnobsToMidi(GPRuntimeEngine *vm)
{
    std::lock_guard<std::mutex> lock(gLib->knobMutex);
    gLib->knobsToMidi = GP_VM_PopBoolean(vm);
}

void KK_SetKnobSensitivity(GPRuntimeEngine *vm)
{
    std::lock_guard<std::mutex> lock(gLib->knobMutex);
    gLib->knobDivisor = std::clamp(GP_VM_PopInteger(vm), 1, 1000);
}

void KK_SetKnobValue(GPRuntimeEngine *vm)
{
    const int value = std::clamp(GP_VM_PopInteger(vm), 0, 127);
    const int knob = GP_VM_PopInteger(vm);
    if (knob < 1 || knob > 8)
        return;
    std::lock_guard<std::mutex> lock(gLib->knobMutex);
    gLib->knobs[knob - 1].value = value;
    gLib->knobs[knob - 1].accum = 0;
}

void KK_SetKnobMidiDevice(GPRuntimeEngine *vm)
{
    const std::string name = popString(vm);
    {
        std::lock_guard<std::mutex> lock(gLib->knobMutex);
        gLib->knobDeviceForced = name;
    }
    gLib->findKnobMidiDevice();
}

void KK_SetButtonCC(GPRuntimeEngine *vm)
{
    const int channel = std::clamp(GP_VM_PopInteger(vm), 1, 16);
    const int cc = std::clamp(GP_VM_PopInteger(vm), 0, 127);
    const int b = GP_VM_PopInteger(vm);
    if (b < 1 || b > 8)
        return;
    std::lock_guard<std::mutex> lock(gLib->knobMutex);
    gLib->buttons[b - 1].cc = cc;
    gLib->buttons[b - 1].channel = channel;
}

void KK_SetButtonToggle(GPRuntimeEngine *vm)
{
    const bool toggle = GP_VM_PopBoolean(vm);
    const int b = GP_VM_PopInteger(vm);
    if (b < 1 || b > 8)
        return;
    std::lock_guard<std::mutex> lock(gLib->knobMutex);
    gLib->buttons[b - 1].toggle = toggle;
}

void KK_SetButtonLight(GPRuntimeEngine *vm)
{
    const bool on = GP_VM_PopBoolean(vm);
    const int b = GP_VM_PopInteger(vm);
    if (b < 1 || b > 8)
        return;
    {
        std::lock_guard<std::mutex> lock(gLib->knobMutex);
        gLib->buttons[b - 1].state = on;
    }
    gLib->device.setButtonLight(b - 1, on);
}

void KK_SetButtonColor(GPRuntimeEngine *vm)
{
    // button 1..8 (0 = tous), idle = couleur au repos, active = couleur a l'appui (index de palette, 0 = eteint)
    const int active = std::clamp(GP_VM_PopInteger(vm), 0, 127);
    const int idle = std::clamp(GP_VM_PopInteger(vm), 0, 127);
    const int b = GP_VM_PopInteger(vm);
    if (b < 0 || b > 8)
        return;
    gLib->device.setButtonColors(b - 1, static_cast<uint8_t>(idle), static_cast<uint8_t>(active));
}

ExternalAPI_GPScriptFunctionDefinition kFunctions[] = {
    {"KK_SetKey", "note : integer, color : integer", "",
     "Allume une touche du light guide (color = index de palette MK2, 0 = eteint)", KK_SetKey},
    {"KK_SetRange", "lowNote : integer, highNote : integer, color : integer", "",
     "Allume une plage de touches (bornes incluses)", KK_SetRange},
    {"KK_Clear", "", "", "Eteint tout le light guide", KK_Clear},
    {"KK_Color", "hue : integer, shade : integer", "Returns integer",
     "Construit un index de palette : hue 1..16 (17 = blanc), shade 0..3", KK_Color},
    {"KK_ColorByName", "name : string", "Returns integer",
     "Couleur par son nom : \"bleu\", \"bleu clair\", \"rouge sombre\", \"green light\"... (voir la charte du README)",
     KK_ColorByName},
    {"KK_SetKeyByName", "note : integer, colorName : string", "", "Allume une touche avec une couleur nommee",
     KK_SetKeyByName},
    {"KK_SetRangeByName", "lowNote : integer, highNote : integer, colorName : string", "",
     "Allume une plage avec une couleur nommee", KK_SetRangeByName},
    {"KK_IsConnected", "", "Returns boolean", "Vrai si le clavier est detecte", KK_IsConnected},
    {"KK_SetAutoClear", "enabled : boolean", "",
     "Eteint automatiquement le light guide a chaque changement de rackspace", KK_SetAutoClear},
    {"KK_SetAutoZones", "enabled : boolean", "",
     "Active/desactive l'affichage automatique des zones des blocs MIDI In (actif par defaut)", KK_SetAutoZones},
    {"KK_RefreshZones", "", "", "Relit les blocs MIDI In et reaffiche les zones", KK_RefreshZones},
    {"KK_SetZoneColor", "blockHandle : string, color : integer", "",
     "Force la couleur de la zone d'un bloc MIDI In (par son handle)", KK_SetZoneColor},
    {"KK_SetYield", "yield : boolean", "",
     "true = laisse le light guide a Komplete Kontrol dans ce rackspace (remis a false a chaque rackspace)", KK_SetYield},
    {"KK_SetButtonCC", "buttonNumber : integer, ccNumber : integer, midiChannel : integer", "",
     "Bouton du haut 1..8 -> numero de CC et canal (par defaut CC 112..119, canal 1)", KK_SetButtonCC},
    {"KK_SetButtonToggle", "buttonNumber : integer, toggleMode : boolean", "",
     "true = chaque appui bascule entre 127 et 0 (voyant allume a 127) ; false = 127 a chaque appui, rien au relachement", KK_SetButtonToggle},
    {"KK_SetButtonLight", "buttonNumber : integer, lightOn : boolean", "",
     "Allume ou eteint le voyant d'un bouton du haut (et fixe son etat en mode bascule)", KK_SetButtonLight},
    {"KK_SetButtonColor", "buttonNumber : integer, idleColor : integer, activeColor : integer", "",
     "Couleurs d'un bouton du haut 1..8 (0 = tous) au repos et a l'appui : KK_SetButtonColor(1, KK_ColorByName(\"bleu sombre\"), KK_ColorByName(\"bleu clair\"))",
     KK_SetButtonColor},
    {"KK_SetKnobCC", "knobNumber : integer, ccNumber : integer, midiChannel : integer", "",
     "Bouton rotatif 1..8 -> numero de CC et canal MIDI 1..16 (par defaut CC 14..21, canal 1)", KK_SetKnobCC},
    {"KK_SetKnobsToMidi", "enabled : boolean", "",
     "Active/desactive l'envoi des boutons rotatifs en CC MIDI (actif par defaut)", KK_SetKnobsToMidi},
    {"KK_SetKnobSensitivity", "sensitivity : integer", "",
     "Sensibilite des boutons rotatifs : unites brutes par pas de CC (4 par defaut, plus petit = plus rapide)",
     KK_SetKnobSensitivity},
    {"KK_SetKnobValue", "knobNumber : integer, startValue : integer", "",
     "Fixe la valeur de depart (0..127) d'un bouton rotatif, sans rien envoyer", KK_SetKnobValue},
    {"KK_SetKnobMidiDevice", "midiInputName : string", "",
     "Entree MIDI de GP qui recoit les CC des boutons rotatifs (vide = detection automatique)", KK_SetKnobMidiDevice},
};

struct DescEn
{
    const char *name, *text;
};
const DescEn kDescEn[] = {
    {"KK_SetKey", "Lights one key of the light guide (color = MK2 palette index, 0 = off)"},
    {"KK_SetRange", "Lights a range of keys (inclusive)"},
    {"KK_Clear", "Turns the whole light guide off"},
    {"KK_Color", "Builds a palette index: hue 1..16 (17 = white), shade 0..3"},
    {"KK_ColorByName", "Color by name: \"blue\", \"blue light\", \"red dark\", \"bleu clair\"... (see the chart in the README)"},
    {"KK_SetKeyByName", "Lights one key with a named color"},
    {"KK_SetRangeByName", "Lights a range with a named color"},
    {"KK_IsConnected", "True when the keyboard is detected"},
    {"KK_SetAutoClear", "Turns the light guide off at every rackspace change"},
    {"KK_SetAutoZones", "Turns automatic display of MIDI In block zones on/off (on by default)"},
    {"KK_RefreshZones", "Re-reads the MIDI In blocks and redraws the zones"},
    {"KK_SetZoneColor", "Forces the zone color of a MIDI In block (by its handle)"},
    {"KK_SetYield", "true = leave the light guide to Komplete Kontrol in this rackspace (reset at every rackspace)"},
    {"KK_SetButtonCC", "Top button 1..8 -> CC number and channel (default CC 112..119, channel 1)"},
    {"KK_SetButtonToggle", "true = each press toggles between 127 and 0 (light on at 127); false = 127 on each press, nothing on release"},
    {"KK_SetButtonLight", "Turns a top button light on or off (and sets its state in toggle mode)"},
    {"KK_SetButtonColor", "Idle and pressed colors of a top button 1..8 (0 = all): KK_SetButtonColor(1, KK_ColorByName(\"blue dark\"), KK_ColorByName(\"blue light\"))"},
    {"KK_SetKnobCC", "Knob 1..8 -> CC number and MIDI channel 1..16 (default CC 14..21, channel 1)"},
    {"KK_SetKnobsToMidi", "Turns sending the knobs as MIDI CC on/off (on by default)"},
    {"KK_SetKnobSensitivity", "Knob sensitivity: raw units per CC step (4 by default, smaller = faster)"},
    {"KK_SetKnobValue", "Sets the starting value (0..127) of a knob without sending anything"},
    {"KK_SetKnobMidiDevice", "GP MIDI input that receives the knob CCs (empty = automatic)"},
};
} // namespace

GigPerformerAPI *gigperformer::sdk::CreateGPExtension(LibraryHandle handle)
{
    return new LibMain(handle);
}

LibMain::~LibMain()
{
    device.stop();
    if (gLib == this)
        gLib = nullptr;
}

std::string LibMain::GetProductDescription()
{
    return "<Library>"
           "<Product Name=\"Kontrol Lights\" Version=\"0.3.0\" BuildDate=\"" __DATE__ "\"></Product>"
           "<Description>Controls the light guide, knobs and buttons of Komplete Kontrol S-series MK2 keyboards"
           "</Description>"
           "</Library>";
}

void LibMain::Initialization()
{
    gLib = this;
    registerCallback("OnOpen");
    registerCallback("OnClose");
    registerCallback("OnRackspaceActivated");
    registerCallback("OnVariationChanged");
    registerCallback("OnSongPartChanged");
    registerCallback("OnSongChanged");
    registerCallback("OnModeChanged");
    registerCallback("OnWidgetValueChanged");
    registerCallback("OnMidiDeviceListChanged");
    loadSettings();
    device.setKnobHandler([this](int knob, int delta) { onKnob(knob, delta); });
    device.setButtonHandler([this](int button, bool pressed) { onButton(button, pressed); });
    device.start();
}

void LibMain::findKnobMidiDevice()
{
    std::vector<std::string> names;
    for (int i = 0; i < getMidiInDeviceCount(); ++i)
        names.push_back(getMidiInDeviceName(i));
    std::lock_guard<std::mutex> lock(knobMutex);
    if (!knobDeviceForced.empty())
    {
        knobDevice = knobDeviceForced;
        return;
    }
    // L'entree MIDI du clavier lui-meme, pas le port DAW ni la prise MIDI externe (EXT).
    std::string best;
    int bestScore = 0;
    for (const auto &n : names)
    {
        const std::string f = palette::fold(n);
        if (f.find("kontrol") == std::string::npos)
            continue;
        int score = 1;
        if (palette::detail::findWord(f, "daw") != std::string::npos ||
            palette::detail::findWord(f, "ext") != std::string::npos)
            score = 0;
        else if (f.find("komplete kontrol") != std::string::npos)
            score = 2;
        if (palette::detail::findWord(f, "mk2") != std::string::npos || palette::detail::findWord(f, "s88") != std::string::npos ||
            palette::detail::findWord(f, "s61") != std::string::npos || palette::detail::findWord(f, "s49") != std::string::npos)
            score += score > 0 ? 1 : 0;
        if (score > bestScore)
            best = n, bestScore = score;
    }
    knobDevice = best;
}

void LibMain::OnMidiDeviceListChanged(std::vector<std::string> &, std::vector<std::string> &)
{
    findKnobMidiDevice();
}

void LibMain::onButton(int button, bool pressed)
{
    if (setlistMode && button >= 0 && button < 8)
    {
        // Voyants selon les song parts : l'appui envoie toujours son CC (le Rig Manager choisit
        // la song part) ; le voyant, lui, suit OnSongPartChanged.
        if (!pressed)
            return;
        uint8_t m[3];
        std::string d;
        {
            std::lock_guard<std::mutex> lock(knobMutex);
            if (!knobsToMidi || knobDevice.empty())
                return;
            m[0] = static_cast<uint8_t>(0xB0 | (buttons[button].channel - 1));
            m[1] = static_cast<uint8_t>(buttons[button].cc);
            m[2] = 127;
            d = knobDevice;
        }
        device.flashButtonLight(button);
        injectMidiMessageToMidiInputDevice(d, m, 3);
        return;
    }
    uint8_t msg[3];
    std::string dev;
    bool light;
    bool flash = false;
    {
        std::lock_guard<std::mutex> lock(knobMutex);
        if (!knobsToMidi || knobDevice.empty() || button < 0 || button > 7)
            return;
        Button &b = buttons[button];
        int value;
        if (b.toggle)
        {
            if (!pressed)
                return;
            b.state = !b.state;
            value = b.state ? 127 : 0;
            light = b.state;
        }
        else
        {
            // Une seule valeur par appui, rien au relachement ; le voyant fait un bref eclair.
            if (!pressed)
                return;
            value = 127;
            light = false;
            flash = true;
        }
        msg[0] = static_cast<uint8_t>(0xB0 | (b.channel - 1));
        msg[1] = static_cast<uint8_t>(b.cc);
        msg[2] = static_cast<uint8_t>(value);
        dev = knobDevice;
    }
    if (flash)
        device.flashButtonLight(button);
    else
        device.setButtonLight(button, light);
    injectMidiMessageToMidiInputDevice(dev, msg, 3);
}

void LibMain::onKnob(int knob, int delta)
{
    uint8_t msg[3];
    std::string dev;
    {
        std::lock_guard<std::mutex> lock(knobMutex);
        if (!knobsToMidi || knobDevice.empty() || knob < 0 || knob > 7)
            return;
        Knob &k = knobs[knob];
        k.accum += delta;
        const int steps = k.accum / knobDivisor;
        if (steps == 0)
            return;
        k.accum -= steps * knobDivisor;
        const int v = std::clamp(k.value + steps, 0, 127);
        if (v == k.value)
            return;
        k.value = v;
        msg[0] = static_cast<uint8_t>(0xB0 | (k.channel - 1));
        msg[1] = static_cast<uint8_t>(k.cc);
        msg[2] = static_cast<uint8_t>(v);
        dev = knobDevice;
    }
    injectMidiMessageToMidiInputDevice(dev, msg, 3);
}

int LibMain::RequestGPScriptFunctionSignatureList(GPScript_AllowedLocations, ExternalAPI_GPScriptFunctionDefinition **list)
{
    if (!lang::french())
        for (auto &f : kFunctions)
            for (const auto &e : kDescEn)
                if (std::strcmp(e.name, f.functionName) == 0)
                    f.description = e.text;
    *list = kFunctions;
    return static_cast<int>(sizeof(kFunctions) / sizeof(kFunctions[0]));
}

void LibMain::OnOpen()
{
    findKnobMidiDevice();
    updateSongButtons();
    listenToWidgets();
    consoleLog(device.isConnected()
                   ? std::string(tr("Kontrol Lights : ", "Kontrol Lights: ")) + device.modelName() + tr(" connecte", " connected")
                   : std::string(tr("Kontrol Lights : clavier MK2 non trouve. Nouvel essai toutes les 2 s ; "
                                    "menu Extensions > diagnostic pour le detail.",
                                    "Kontrol Lights: MK2 keyboard not found. Retrying every 2 s; "
                                    "Extensions menu > diagnostics for details.")));
}

void LibMain::OnClose()
{
    device.stop();
}

void LibMain::OnRackspaceActivated()
{
    listenToWidgets();
    device.setPaused(false); // KK_SetYield ne vaut que pour le rackspace qui l'appelle
    pausedByMap = false;
    colorOverrides.clear(); // les couleurs forcees sont propres a chaque rackspace
    if (autoZones)
        refreshZones();
    else if (autoClearOnRackspace)
        device.clear();
}

void LibMain::OnVariationChanged(int, int)
{
    if (autoZones)
        refreshZones();
}

void LibMain::OnSongChanged(int, int)
{
    updateSongButtons();
}

void LibMain::listenToWidgets()
{
    for (const auto &w : listenedWidgets)
        listenForWidget(w, false);
    listenedWidgets.clear();
    std::vector<std::string> local, global;
    getWidgetList(local, false);
    getWidgetList(global, true);
    for (auto *list : {&local, &global})
        for (const auto &w : *list)
            if (listenForWidget(w, true))
                listenedWidgets.push_back(w);
}

void LibMain::OnWidgetValueChanged(const std::string &, double)
{
    if (autoZones)
        refreshZones();
}

void LibMain::OnModeChanged(int)
{
    updateSongButtons();
}

void LibMain::updateSongButtons()
{
    std::array<bool, 8> visible;
    visible.fill(true);
    const bool setlist = songPartButtons && inSetlistMode();
    int count = 0, current = -1;
    if (setlist)
    {
        const int song = getCurrentSongIndex();
        count = song >= 0 ? getSongpartCount(song) : 0;
        current = getCurrentSongpartIndex();
        for (int k = 0; k < 8; ++k)
            visible[k] = k < count;
    }
    const bool wasSetlist = setlistMode.exchange(setlist);
    songPartCount = count;
    if (wasSetlist && !setlist) // retour aux CC : voyants au repos
    {
        {
            std::lock_guard<std::mutex> lock(knobMutex);
            for (auto &b : buttons)
                b.state = false;
        }
        for (int k = 0; k < 8; ++k)
            device.setButtonLight(k, false);
    }
    device.setButtonsVisible(visible);
    {
        std::lock_guard<std::mutex> lock(knobMutex);
        for (int k = 0; k < 8; ++k)
            if (setlist)
                buttons[k].state = (k == current);
    }
    if (setlist)
        for (int k = 0; k < 8; ++k)
            device.setButtonLight(k, k == current);
}

void LibMain::OnSongPartChanged(int, int)
{
    updateSongButtons();
    if (autoZones)
        refreshZones();
}

namespace
{
std::string lower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool has(const std::string &s, const char *w)
{
    return s.find(w) != std::string::npos;
}

// Teintes attribuees automatiquement, dans l'ordre des blocs (16 teintes, les plus distinctes d'abord)
const int kAutoHues[] = {11, 7, 2, 13, 5, 1, 9, 16, 4, 8, 12, 15, 6, 10, 3, 14};
} // namespace

std::vector<Zone> LibMain::scanZones(bool logDetails)
{
    std::vector<std::string> handles;
    getPluginList(handles, false);

    struct Candidate
    {
        Zone zone;
        bool preferred; // bloc du Komplete Kontrol ou OMNI
    };
    std::vector<Candidate> found;

    for (const auto &h : handles)
    {
        const std::string name = getPluginName(h, false);
        const std::string lname = lower(name);
        if (!has(lname, "midi in"))
            continue;

        Zone z;
        z.handle = h;
        z.caption = getPluginCaption(h, false);
        int lowIdx = -1, highIdx = -1;
        const int count = getPluginParameterCount(h, false);
        for (int i = 0; i < count; ++i)
        {
            const std::string pn = lower(getPluginParameterName(h, i, false));
            const bool isKey = has(pn, "note") || has(pn, "key");
            if (logDetails && isKey && (has(pn, "min") || has(pn, "low") || has(pn, "max") || has(pn, "high")) &&
                !has(pn, "velocity"))
                consoleLog("  [" + h + "] " + getPluginParameterName(h, i, false) + " = " +
                           getPluginParameterText(h, i, false));
            if (isKey && !has(pn, "velocity") && lowIdx < 0 && (has(pn, "min") || has(pn, "low")))
                lowIdx = i;
            if (isKey && !has(pn, "velocity") && highIdx < 0 && (has(pn, "max") || has(pn, "high")))
                highIdx = i;
        }
        auto readNote = [&](int idx, int fallback) {
            if (idx < 0)
                return fallback;
            int n = zones::parseNote(getPluginParameterText(h, idx, false));
            if (n < 0)
                n = static_cast<int>(std::lround(getPluginParameter(h, idx, false) * 127.0));
            return std::clamp(n, 0, 127);
        };
        z.low = readNote(lowIdx, 0);
        z.high = readNote(highIdx, 127);
        if (z.low > z.high)
            std::swap(z.low, z.high);

        if (logDetails)
            consoleLog(std::string(tr("Kontrol Lights : bloc '", "Kontrol Lights: block '")) + z.caption + "' (" + name + ") zone " + std::to_string(z.low) + "-" +
                       std::to_string(z.high) +
                       (lowIdx < 0 || highIdx < 0 ? tr("  [parametres de plage non trouves]", "  [range parameters not found]") : ""));

        found.push_back({z, has(lname, "kontrol") || has(lname, "omni")});
    }

    // Si des blocs du Komplete Kontrol (ou OMNI) existent, on ignore les autres controleurs.
    const bool anyPreferred = std::any_of(found.begin(), found.end(), [](auto &c) { return c.preferred; });
    std::vector<Zone> out;
    int autoIndex = 0;
    for (auto &c : found)
    {
        if (anyPreferred && !c.preferred)
            continue;
        Zone z = c.zone;
        auto ov = std::find_if(colorOverrides.begin(), colorOverrides.end(), [&](auto &p) { return p.first == z.handle; });
        const int namedColor = zones::colorFromText(z.caption);
        if (ov != colorOverrides.end())
            z.color = ov->second;
        else if (namedColor > 0)
            z.color = static_cast<uint8_t>(namedColor);
        else
            z.color = zones::paletteColor(kAutoHues[autoIndex++ % 16], zoneShade);
        out.push_back(z);
    }
    return out;
}

namespace
{
// Le nom (handle + caption) d'un plugin Kontrol Lights Map vise-t-il cette variation ?
// Oui s'il contient le nom de la variation (mot entier, sans tenir compte des majuscules ni
// des accents) ou "V<numero>" (V1 = premiere variation).
bool mapTargetsVariation(const std::string &label, const std::string &variationName, int variationIndex)
{
    const std::string l = palette::fold(label);
    const std::string vn = palette::fold(variationName);
    if (!vn.empty() && palette::detail::findWord(l, vn) != std::string::npos)
        return true;
    return palette::detail::findWord(l, "v" + std::to_string(variationIndex + 1)) != std::string::npos;
}
} // namespace

bool LibMain::readNoteMap(std::array<uint8_t, 128> &colors, bool &replace, bool &yield, bool logDetails)
{
    std::vector<std::string> handles;
    getPluginList(handles, false);

    // Variations du rackspace courant
    const int rack = getCurrentRackspaceIndex();
    const int current = getCurrentVariationIndex();
    std::vector<std::string> variations;
    const int count = rack >= 0 ? getVariationCount(rack) : 0;
    for (int i = 0; i < count; ++i)
        variations.push_back(getVariationName(rack, i));

    // Choix de la carte : celle qui vise la variation courante, sinon une carte qui ne vise
    // aucune variation (carte par defaut du rackspace).
    std::string chosen, fallback;
    for (const auto &h : handles)
    {
        if (!has(lower(getPluginName(h, false)), "kontrol lights map"))
            continue;
        const std::string label = h + " " + getPluginCaption(h, false);
        bool targetsAny = false, targetsCurrent = false;
        for (int i = 0; i < count; ++i)
            if (mapTargetsVariation(label, variations.at(static_cast<size_t>(i)), i))
            {
                targetsAny = true;
                if (i == current)
                    targetsCurrent = true;
            }
        if (logDetails)
            consoleLog(std::string(tr("Kontrol Lights : carte [", "Kontrol Lights: map [")) + h + "] " +
                       (targetsCurrent ? tr("pour cette variation", "for this variation")
                                       : targetsAny ? tr("pour une autre variation", "for another variation")
                                                    : tr("par defaut (toutes variations)", "default (all variations)")));
        if (targetsCurrent && chosen.empty())
            chosen = h;
        if (!targetsAny && fallback.empty())
            fallback = h;
    }
    const std::string h = chosen.empty() ? fallback : chosen;
    mapButtons.fill(0);
    if (h.empty())
    {
        if (logDetails)
            consoleLog(tr("Kontrol Lights : aucune carte Kontrol Lights Map applicable (handle manquant ?)",
                          "Kontrol Lights: no applicable Kontrol Lights Map (missing handle?)"));
        return false;
    }
    std::string buttonsLog;
    for (int b = 0; b < 8; ++b)
    {
        const int idx = livemap::kFirstButtonParam + b;
        int v = zones::parseNote(getPluginParameterText(h, idx, false));
        if (v < 0 || v > 71)
            v = static_cast<int>(std::lround(getPluginParameter(h, idx, false) * 71.0));
        mapButtons[b] = static_cast<uint8_t>(std::clamp(v, 0, 71));
        if (mapButtons[b] != 0)
            buttonsLog += " " + std::to_string(b + 1) + "=" + (mapButtons[b] == 1 ? colorName(0) : colorName(mapButtons[b]));
    }
    if (logDetails && !buttonsLog.empty())
        consoleLog(tr("Kontrol Lights : boutons du haut dans la carte :", "Kontrol Lights: top buttons in the map:") + buttonsLog);

    int painted = 0;
    for (int n = 0; n < 128; ++n)
    {
        int v = zones::parseNote(getPluginParameterText(h, n, false)); // texte = nombre entier
        if (v < 0 || v > 71)
            v = static_cast<int>(std::lround(getPluginParameter(h, n, false) * 71.0));
        colors[n] = static_cast<uint8_t>(std::clamp(v, 0, 71));
        if (colors[n] != 0)
            ++painted;
    }
    replace = getPluginParameter(h, 128, false) > 0.5;
    yield = getPluginParameter(h, 129, false) > 0.5;
    if (logDetails)
    {
        const std::string vname = current >= 0 && current < count ? variations.at(static_cast<size_t>(current)) : "?";
        consoleLog(std::string(tr("Kontrol Lights : variation \"", "Kontrol Lights: variation \"")) + vname +
                   tr("\" -> carte [", "\" -> map [") + h + "] : " + std::to_string(painted) +
                   tr(" note(s) reglee(s)", " note(s) set") +
                   (replace ? tr(", remplace les zones", ", replaces the zones") : tr(", par-dessus les zones", ", over the zones")) +
                   (yield ? tr(", lumieres laissees a Komplete Kontrol", ", lights left to Komplete Kontrol") : ""));
    }
    return true;
}

void LibMain::refreshZones()
{
    const auto image = zones::render(scanZones(false), layersInWhite);
    device.setAllNotes(image);
    device.publishZones(image);
    std::array<uint8_t, 128> map{};
    bool replace = false, yield = false;
    const bool found = readNoteMap(map, replace, yield, false);
    device.setOverlay(map, replace, found);
    device.setButtonOverrides(mapButtons);
    // Case "Laisser les lumieres a Komplete Kontrol" de la carte choisie pour cette variation.
    // On ne leve que la pause posee par une carte, pas celle d'un KK_SetYield du script.
    if (found && yield)
    {
        device.setPaused(true);
        pausedByMap = true;
    }
    else if (pausedByMap)
    {
        device.setPaused(false);
        pausedByMap = false;
    }
    device.markLiveSeen();
}

int LibMain::GetMenuCount()
{
    return 10;
}

std::string LibMain::GetMenuName(int index)
{
    switch (index)
    {
    case 0: return tr("Kontrol Lights : test arc-en-ciel", "Kontrol Lights: rainbow test");
    case 1: return tr("Kontrol Lights : tout eteindre", "Kontrol Lights: all lights off");
    case 2: return tr("Kontrol Lights : reafficher les zones", "Kontrol Lights: redraw zones");
    case 4: return tr("Kontrol Lights : couleur des boutons du haut, suivante", "Kontrol Lights: top button color, next");
    case 5: return tr("Kontrol Lights : couleur des boutons du haut, precedente", "Kontrol Lights: top button color, previous");
    case 6: return tr("Kontrol Lights : voyants des boutons au repos plus forts", "Kontrol Lights: idle button lights brighter");
    case 7: return tr("Kontrol Lights : voyants des boutons au repos plus faibles", "Kontrol Lights: idle button lights dimmer");
    case 8: return tr("Kontrol Lights : boutons du haut, alterner appui simple / bascule", "Kontrol Lights: top buttons, switch single press / toggle");
    case 9: return tr("Kontrol Lights : voyants des boutons selon les song parts, oui / non", "Kontrol Lights: button lights follow song parts, on / off");
    default: return tr("Kontrol Lights : diagnostic des blocs MIDI In (console)", "Kontrol Lights: diagnostics (Script Logger)");
    }
}

void LibMain::InvokeMenu(int index)
{
    if (index == 0)
    {
        const int low = device.lowestNote();
        for (int i = 0; i < device.keyCount(); ++i)
            device.setNote(low + i, static_cast<uint8_t>(((i % 16) + 1) * 4 + 2));
    }
    else if (index == 1)
    {
        device.clear();
    }
    else if (index == 2)
    {
        refreshZones();
    }
    else if (index >= 4)
    {
        adjustSetting(index);
    }
    else
    {
        consoleLog(std::string(tr("Kontrol Lights : clavier ", "Kontrol Lights: keyboard ")) +
                   (device.isConnected() ? tr("connecte (", "connected (") + device.modelName() + ")" : tr("NON connecte", "NOT connected")));
        consoleLog(tr("Kontrol Lights : interfaces HID vues a la derniere recherche :\n", "Kontrol Lights: HID interfaces seen at last search:\n") + device.probeReport());
        consoleLog(std::string(tr("Kontrol Lights : ", "Kontrol Lights: ")) + device.errorReport());
        consoleLog(std::string(tr("Kontrol Lights : ", "Kontrol Lights: ")) + device.inputReport());
        consoleLog(std::string(tr("Kontrol Lights : ", "Kontrol Lights: ")) + device.buttonLightsReport());
        {
            std::lock_guard<std::mutex> lock(knobMutex);
            std::string m = tr("Kontrol Lights : boutons rotatifs -> ", "Kontrol Lights: knobs -> ");
            if (!knobsToMidi)
                m += tr("desactives (KK_SetKnobsToMidi)", "disabled (KK_SetKnobsToMidi)");
            else if (knobDevice.empty())
                m += tr("AUCUNE entree MIDI Komplete Kontrol trouvee (KK_SetKnobMidiDevice)", "NO Komplete Kontrol MIDI input found (KK_SetKnobMidiDevice)");
            else
            {
                m += "\"" + knobDevice + "\" :";
                for (int i = 0; i < 8; ++i)
                    m += " " + std::to_string(i + 1) + "=CC" + std::to_string(knobs[i].cc) + "/c" +
                         std::to_string(knobs[i].channel) + "(" + std::to_string(knobs[i].value) + ")";
            }
            m += tr("\nKontrol Lights : boutons du haut :", "\nKontrol Lights: top buttons:");
            if (setlistMode)
                m += tr(" voyants selon les song parts (", " lights follow song parts (") + std::to_string(songPartCount.load()) +
                     tr(" dans cette chanson) ;", " in this song);");
            for (int i = 0; i < 8; ++i)
                m += " " + std::to_string(i + 1) + "=CC" + std::to_string(buttons[i].cc) + "/c" +
                     std::to_string(buttons[i].channel) + (buttons[i].toggle ? tr("(bascule)", "(toggle)") : "");
            consoleLog(m);
        }
        {
            std::string ins;
            for (int i = 0; i < getMidiInDeviceCount(); ++i)
                ins += "  " + getMidiInDeviceName(i) + "\n";
            consoleLog(tr("Kontrol Lights : entrees MIDI vues par Gig Performer :\n", "Kontrol Lights: MIDI inputs seen by Gig Performer:\n") + ins);
        }
        consoleLog(tr("Kontrol Lights : diagnostic du rackspace courant", "Kontrol Lights: current rackspace diagnostics"));
        {
            std::vector<std::string> all;
            getPluginList(all, false);
            std::string names;
            for (const auto &h : all)
                names += "  [" + h + "] " + getPluginName(h, false) + "\n";
            consoleLog(tr("Kontrol Lights : blocs avec handle dans ce rackspace :\n", "Kontrol Lights: blocks with a handle in this rackspace:\n") +
                       (names.empty() ? std::string(tr("  (aucun : donner un handle aux blocs MIDI In)\n", "  (none: give the MIDI In blocks a handle)\n")) : names));
        }
        const auto zs = scanZones(true);
        consoleLog(std::string(tr("Kontrol Lights : ", "Kontrol Lights: ")) + std::to_string(zs.size()) + tr(" zone(s) affichee(s)", " zone(s) shown"));
        const auto image = zones::render(zs, layersInWhite);
        device.setAllNotes(image);
        device.publishZones(image);
        std::array<uint8_t, 128> map{};
        bool replace = false, yield = false;
        const bool found = readNoteMap(map, replace, yield, true);
        device.setOverlay(map, replace, found);
    device.setButtonOverrides(mapButtons);
        if (found && yield)
            device.setPaused(true);
        device.markLiveSeen();
    }
}

namespace
{

std::string settingsPath()
{
#ifdef _WIN32
    const char *base = std::getenv("APPDATA");
    if (base && *base)
        return std::string(base) + "\\KontrolLights.ini";
#endif
    const char *home = std::getenv("HOME");
    return std::string(home ? home : ".") + "/.KontrolLights.ini";
}

template <size_t N> int stepIndex(const int (&steps)[N], int value)
{
    int best = 0;
    for (int i = 0; i < static_cast<int>(N); ++i)
        if (std::abs(steps[i] - value) < std::abs(steps[best] - value))
            best = i;
    return best;
}
} // namespace

void LibMain::loadSettings()
{
    std::ifstream in(settingsPath());
    std::string line;
    while (std::getline(in, line))
    {
        const auto eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = line.substr(0, eq);
        const int v = std::atoi(line.c_str() + eq + 1);
        if (key == "buttonHue")
            buttonHue = std::clamp(v, 1, 17);
        else if (key == "buttonIdle")
            buttonIdle = std::clamp(v, 0, 4);
        else if (key == "songPartButtons")
            songPartButtons = v != 0;
        else if (key == "buttonToggle")
            buttonToggleAll = v != 0;
    }
    for (auto &b : buttons)
        b.toggle = buttonToggleAll;
    applyButtonColors();
}

void LibMain::applyButtonColors()
{
    const uint8_t idle = buttonIdle == 0 ? 0 : static_cast<uint8_t>(palette::colorIndex(buttonHue, buttonIdle - 1));
    device.setButtonColors(-1, idle, static_cast<uint8_t>(palette::colorIndex(buttonHue, 3)));
}

void LibMain::saveSettings()
{
    std::ofstream out(settingsPath());
    out << "buttonHue=" << buttonHue << "\nbuttonIdle=" << buttonIdle << "\nbuttonToggle=" << (buttonToggleAll ? 1 : 0) << "\nsongPartButtons=" << (songPartButtons ? 1 : 0) << "\n";
}

void LibMain::adjustSetting(int index)
{
    std::string msg;
    {
        std::lock_guard<std::mutex> lock(knobMutex);
        if (index == 4 || index == 5)
        {
            buttonHue = (buttonHue - 1 + (index == 4 ? 1 : 16)) % 17 + 1;
            msg = tr("couleur des boutons du haut : ", "top button color: ") + colorName(palette::colorIndex(buttonHue, 2));
        }
        else if (index == 6 || index == 7)
        {
            buttonIdle = std::clamp(buttonIdle + (index == 6 ? 1 : -1), 0, 4);
            static const char *kIdleFr[] = {"eteints", "sombre", "moyen", "vif", "clair"};
            static const char *kIdleEn[] = {"off", "dark", "medium", "bright", "light"};
            msg = std::string(tr("voyants au repos : ", "idle lights: ")) + (lang::french() ? kIdleFr : kIdleEn)[buttonIdle];
        }
        else if (index == 9)
        {
            songPartButtons = !songPartButtons;
            msg = songPartButtons ? tr("voyants des boutons selon les song parts (en mode setlist)", "button lights follow song parts (in setlist mode)")
                                  : tr("voyants des boutons independants des song parts", "button lights independent of song parts");
        }
        else if (index == 8)
        {
            buttonToggleAll = !buttonToggleAll;
            for (auto &b : buttons)
                b.toggle = buttonToggleAll, b.state = false;
            msg = buttonToggleAll ? tr("boutons du haut en mode bascule (127 puis 0)", "top buttons in toggle mode (127 then 0)")
                                  : tr("boutons du haut en appui simple (127 a chaque appui)", "top buttons in single press mode (127 on each press)");
        }
    }
    if (index == 8 || index == 9)
        for (int k = 0; k < 8; ++k)
            device.setButtonLight(k, false);
    if (index == 9)
        updateSongButtons();
    applyButtonColors();
    saveSettings();
    consoleLog(std::string(tr("Kontrol Lights : ", "Kontrol Lights: ")) + msg + tr(" (enregistre)", " (saved)"));
}
