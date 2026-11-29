#include "KontrolDevice.h"
#include "LiveMap.h"
#include "Lang.h"
using lang::tr;

#ifdef _WIN32
#include <windows.h>
#endif

#include <chrono>
#include <hidapi.h>
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <vector>

namespace
{
constexpr unsigned short kVendorNI = 0x17CC;

struct Model
{
    unsigned short pid;
    const char *name;
    int keys;
    int lowestNote;
};

constexpr Model kModels[] = {
    {0x1630, "Komplete Kontrol S88 MK2", 88, 21},
    {0x1620, "Komplete Kontrol S61 MK2", 61, 36},
    {0x1610, "Komplete Kontrol S49 MK2", 49, 36},
};

constexpr auto kFrameInterval = std::chrono::milliseconds(33);
constexpr auto kRetryInterval = std::chrono::milliseconds(500);
constexpr auto kReassertInterval = std::chrono::milliseconds(250);
constexpr auto kInitInterval = std::chrono::milliseconds(1000);
} // namespace

KontrolDevice::KontrolDevice()
{
    hid_init();
}

KontrolDevice::~KontrolDevice()
{
    stop();
    hid_exit();
}

void KontrolDevice::start()
{
    if (fRunning.exchange(true))
        return;
    tryOpen(); // premier essai tout de suite, pour que OnOpen sache deja si le clavier est la
    fThread = std::thread([this] { run(); });
}

void KontrolDevice::stop()
{
    if (!fRunning.exchange(false))
        return;
    fCv.notify_all();
    if (fThread.joinable())
        fThread.join();
    closeDevice();
}

void KontrolDevice::setNote(int midiNote, uint8_t color)
{
    const int idx = midiNote - fLowestNote.load();
    if (idx < 0 || idx >= fKeyCount.load())
        return;
    std::lock_guard<std::mutex> lock(fMutex);
    if (fKeys[idx] != color)
    {
        fKeys[idx] = color;
        fDirty = true;
        fCv.notify_one();
    }
}

void KontrolDevice::setRange(int lowNote, int highNote, uint8_t color)
{
    if (lowNote > highNote)
        std::swap(lowNote, highNote);
    std::lock_guard<std::mutex> lock(fMutex);
    for (int n = lowNote; n <= highNote; ++n)
    {
        const int idx = n - fLowestNote.load();
        if (idx >= 0 && idx < fKeyCount.load())
            fKeys[idx] = color;
    }
    fDirty = true;
    fCv.notify_one();
}

void KontrolDevice::clear()
{
    std::lock_guard<std::mutex> lock(fMutex);
    fKeys.fill(0);
    fDirty = true;
    fCv.notify_one();
}

void KontrolDevice::setAllNotes(const std::array<uint8_t, 128> &colorsByNote)
{
    std::lock_guard<std::mutex> lock(fMutex);
    const int low = fLowestNote.load();
    for (int i = 0; i < fKeyCount.load(); ++i)
        fKeys[i] = (low + i < 128) ? colorsByNote[low + i] : 0;
    fDirty = true;
    fCv.notify_one();
}

std::string KontrolDevice::modelName() const
{
    std::lock_guard<std::mutex> lock(fMutex);
    return fModel;
}

std::string KontrolDevice::probeReport() const
{
    std::lock_guard<std::mutex> lock(fMutex);
    return fProbeReport;
}

namespace
{
std::string narrow(const wchar_t *w)
{
    std::string out;
    if (!w)
        return tr("(aucun message)", "(no message)");
    for (; *w; ++w)
        out += (*w < 128) ? static_cast<char>(*w) : '?';
    return out;
}

std::string hex4(unsigned v)
{
    char buf[8];
    snprintf(buf, sizeof(buf), "%04X", v & 0xFFFF);
    return buf;
}
} // namespace

bool KontrolDevice::tryOpen()
{
    // On enumere TOUTES les interfaces HID Native Instruments. Sous Windows, le clavier
    // expose plusieurs collections HID : hid_open() prend la premiere venue, qui n'est pas
    // forcement celle du light guide. On essaie donc chaque chemin, la page vendeur (0xFFxx) d'abord.
    struct Candidate
    {
        std::string path;
        const Model *model;
        std::string desc;
        bool vendorPage;
    };
    std::vector<Candidate> cands;
    std::string report;

    hid_device_info *list = hid_enumerate(kVendorNI, 0);
    for (hid_device_info *d = list; d; d = d->next)
    {
        const Model *model = nullptr;
        for (const auto &m : kModels)
            if (m.pid == d->product_id)
                model = &m;
        std::string desc = "PID " + hex4(d->product_id) + " interface " + std::to_string(d->interface_number) +
                           " usage " + hex4(d->usage_page) + ":" + hex4(d->usage) + " (" +
                           narrow(d->product_string) + ")";
        if (!model)
        {
            report += tr("  ignore : ", "  ignored: ") + desc + "\n";
            continue;
        }
        cands.push_back({d->path, model, desc, d->usage_page >= 0xFF00});
    }
    hid_free_enumeration(list);

    if (cands.empty() && report.empty())
        report = tr("  aucun peripherique HID Native Instruments (VID 17CC) vu par Windows\n", "  no Native Instruments HID device (VID 17CC) seen by Windows\n");

    std::stable_sort(cands.begin(), cands.end(), [](const Candidate &a, const Candidate &b) {
        return a.vendorPage && !b.vendorPage;
    });

    bool ok = false;
    for (const auto &c : cands)
    {
        hid_device *dev = hid_open_path(c.path.c_str());
        if (!dev)
        {
            report += tr("  echec ouverture : ", "  open failed: ") + c.desc + " : " + narrow(hid_error(nullptr)) + "\n";
            continue;
        }
        const unsigned char init[] = {0xA0, 0x00, 0x00};
        if (hid_write(dev, init, sizeof(init)) < 0)
        {
            report += tr("  echec ecriture : ", "  write failed: ") + c.desc + " : " + narrow(hid_error(dev)) + "\n";
            hid_close(dev);
            continue;
        }
        report += "  OK : " + c.desc + "\n";
        fDev = dev;
        fKeyCount = c.model->keys;
        fLowestNote = c.model->lowestNote;
        {
            std::lock_guard<std::mutex> lock(fMutex);
            fModel = c.model->name;
            fDirty = true; // renvoyer l'etat courant apres (re)connexion
            fKnobRawValid = false; // nouvelle reference pour les boutons rotatifs
            fButtonsValid = false;
            fLightsDirty = fLightsUsed;
        }
        fConnected = true;
        ok = true;
        break;
    }

    std::lock_guard<std::mutex> lock(fMutex);
    fProbeReport = report;
    return ok;
}

void KontrolDevice::closeDevice()
{
    if (fDev)
    {
        std::vector<unsigned char> off(1 + fKeyCount.load(), 0);
        off[0] = 0x81;
        hid_write(fDev, off.data(), off.size());
        hid_close(fDev);
        fDev = nullptr;
    }
    fConnected = false;
}

void KontrolDevice::run()
{
    while (fRunning)
    {
        if (!fDev && !tryOpen())
        {
            std::unique_lock<std::mutex> lock(fMutex);
            fCv.wait_for(lock, kRetryInterval, [this] { return !fRunning; });
            continue;
        }

        pollLiveMap();

        std::vector<unsigned char> frame;
        {
            // Reaffirmation : meme sans changement, on renvoie l'image regulierement, pour
            // reprendre la main si Komplete Kontrol (NIHIA) a ecrit sur le light guide entre-temps.
            // Pendant l'attente, on lit les boutons rotatifs.
            waitAndRead(kReassertInterval, true);
            std::unique_lock<std::mutex> lock(fMutex);
            if (!fRunning)
                break;
            if (fPaused)
                continue; // on laisse la main a Komplete Kontrol
            frame.resize(1 + fKeyCount.load());
            frame[0] = 0x81;
            const int low = fLowestNote.load();
            for (int i = 0; i < fKeyCount.load(); ++i)
            {
                uint8_t c = fKeys[i];
                const int note = low + i;
                if (fOverlayActive && note < 128)
                {
                    const uint8_t o = fOverlay[note];
                    if (o == livemap::kForcedOff)
                        c = 0;
                    else if (o >= 4)
                        c = o;
                    else if (fOverlayReplace)
                        c = 0;
                }
                frame[1 + i] = c;
            }
            fDirty = false;
        }

        // Quand aucun hote Komplete Kontrol n'est actif, le service NI remet le clavier en
        // "mode MIDI" (touches bleues) et notre image est ignoree. On renvoie donc regulierement
        // le message d'entree en mode light guide (A0 00 00) juste avant l'image.
        const auto now = std::chrono::steady_clock::now();
        if (now - fLastInit >= kInitInterval)
        {
            const unsigned char init[] = {0xA0, 0x00, 0x00};
            hid_write(fDev, init, sizeof(init));
            fLastInit = now;
        }

        if (hid_write(fDev, frame.data(), frame.size()) < 0)
        {
            // Clavier debranche, ou interface reprise par le logiciel NI : on ferme et on retente vite.
            std::string err = narrow(hid_error(fDev));
            hid_close(fDev);
            fDev = nullptr;
            fConnected = false;
            std::lock_guard<std::mutex> lock(fMutex);
            ++fWriteErrors;
            fLastError = err;
            fDirty = true;
            continue;
        }
        writeButtonLights(true); // voyants des boutons du haut, reaffirmes avec le light guide
        waitAndRead(kFrameInterval, false); // limite le debit USB, en lisant les boutons
    }
}

void KontrolDevice::setPaused(bool paused)
{
    std::lock_guard<std::mutex> lock(fMutex);
    if (fPaused != paused)
    {
        fPaused = paused;
        fDirty = true;
        fCv.notify_one();
    }
}

std::string KontrolDevice::errorReport() const
{
    std::lock_guard<std::mutex> lock(fMutex);
    if (fWriteErrors == 0)
        return tr("aucune erreur d'ecriture", "no write errors");
    return std::to_string(fWriteErrors) + tr(" erreur(s) d'ecriture, derniere : ", " write error(s), last: ") + fLastError;
}

void KontrolDevice::setOverlay(const std::array<uint8_t, 128> &colors, bool replace, bool active)
{
    std::lock_guard<std::mutex> lock(fMutex);
    fOverlay = colors;
    fOverlayReplace = replace;
    fOverlayActive = active;
    fDirty = true;
    fCv.notify_one();
}

#ifdef _WIN32
static const livemap::Block *liveBlock(void *&mapping, const void *&view)
{
    if (!view)
    {
        HANDLE h = OpenFileMappingA(FILE_MAP_READ, FALSE, livemap::kName);
        if (!h)
            return nullptr;
        view = MapViewOfFile(h, FILE_MAP_READ, 0, 0, sizeof(livemap::Block));
        if (!view)
        {
            CloseHandle(h);
            return nullptr;
        }
        mapping = h;
    }
    return static_cast<const livemap::Block *>(view);
}
#endif

void KontrolDevice::markLiveSeen()
{
#ifdef _WIN32
    std::lock_guard<std::mutex> lock(fMutex);
    if (const auto *b = liveBlock(fLiveMapping, fLiveView))
        fLiveSeen = b->seq;
#endif
}

void KontrolDevice::pollLiveMap()
{
#ifdef _WIN32
    std::lock_guard<std::mutex> lock(fMutex);
    const auto *b = liveBlock(fLiveMapping, fLiveView);
    if (!b || b->magic != livemap::kMagic)
        return;
    const uint32_t seq = b->seq;
    if ((seq & 1u) || seq == fLiveSeen)
        return;
    std::array<uint8_t, 128> colors;
    std::copy(b->colors, b->colors + 128, colors.begin());
    const bool replace = b->replaceZones != 0;
    const bool yield = b->yieldToKK != 0;
    if (b->seq != seq)
        return; // ecriture pendant la copie : on relira au prochain tour
    fLiveSeen = seq;
    fOverlay = colors;
    fOverlayReplace = replace;
    fOverlayActive = true;
    fPaused = yield; // case "Laisser les lumieres a Komplete Kontrol" cochee/decochee en direct
    for (int k = 0; k < 8; ++k)
        fButtonOverride[k] = b->buttons[k] <= livemap::kMaxColor ? b->buttons[k] : 0;
    fLightsDirty = true;
    fDirty = true;
    ++fLiveUpdates;
#endif
}

void KontrolDevice::publishZones(const std::array<uint8_t, 128> &colorsByNote)
{
#ifdef _WIN32
    std::lock_guard<std::mutex> lock(fMutex);
    if (!fZonesView)
    {
        HANDLE h = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(livemap::ZonesBlock),
                                      livemap::kZonesName);
        if (!h)
            return;
        fZonesView = MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(livemap::ZonesBlock));
        if (!fZonesView)
        {
            CloseHandle(h);
            return;
        }
        fZonesMapping = h;
    }
    auto *b = static_cast<livemap::ZonesBlock *>(fZonesView);
    const uint32_t seq = b->seq | 1u;
    b->seq = seq;
    MemoryBarrier();
    b->magic = livemap::kZonesMagic;
    std::copy(colorsByNote.begin(), colorsByNote.end(), b->colors);
    std::copy(fIdleColor.begin(), fIdleColor.end(), b->buttonIdle);
    MemoryBarrier();
    b->seq = seq + 1u;
#else
    (void)colorsByNote;
#endif
}

void KontrolDevice::setKnobHandler(KnobHandler h)
{
    std::lock_guard<std::mutex> lock(fMutex);
    fKnobHandler = std::move(h);
}

void KontrolDevice::waitAndRead(std::chrono::milliseconds maxWait, bool stopWhenDirty)
{
    const auto deadline = std::chrono::steady_clock::now() + maxWait;
    while (fRunning && fDev)
    {
        if (stopWhenDirty)
        {
            std::lock_guard<std::mutex> lock(fMutex);
            const auto now = std::chrono::steady_clock::now();
            for (int k = 0; k < 8; ++k)
                if (fFlashing[k] && now >= fFlashUntil[k])
                    fFlashing[k] = false, fLightsDirty = true; // fin de l'eclair
            if ((fDirty || fLightsDirty) && !fPaused)
                return;
        }
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
        if (left.count() <= 0)
            return;
        readInput(static_cast<int>(std::min<long long>(left.count(), 5)));
    }
}

namespace
{
std::string hexBytes(const unsigned char *b, int n)
{
    std::string s;
    char tmp[4];
    for (int i = 0; i < n; ++i)
    {
        snprintf(tmp, sizeof(tmp), "%02X ", b[i]);
        s += tmp;
    }
    return s;
}

// Plus petit ecart entre deux lectures d'un compteur de bouton rotatif, quel que soit
// son format : 16 bits, 0..999 qui reboucle, ou 8 bits seuls.
// Octet 1 du rapport 0x01 : bit -> bouton du haut (d'apres Encdr : bouton 1 = 0x10 ... 4 = 0x80, 5 = 0x01 ... 8 = 0x08)
constexpr int kTopButtonOfBit[8] = {4, 5, 6, 7, 0, 1, 2, 3};
// Rapport 0x80 (voyants des boutons) : position des 8 boutons du haut
constexpr int kTopLedOffset = 3;
constexpr int kLedReportSize = 80;

int knobDelta(int oldV, int newV)
{
    const int d16 = static_cast<int16_t>(static_cast<uint16_t>(newV - oldV));
    int best = d16;
    auto consider = [&](int d) {
        if (std::abs(d) < std::abs(best))
            best = d;
    };
    if (oldV < 1000 && newV < 1000)
    {
        consider(d16 - 1000);
        consider(d16 + 1000);
    }
    consider(static_cast<int8_t>(static_cast<uint8_t>((newV & 0xFF) - (oldV & 0xFF))));
    return best;
}
} // namespace

void KontrolDevice::readInput(int timeoutMs)
{
    unsigned char buf[256];
    const int n = hid_read_timeout(fDev, buf, sizeof(buf), timeoutMs);
    if (n <= 0)
    {
        if (n < 0 && timeoutMs > 0)
            std::this_thread::sleep_for(std::chrono::milliseconds(timeoutMs)); // lecture impossible : ne pas boucler a vide
        return;
    }

    std::array<int, 8> deltas{};
    std::array<int, 8> pressedTop{}; // 0 = rien, 1 = appuye, 2 = relache
    bool any = false;
    KnobHandler handler;
    ButtonHandler bhandler;
    {
        std::lock_guard<std::mutex> lock(fMutex);
        ++fInputCount;
        // Rapport 0x01 (51 octets, vu sur un S88 MK2 sous Windows) : boutons, puis les 8 boutons
        // rotatifs, un compteur 16 bits 0..999 par bouton aux octets 10, 12, ... 24.
        const bool knobs = buf[0] == 0x01 && n >= 26;
        fLastInputHex[knobs ? 0 : 1] = hexBytes(buf, std::min(n, 64));
        if (!knobs)
            return;
        // Octets 1..9 : boutons (un bit chacun). Les 8 boutons du haut sont dans l'octet 1.
        for (int b = 1; b <= 9; ++b)
        {
            const uint8_t changed = fButtonsValid ? static_cast<uint8_t>(buf[b] ^ fButtonsPrev[b]) : 0;
            for (int bit = 0; bit < 8; ++bit)
                if (changed & (1 << bit))
                {
                    const bool down = (buf[b] >> bit) & 1;
                    char tmp[64];
                    snprintf(tmp, sizeof(tmp), tr("octet %d masque 0x%02X %s", "byte %d mask 0x%02X %s"), b, 1 << bit,
                             down ? tr("appuye", "pressed") : tr("relache", "released"));
                    fLastButton = tmp;
                    if (b == 1)
                        pressedTop[kTopButtonOfBit[bit]] = down ? 1 : 2;
                }
            fButtonsPrev[b] = buf[b];
        }
        fButtonsValid = true;
        for (int k = 0; k < 8; ++k)
        {
            const int v = buf[10 + 2 * k] | (buf[11 + 2 * k] << 8);
            if (fKnobRawValid && v != fKnobRaw[k])
            {
                deltas[k] = knobDelta(fKnobRaw[k], v);
                fKnobTotal[k] += deltas[k];
                any = any || deltas[k] != 0;
            }
            fKnobRaw[k] = v;
        }
        fKnobRawValid = true;
        const bool anyButton = std::any_of(pressedTop.begin(), pressedTop.end(), [](int v) { return v != 0; });
        if ((!any && !anyButton) || fPaused)
            return;
        handler = fKnobHandler;
        bhandler = fButtonHandler;
    }
    if (bhandler)
        for (int k = 0; k < 8; ++k)
            if (pressedTop[k] != 0)
                bhandler(k, pressedTop[k] == 1);
    if (handler)
        for (int k = 0; k < 8; ++k)
            if (deltas[k] != 0)
                handler(k, deltas[k]);
}

std::string KontrolDevice::inputReport() const
{
    std::lock_guard<std::mutex> lock(fMutex);
    const std::string none = tr("aucun", "none");
    std::string s = std::to_string(fInputCount) + tr(" rapport(s) HID recu(s) du clavier\n", " HID report(s) received from the keyboard\n");
    s += tr("  dernier rapport des boutons rotatifs (0x01) : ", "  last knob report (0x01): ") +
         (fLastInputHex[0].empty() ? none : fLastInputHex[0]) + "\n";
    s += tr("  dernier autre rapport : ", "  last other report: ") + (fLastInputHex[1].empty() ? none : fLastInputHex[1]) + "\n";
    s += tr("  dernier bouton : ", "  last button: ") + (fLastButton == "aucun" ? none : fLastButton) + "\n";
    s += tr("  cumul brut par bouton rotatif :", "  raw total per knob:");
    for (int k = 0; k < 8; ++k)
        s += " " + std::to_string(k + 1) + "=" + std::to_string(fKnobTotal[k]);
    return s;
}

void KontrolDevice::setButtonHandler(ButtonHandler h)
{
    std::lock_guard<std::mutex> lock(fMutex);
    fButtonHandler = std::move(h);
}

void KontrolDevice::setButtonLight(int button, bool on)
{
    if (button < 0 || button > 7)
        return;
    std::lock_guard<std::mutex> lock(fMutex);
    fLightsUsed = true;
    if (fButtonLights[button] != on)
    {
        fButtonLights[button] = on;
        fLightsDirty = true;
    }
}

void KontrolDevice::writeButtonLights(bool force)
{
    std::vector<unsigned char> frame;
    {
        std::lock_guard<std::mutex> lock(fMutex);
        if (!fDev || fPaused || !fLightsUsed || !(fLightsDirty || force))
            return;
        frame.assign(kLedReportSize, 0);
        frame[0] = 0x80;
        for (int k = 0; k < 8; ++k)
        {
            const uint8_t ov = fButtonOverride[k];
            uint8_t idle = fIdleColor[k], active = fActiveColor[k];
            if (ov == livemap::kForcedOff)
                idle = 0;
            else if (ov >= 4)
            {
                idle = ov;
                // eclair : meme teinte en nuance claire ; si le repos est deja clair, blanc (ou blanc sombre)
                const int hue = ov / 4;
                active = static_cast<uint8_t>(ov % 4 != 3 ? hue * 4 + 3 : (hue == 17 ? 17 * 4 : 17 * 4 + 3));
            }
            if (!fButtonVisible[k])
                idle = active = 0;
            frame[kTopLedOffset + k] = (fButtonLights[k] || fFlashing[k]) ? active : idle;
        }
        fLightsDirty = false;
        fLastLedFrame = hexBytes(frame.data(), 12);
    }
    if (hid_write(fDev, frame.data(), frame.size()) < 0)
    {
        std::lock_guard<std::mutex> lock(fMutex);
        fLastLedFrame += tr(" (ECHEC d'ecriture : ", " (WRITE FAILED: ") + narrow(hid_error(fDev)) + ")";
    }
}

void KontrolDevice::flashButtonLight(int button)
{
    if (button < 0 || button > 7)
        return;
    std::lock_guard<std::mutex> lock(fMutex);
    fFlashing[button] = true;
    fFlashUntil[button] = std::chrono::steady_clock::now() + std::chrono::milliseconds(150);
    fLightsDirty = true;
}

void KontrolDevice::setButtonColors(int button, uint8_t idle, uint8_t active)
{
    std::lock_guard<std::mutex> lock(fMutex);
    for (int k = 0; k < 8; ++k)
        if (button < 0 || button == k)
            fIdleColor[k] = idle, fActiveColor[k] = active;
    fLightsDirty = true;
#ifdef _WIN32
    if (fZonesView) // l'editeur du plugin montre ces couleurs hachurees
    {
        auto *b = static_cast<livemap::ZonesBlock *>(fZonesView);
        const uint32_t seq = b->seq | 1u;
        b->seq = seq;
        MemoryBarrier();
        std::copy(fIdleColor.begin(), fIdleColor.end(), b->buttonIdle);
        MemoryBarrier();
        b->seq = seq + 1u;
    }
#endif
}

void KontrolDevice::setButtonOverrides(const std::array<uint8_t, 8> &colors)
{
    std::lock_guard<std::mutex> lock(fMutex);
    fButtonOverride = colors;
    fLightsDirty = true;
}

std::string KontrolDevice::buttonLightsReport() const
{
    std::lock_guard<std::mutex> lock(fMutex);
    std::string s = tr("voyants des boutons du haut : carte =", "top button lights: map =");
    for (int k = 0; k < 8; ++k)
        s += " " + std::to_string(fButtonOverride[k]);
    s += tr(" ; repos =", "; idle =");
    for (int k = 0; k < 8; ++k)
        s += " " + std::to_string(fIdleColor[k]);
    s += tr("\n  dernier envoi : ", "\n  last sent: ") + (fLastLedFrame == "aucun" ? std::string(tr("aucun", "none")) : fLastLedFrame);
    s += tr("\n  canal direct du plugin : ", "\n  plugin live channel: ") + std::string(fLiveView ? tr("ouvert", "open") : tr("NON ouvert", "NOT open")) + ", " +
         std::to_string(fLiveUpdates) + tr(" mise(s) a jour recue(s)", " update(s) received");
#ifdef _WIN32
    if (fLiveView)
    {
        const auto *b = static_cast<const livemap::Block *>(fLiveView);
        s += tr(", boutons publies par le plugin =", ", buttons published by the plugin =");
        for (int k = 0; k < 8; ++k)
            s += " " + std::to_string(b->buttons[k]);
    }
#endif
    return s;
}

void KontrolDevice::setButtonsVisible(const std::array<bool, 8> &visible)
{
    std::lock_guard<std::mutex> lock(fMutex);
    if (fButtonVisible != visible)
    {
        fButtonVisible = visible;
        fLightsDirty = true;
    }
}
