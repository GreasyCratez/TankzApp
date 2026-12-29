// sound.h - every MIDI input and the sound output, straight from the kernel (ALSA), without libasound.
// The panel is read, and the lights under the pads are set (Akai's published messages). No mixer setting is changed.
// SPDX-License-Identifier: MIT
#pragma once
#include "audio.h"
#include "panel.h"
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <memory>
#include <pthread.h>
#include <sched.h>
#include <sound/asound.h>
#include <thread>

namespace tz {

inline double now() { timespec t{}; ::clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
inline void urgent(int p) { sched_param s{}; s.sched_priority = p; ::pthread_setschedparam(::pthread_self(), SCHED_FIFO, &s); }       // no harm if refused
inline std::string card(const char* what, int c) { return "/dev/snd/" + std::string(what) + "C" + std::to_string(c); }
template <size_t N> std::string words(const unsigned char (&s)[N]) { return std::string(reinterpret_cast<const char*>(s), ::strnlen(reinterpret_cast<const char*>(s), N)); }

struct Msg { double t; int port; uint8_t st, a, b; };
template <class T, unsigned N> struct Ring                   // one writer, one reader
{
    std::array<T, N> v{}; std::atomic<unsigned> in{0}, out{0};
    bool put(const T& x) { const unsigned i = in.load(std::memory_order_relaxed); if (i - out.load(std::memory_order_acquire) >= N) return false; v[i % N] = x; in.store(i + 1, std::memory_order_release); return true; }
    bool get(T& x) { const unsigned o = out.load(std::memory_order_relaxed); if (o == in.load(std::memory_order_acquire)) return false; x = v[o % N]; out.store(o + 1, std::memory_order_release); return true; }
};

struct Parser                                                // bytes to messages; SysEx and clock are counted, not passed on
{
    uint8_t st = 0, d[2] = {}; int n = 0; bool sysex = false; std::atomic<int> sys{0};
    template <class F> void feed(uint8_t b, F out)
    {
        if (b >= 0xf8) return;
        if (b == 0xf0) { sysex = true; st = 0; sys.fetch_add(1); return; }
        if (b & 0x80) { sysex = false; st = b < 0xf0 ? b : 0; n = 0; return; }
        if (sysex || !st) return;
        d[n++] = b;
        const int need = (st & 0xe0) == 0xc0 ? 1 : 2;
        if (n == need) { out(st, d[0], need == 2 ? d[1] : uint8_t(0)); n = 0; }
    }
};

struct Port { int card = 0, dev = 0, sub = 0; std::string name; bool panel = false; Fd fd; std::string trouble; Parser parse; };

class Keys
{
public:
    std::vector<std::unique_ptr<Port>> ports;
    Ring<Msg, 1024> toScreen;
    std::atomic<int> lost{0};

    void find()                                              // only asks
    {
        ports.clear();
        for (int c = 0; c < 32; ++c)
        {
            Fd k;
            if (!k.open(card("control", c), O_RDONLY)) continue;
            snd_ctl_card_info ci{};
            ctl(k.n, SNDRV_CTL_IOCTL_CARD_INFO, &ci);
            for (int dev = -1; !ctl(k.n, SNDRV_CTL_IOCTL_RAWMIDI_NEXT_DEVICE, &dev) && dev >= 0;)
                for (unsigned sub = 0, count = 1; sub < count && sub < 16; ++sub)
                {
                    snd_rawmidi_info i{};
                    i.device = (unsigned)dev; i.subdevice = sub; i.stream = SNDRV_RAWMIDI_STREAM_INPUT;
                    if (ctl(k.n, SNDRV_CTL_IOCTL_RAWMIDI_INFO, &i)) break;
                    count = i.subdevices_count;
                    auto p = std::make_unique<Port>();
                    p->card = c; p->dev = dev; p->sub = (int)sub;
                    p->name = words(i.subname); if (p->name.empty()) p->name = words(i.name);
                    p->panel = p->name.find("Public") != std::string::npos || p->name.find("Private") != std::string::npos;
                    std::printf("MIDI input %d,%d,%u: %s / %s\n", c, dev, sub, words(ci.name).c_str(), p->name.c_str());
                    ports.push_back(std::move(p));
                }
        }
    }
    void open()
    {
        const double end = now() + 5;                        // the MPC software takes a moment to let go
        for (auto& p : ports)
            for (;;)
            {
                Fd k;
                if (k.open(card("control", p->card), O_RDWR)) ctl(k.n, SNDRV_CTL_IOCTL_RAWMIDI_PREFER_SUBDEVICE, &p->sub);
                if (p->fd.open(card("midi", p->card) + "D" + std::to_string(p->dev), O_RDONLY | O_NONBLOCK))
                {
                    snd_rawmidi_info i{};                    // did we get the one we asked for?
                    i.stream = SNDRV_RAWMIDI_STREAM_INPUT;
                    if (!ctl(p->fd.n, SNDRV_RAWMIDI_IOCTL_INFO, &i) && (int)i.subdevice == p->sub) { p->trouble.clear(); break; }
                    p->fd.close(); errno = EBUSY;
                }
                p->trouble = std::strerror(errno);
                if ((errno != EBUSY && errno != EAGAIN) || now() > end) break;
                ::usleep(50000);
            }
        for (auto& p : ports) std::printf("  %s: %s\n", p->name.c_str(), p->fd.n >= 0 ? "listening" : p->trouble.c_str());
    }
    int listening() const { int n = 0; for (auto& p : ports) n += p->trouble.empty() && p->fd.n >= 0; return n; }
    void start() { run_ = std::thread([this] { loop(); }); }
    void stop() { stop_.store(true); if (run_.joinable()) run_.join(); }
    ~Keys() { stop(); }

private:
    void loop()
    {
        urgent(50);
        std::vector<pollfd> f; std::vector<int> which;
        for (size_t i = 0; i < ports.size(); ++i) if (ports[i]->fd.n >= 0) { f.push_back({ ports[i]->fd.n, POLLIN, 0 }); which.push_back((int)i); }
        while (!stop_.load())
        {
            if (f.empty()) { ::usleep(50000); continue; }
            if (::poll(f.data(), f.size(), 50) <= 0) continue;
            for (size_t i = 0; i < f.size(); ++i)
            {
                if (f[i].revents & POLLIN)
                {
                    uint8_t b[256];
                    const ssize_t n = ::read(f[i].fd, b, sizeof b);
                    const double t = now();
                    for (ssize_t k = 0; k < n; ++k) ports[(size_t)which[i]]->parse.feed(b[k], [&](uint8_t st, uint8_t a, uint8_t c) {
                        const Msg m{ t, which[i], st, a, c };
                        if (!toScreen.put(m)) lost.fetch_add(1);
                    });
                    if (n > 0) continue;
                }
                if (f[i].revents & (POLLERR | POLLHUP | POLLNVAL)) f[i].fd = -1;        // unplugged
            }
        }
    }
    std::thread run_; std::atomic<bool> stop_{false};
};

// The lights under the pads: F0 47 7F <model> 65 00 04 <light> R G B F7, colours 0..127. The model is the panel's USB product number.
class Lights
{
public:
    std::array<std::atomic<uint32_t>, 16> want{};
    void start(const Keys& k)
    {
        for (auto& p : k.ports)
        {
            if (p->name.find("Public") == std::string::npos) continue;
            Fd id; char b[32] = {};
            if (!id.open("/proc/asound/card" + std::to_string(p->card) + "/usbid", O_RDONLY) || ::read(id.n, b, 31) < 9 || std::strncmp(b, "09e8:", 5)) continue;
            model_ = (int)std::strtol(b + 5, nullptr, 16); if (model_ < 0 || model_ > 127) continue;
            Fd c; int sub = p->sub; if (c.open(card("control", p->card), O_RDWR)) ctl(c.n, SNDRV_CTL_IOCTL_RAWMIDI_PREFER_SUBDEVICE, &sub);
            if (!fd_.open(card("midi", p->card) + "D" + std::to_string(p->dev), O_WRONLY | O_NONBLOCK)) { std::printf("Pad lights: %s\n", std::strerror(errno)); continue; }
            std::printf("Pad lights: %s, model %02x\n", p->name.c_str(), model_); run_ = std::thread([this] { loop(); }); return;
        }
        std::printf("Pad lights: none\n");
    }
    bool force() const { return model_ == 0x40; }
    void stop() { stop_.store(true); if (run_.joinable()) run_.join(); }
    ~Lights() { stop(); }

private:
    void loop()
    {
        std::array<uint32_t, 16> is; is.fill(~0u); double all = 0;
        for (bool last = false; !last;)
        {
            last = stop_.load(); const double t = now(); if (t > all) { is.fill(~0u); all = t + 4; }
            for (int p = 0; p < 16; ++p)
            {
                const uint32_t c = last ? 0 : want[(size_t)p].load(); if (c == is[(size_t)p]) continue;
                is[(size_t)p] = c; const bool zones = model_ == 0x58 || model_ == 0x5a;                              // four lights to a pad
                for (int z = 0; z < (zones ? 4 : 1); ++z)
                {
                    const uint8_t id = (uint8_t)(zones ? p * 4 + z : force() ? p / 4 * 8 + p % 4 : p), m[12] = { 0xf0, 0x47, 0x7f, (uint8_t)model_, 0x65, 0, 4, id, (uint8_t)(c >> 17 & 127), (uint8_t)(c >> 9 & 127), (uint8_t)(c >> 1 & 127), 0xf7 };
                    for (size_t at = 0, tries = 0; at < 12 && tries < 20;) { const ssize_t n = ::write(fd_.n, m + at, 12 - at); if (n > 0) at += (size_t)n; else { ++tries; ::usleep(1000); } }
                    ::usleep(700);
                }
            }
            if (!last) ::usleep(25000);
        }
    }
    int model_ = -1; Fd fd_; std::thread run_; std::atomic<bool> stop_{false};
};

class Speaker
{
public:
    enum { Starting, On, Failed };
    std::atomic<int> state{Starting}, dropouts{0};
    std::atomic<int64_t> frames{0}; std::atomic<double> since{0};
    int channels = 0, period = 0, buffer = 0; std::string name, why = "no sound card was found";

    void find()                                              // only asks. The Key 61's own card is called ACVM; the Live III's is III
    {
        cards_.clear();
        for (int c = 0; c < 32; ++c)
        {
            Fd k;
            if (!k.open(card("control", c), O_RDONLY)) continue;
            snd_ctl_card_info ci{};
            ctl(k.n, SNDRV_CTL_IOCTL_CARD_INFO, &ci);
            for (int dev = -1; !ctl(k.n, SNDRV_CTL_IOCTL_PCM_NEXT_DEVICE, &dev) && dev >= 0;)
            {
                snd_pcm_info i{};
                i.device = (unsigned)dev; i.stream = SNDRV_PCM_STREAM_PLAYBACK;
                if (ctl(k.n, SNDRV_CTL_IOCTL_PCM_INFO, &i)) continue;
                const std::string id = words(ci.id);
                const Out o{ c, dev, id };
                std::printf("Sound output %d,%d: %s (%s)\n", c, dev, id.c_str(), words(ci.name).c_str());
                if (id == "ACVM" || id == "III") cards_.insert(cards_.begin(), o); else cards_.push_back(o);
            }
        }
    }
    bool any() const { return !cards_.empty(); }
    void start(Mixer& m) { mix_ = &m; run_ = std::thread([this] { loop(); }); }
    void stop() { stop_.store(true); if (run_.joinable()) run_.join(); }
    ~Speaker() { stop(); }

private:
    struct Out { int card, dev; std::string id; };

    static snd_interval& range(snd_pcm_hw_params& p, int i) { return p.intervals[i - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL]; }
    static snd_mask& mask(snd_pcm_hw_params& p, int i) { return p.masks[i - SNDRV_PCM_HW_PARAM_FIRST_MASK]; }
    static void only(snd_mask& m, unsigned v) { std::memset(&m, 0, sizeof m); m.bits[v / 32] = 1u << v % 32; }
    static void only(snd_interval& r, unsigned v) { r = snd_interval{}; r.min = r.max = v; r.integer = 1; }
    static snd_pcm_hw_params open_all()
    {
        snd_pcm_hw_params p; std::memset(&p, 0, sizeof p);
        for (auto& m : p.masks) std::memset(&m, 255, sizeof m);
        for (auto& r : p.intervals) r.max = ~0u;
        p.rmask = ~0u; p.info = ~0u;
        return p;
    }
    bool open(const Out& o)
    {
        const double end = now() + 5;
        while (!pcm_.open(card("pcm", o.card) + "D" + std::to_string(o.dev) + "p", O_RDWR | O_NONBLOCK))
        {
            why = std::string("the sound card: ") + std::strerror(errno);
            if ((errno != EBUSY && errno != EAGAIN) || now() > end || stop_.load()) return false;
            ::usleep(50000);
        }
        ::fcntl(pcm_.n, F_SETFL, ::fcntl(pcm_.n, F_GETFL) & ~O_NONBLOCK);
        snd_pcm_hw_params all = open_all();
        if (ctl(pcm_.n, SNDRV_PCM_IOCTL_HW_REFINE, &all)) { why = "the sound card does not say what it can do"; return false; }
        const unsigned lo = range(all, SNDRV_PCM_HW_PARAM_CHANNELS).min, hi = range(all, SNDRV_PCM_HW_PARAM_CHANNELS).max;
        std::printf("%s can do %u to %u channels, %u to %u Hz\n", o.id.c_str(), lo, hi, range(all, SNDRV_PCM_HW_PARAM_RATE).min, range(all, SNDRV_PCM_HW_PARAM_RATE).max);
        const unsigned ch = std::max(lo, std::min(hi, 4u));  // the MPC software itself uses 4 on the Key 61
        if (!ch || ch > 64) { why = "the sound card has a strange number of channels"; return false; }
        for (unsigned per : { 256u, 128u, 512u })
        {
            snd_pcm_hw_params p = open_all();
            only(mask(p, SNDRV_PCM_HW_PARAM_ACCESS), SNDRV_PCM_ACCESS_RW_INTERLEAVED);
            only(mask(p, SNDRV_PCM_HW_PARAM_FORMAT), (unsigned)SNDRV_PCM_FORMAT_S32_LE);
            only(range(p, SNDRV_PCM_HW_PARAM_CHANNELS), ch);
            only(range(p, SNDRV_PCM_HW_PARAM_RATE), 44100);
            only(range(p, SNDRV_PCM_HW_PARAM_PERIOD_SIZE), per);
            only(range(p, SNDRV_PCM_HW_PARAM_PERIODS), 3);
            if (ctl(pcm_.n, SNDRV_PCM_IOCTL_HW_PARAMS, &p)) { why = std::string("the sound card refused 44100 Hz: ") + std::strerror(errno); continue; }
            channels = (int)ch; period = (int)per; buffer = (int)per * 3;
            snd_pcm_sw_params s{};
            s.period_step = 1; s.avail_min = per; s.start_threshold = per * 2; s.stop_threshold = per * 3;
            if (ctl(pcm_.n, SNDRV_PCM_IOCTL_SW_PARAMS, &s) || ctl(pcm_.n, SNDRV_PCM_IOCTL_PREPARE, nullptr)) { why = std::string("the sound card would not start: ") + std::strerror(errno); return false; }
            name = o.id;
            return true;
        }
        return false;
    }
    void loop()
    {
        urgent(60);
        bool ok = false;
        for (const Out& o : cards_) if (!stop_.load() && (ok = open(o))) break;
        if (!ok) { std::printf("No sound: %s\n", why.c_str()); state.store(Failed); return; }
        std::printf("Sound on: %s, %d channels, %d x 3 frames\n", name.c_str(), channels, period);
        std::vector<int32_t> out((size_t)(period * channels));
        std::vector<float> pair((size_t)(period * 2));
        state.store(On);
        float gain = 0;
        for (int fade = 0; fade < 8;)                        // a few quiet blocks at the end, so that it does not click
        {
            const bool ending = stop_.load();
            if (ending) ++fade;
            mix_->render(pair.data(), period);
            for (int i = 0; i < period; ++i)
            {
                gain += ((ending ? 0.f : 1.f) - gain) * .008f;
                for (int c = 0; c < channels; ++c) out[(size_t)(i * channels + c)] = (int32_t)(std::max(-1.f, std::min(1.f, pair[(size_t)(i * 2 + (c & 1))] * gain)) * 2147483000.f);
            }
            for (int at = 0; at < period;)
            {
                snd_xferi x{};
                x.buf = &out[(size_t)(at * channels)]; x.frames = (snd_pcm_uframes_t)(period - at);
                if (!::ioctl(pcm_.n, SNDRV_PCM_IOCTL_WRITEI_FRAMES, &x)) { if (x.result <= 0) { errno = EIO; } else { at += (int)x.result; continue; } }
                if (errno == EINTR || errno == EAGAIN) continue;
                if ((errno == EPIPE || errno == ESTRPIPE) && !ctl(pcm_.n, SNDRV_PCM_IOCTL_PREPARE, nullptr)) { dropouts.fetch_add(1); continue; }
                why = std::string("the sound stopped: ") + std::strerror(errno); state.store(Failed); std::printf("%s\n", why.c_str());
                return;
            }
            if (frames.fetch_add(period) == 0) since.store(now());
        }
    }
    std::vector<Out> cards_; Fd pcm_; Mixer* mix_ = nullptr;
    std::thread run_; std::atomic<bool> stop_{false};
};

} // namespace tz
