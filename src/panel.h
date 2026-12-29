// panel.h - the MPC's screen and touch panel for a program that runs in place of the MPC software. Kernel interfaces only.
// Taken from MPCPlug's device app (same author, MIT), with two pictures that take turns, so that nothing tears.
// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <cstdio>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include "canvas.h"
#include <drm/drm.h>
#include <drm/drm_fourcc.h>
#include <drm/drm_mode.h>
#include <linux/input.h>

namespace tz {



inline int ctl(int fd, unsigned long what, void* arg)
{
    int r;
    do r = ::ioctl(fd, what, arg); while (r == -1 && errno == EINTR);
    return r;
}
struct Fd
{
    int n = -1;
    Fd() = default;
    Fd(const Fd&) = delete;
    Fd& operator=(const Fd&) = delete;
    ~Fd() { close(); }
    void close() { if (n >= 0) ::close(n); n = -1; }
    bool open(const std::string& path, int how) { close(); n = ::open(path.c_str(), how | O_CLOEXEC); return n >= 0; }
};
template <class T> uint64_t address(T* p) { return (uint64_t)(uintptr_t)p; }

class Panel
{
public:
    int width = 0, height = 0;
    bool find(std::string& why)                              // only asks: safe while the MPC software uses the screen
    {
        why = "no display was found";
        for (int i = 0; i < 8; ++i)
        {
            if (!fd_.open("/dev/dri/card" + std::to_string(i), O_RDWR)) continue;
            std::vector<uint32_t> cons(32), crtcs(32), encs(32);
            drm_mode_card_res r{};
            r.connector_id_ptr = address(cons.data()); r.crtc_id_ptr = address(crtcs.data()); r.encoder_id_ptr = address(encs.data());
            r.count_connectors = r.count_crtcs = r.count_encoders = 32;
            if (ctl(fd_.n, DRM_IOCTL_MODE_GETRESOURCES, &r)) continue;
            cons.resize(std::min<size_t>(32, r.count_connectors)); crtcs.resize(std::min<size_t>(32, r.count_crtcs));
            for (int pass = 0; pass < 2; ++pass)
                for (uint32_t id : cons) if (use(id, crtcs, pass == 0, why)) return true;
        }
        fd_.close();
        return false;
    }
    bool take(std::string& why)                              // the MPC software must have let go of it
    {
        for (int k = 0; ctl(fd_.n, DRM_IOCTL_SET_MASTER, nullptr) != 0; ++k)
        {
            if (k == 50) { why = "the screen is still in use"; return false; }
            ::usleep(100000);
        }
        for (int k = 0; k < 2; ++k) if (!make(k, why)) { if (k) { two_ = false; break; } return false; }
        drm_mode_crtc c{};
        c.crtc_id = crtc_; c.fb_id = fb_[0]; c.set_connectors_ptr = address(&con_); c.count_connectors = 1; c.mode = mode_; c.mode_valid = 1;
        if (ctl(fd_.n, DRM_IOCTL_MODE_SETCRTC, &c)) { why = std::string("the display refused: ") + std::strerror(errno); return false; }
        for (auto& s : stale_) for (auto& r : s) r.fill(true);
        return true;
    }
    bool turns() const { return two_; }                      // false: one picture, and the caller keeps the time
    // Sends the squares that are new. With two pictures it waits for the screen, 60 times a second
    void show(Canvas& c, const std::array<std::array<bool, TilesY>, TilesX>& changed, bool flip)
    {
        if (flip != flipped_) { flipped_ = flip; for (auto& s : stale_) for (auto& r : s) r.fill(true); }
        for (auto& s : stale_) for (size_t i = 0; i < TilesX; ++i) for (size_t j = 0; j < TilesY; ++j) s[i][j] |= changed[i][j];
        if (waiting_) settle();
        const int k = two_ ? 1 - front_ : 0; auto& s = stale_[(size_t)k];
        for (int i = 0; i < TilesX; ++i) for (int j = 0; j < TilesY; ++j)
        {
            if (!s[(size_t)i][(size_t)j]) continue;
            int e = j + 1; while (e < TilesY && s[(size_t)i][(size_t)e]) ++e;
            copy(c, k, i * TileN, j * TileN, (e - j) * TileN); j = e;
        }
        for (auto& r : s) r.fill(false);
        if (two_)
        {
            drm_mode_crtc_page_flip p{};
            p.crtc_id = crtc_; p.fb_id = fb_[k]; p.flags = DRM_MODE_PAGE_FLIP_EVENT;
            if (!ctl(fd_.n, DRM_IOCTL_MODE_PAGE_FLIP, &p)) { waiting_ = true; front_ = k; busy_ = 0; return; }
            if (errno == EBUSY && ++busy_ < 60) { for (auto& r : s) r.fill(true); ::usleep(4000); return; }      // not ready yet: the next picture tries again
            std::printf("The screen cannot take turns (%s): one picture is used.\n", std::strerror(errno));
            two_ = false; for (auto& q : stale_) for (auto& r : q) r.fill(true);
            if (front_) { drm_mode_crtc c0{}; c0.crtc_id = crtc_; c0.fb_id = fb_[0]; c0.set_connectors_ptr = address(&con_); c0.count_connectors = 1; c0.mode = mode_; c0.mode_valid = 1; ctl(fd_.n, DRM_IOCTL_MODE_SETCRTC, &c0); front_ = 0; }
        }
        drm_mode_fb_dirty_cmd d{};
        d.fb_id = fb_[0];
        ::ioctl(fd_.n, DRM_IOCTL_MODE_DIRTYFB, &d);          // some panels want to be told; the others say no, which is fine
    }
    void place(int px, int py, bool flip, int& x, int& y) const { if (width == ScreenW) { x = px; y = py; } else { x = ScreenW - 1 - py; y = px; } if (flip) { x = ScreenW - 1 - x; y = ScreenH - 1 - y; } }

private:
    bool make(int k, std::string& why)
    {
        drm_mode_create_dumb d{};
        d.width = (uint32_t)width; d.height = (uint32_t)height; d.bpp = 32;
        if (ctl(fd_.n, DRM_IOCTL_MODE_CREATE_DUMB, &d)) { why = "no memory for the picture"; return false; }
        drm_mode_fb_cmd2 f{};
        f.width = d.width; f.height = d.height; f.pixel_format = DRM_FORMAT_XRGB8888; f.handles[0] = d.handle; f.pitches[0] = d.pitch;
        drm_mode_map_dumb m{};
        m.handle = d.handle;
        if (ctl(fd_.n, DRM_IOCTL_MODE_ADDFB2, &f) || ctl(fd_.n, DRM_IOCTL_MODE_MAP_DUMB, &m)) { why = "the display refused the picture"; return false; }
        void* p = ::mmap(nullptr, d.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd_.n, (off_t)m.offset);
        if (p == MAP_FAILED) { why = "the picture cannot be reached"; return false; }
        mem_[k] = static_cast<uint8_t*>(p); pitch_[k] = d.pitch; fb_[k] = f.fb_id; std::memset(mem_[k], 0, d.size);
        return true;
    }
    void copy(Canvas& c, int k, int x, int y, int n)         // one square wide, n high
    {
        const auto row = [&](int r) { return reinterpret_cast<uint32_t*>(mem_[k] + (size_t)r * pitch_[k]); };
        if (width != ScreenW) for (int i = x; i < x + TileN; ++i)
        {
            const uint32_t* s = c.at(i, y);
            if (!flipped_) std::memcpy(row(ScreenW - 1 - i) + y, s, (size_t)n * 4);
            else { uint32_t* o = row(i) + ScreenH - y - n; for (int j = 0; j < n; ++j) o[j] = s[n - 1 - j]; }
        }
        else for (int j = y; j < y + n; ++j) { uint32_t* o = row(flipped_ ? ScreenH - 1 - j : j); for (int i = x; i < x + TileN; ++i) o[flipped_ ? ScreenW - 1 - i : i] = *c.at(i, j); }
    }
    void settle()                                            // until the picture sent last is on the screen
    {
        waiting_ = false;
        for (int tries = 0; tries < 5; ++tries)
        {
            pollfd p{ fd_.n, POLLIN, 0 };
            if (::poll(&p, 1, 100) <= 0) break;
            alignas(8) char b[256]; const ssize_t n = ::read(fd_.n, b, sizeof b);
            for (ssize_t at = 0; at + (ssize_t)sizeof(drm_event) <= n;) { drm_event e; std::memcpy(&e, b + at, sizeof e); if (e.type == DRM_EVENT_FLIP_COMPLETE) return; if (e.length < sizeof e) break; at += e.length; }
        }
        if (++late_ == 5) std::printf("The screen answers late.\n");
    }
    static bool builtIn(uint32_t k) { return k == DRM_MODE_CONNECTOR_DSI || k == DRM_MODE_CONNECTOR_eDP || k == DRM_MODE_CONNECTOR_LVDS || k == DRM_MODE_CONNECTOR_DPI; }
    bool use(uint32_t id, const std::vector<uint32_t>& crtcs, bool builtInOnly, std::string& why)
    {
        std::vector<drm_mode_modeinfo> modes(64);
        std::vector<uint32_t> encs(16);
        drm_mode_get_connector c{};
        c.connector_id = id; c.modes_ptr = address(modes.data()); c.count_modes = 64; c.encoders_ptr = address(encs.data()); c.count_encoders = 16;
        if (ctl(fd_.n, DRM_IOCTL_MODE_GETCONNECTOR, &c) || c.connection == 2 || !c.count_modes || c.count_modes > 64) return false;
        if (builtInOnly && !builtIn(c.connector_type)) return false;
        const drm_mode_modeinfo* m = &modes[0];
        for (uint32_t i = 0; i < c.count_modes; ++i) if (modes[i].type & DRM_MODE_TYPE_PREFERRED) { m = &modes[i]; break; }
        if (!((m->hdisplay == ScreenW && m->vdisplay == ScreenH) || (m->hdisplay == ScreenH && m->vdisplay == ScreenW))) { why = "the display is " + std::to_string(m->hdisplay) + " x " + std::to_string(m->vdisplay) + ", which Tankz does not know"; return false; }
        encs.resize(std::min<size_t>(16, c.count_encoders));
        if (c.encoder_id) encs.insert(encs.begin(), c.encoder_id);
        for (uint32_t e : encs)
        {
            drm_mode_get_encoder g{};
            g.encoder_id = e;
            if (ctl(fd_.n, DRM_IOCTL_MODE_GETENCODER, &g)) continue;
            uint32_t crtc = e == c.encoder_id ? g.crtc_id : 0;
            for (size_t i = 0; !crtc && i < crtcs.size(); ++i) if (g.possible_crtcs >> i & 1) crtc = crtcs[i];
            if (!crtc) continue;
            con_ = id; crtc_ = crtc; mode_ = *m; width = m->hdisplay; height = m->vdisplay;
            return true;
        }
        why = "the display has no way out";
        return false;
    }
    Fd fd_;
    uint32_t con_ = 0, crtc_ = 0, fb_[2] = {}, pitch_[2] = {}; int front_ = 0, late_ = 0, busy_ = 0; bool two_ = true, waiting_ = false, flipped_ = false;
    drm_mode_modeinfo mode_{}; uint8_t* mem_[2] = {}; std::array<std::array<bool, TilesY>, TilesX> stale_[2]{};
};

class Touch                                                  // follows the first finger down: tell(0 down, 1 moved, 2 up, x, y)
{
public:
    bool find()
    {
        for (int i = 0; i < 32; ++i)
        {
            if (!fd_.open("/dev/input/event" + std::to_string(i), O_RDONLY | O_NONBLOCK)) continue;
            constexpr size_t bits = 8 * sizeof(long);
            unsigned long abs[(ABS_MAX + bits) / bits] = {};
            ::ioctl(fd_.n, EVIOCGBIT(EV_ABS, sizeof abs), abs);
            const auto has = [&](size_t b) { return abs[b / bits] >> (b % bits) & 1; };
            if (has(ABS_MT_POSITION_X) && has(ABS_MT_POSITION_Y) && !::ioctl(fd_.n, EVIOCGABS(ABS_MT_POSITION_X), &ax_) && !::ioctl(fd_.n, EVIOCGABS(ABS_MT_POSITION_Y), &ay_)
                && ax_.maximum > ax_.minimum && ay_.maximum > ay_.minimum) return true;
        }
        fd_.close();
        return false;
    }
    bool alive() { const int ms = 0; pollfd p{ fd_.n, POLLIN, 0 }; const int r = ::poll(&p, 1, ms); return !(r > 0 && (p.revents & (POLLERR | POLLHUP | POLLNVAL))); }
    template <class F> void read(const Panel& panel, bool flip, F tell)
    {
        input_event e[64];
        for (ssize_t n; (n = ::read(fd_.n, e, sizeof e)) > 0;)
            for (size_t i = 0; i < (size_t)n / sizeof e[0]; ++i)
            {
                const input_event& v = e[i];
                if (v.type == EV_SYN && v.code == SYN_DROPPED) { finger_ = -1; was_ = false; }
                else if (v.type == EV_ABS && v.code == ABS_MT_SLOT) slot_ = v.value;
                else if (v.type == EV_ABS && v.code == ABS_MT_TRACKING_ID) { if (v.value >= 0) { if (finger_ < 0) finger_ = slot_; } else if (slot_ == finger_) finger_ = -1; }
                else if (v.type == EV_ABS && v.code == ABS_MT_POSITION_X && (slot_ == finger_ || finger_ < 0)) x_ = v.value;
                else if (v.type == EV_ABS && v.code == ABS_MT_POSITION_Y && (slot_ == finger_ || finger_ < 0)) y_ = v.value;
                else if (v.type == EV_SYN && v.code == SYN_REPORT)
                {
                    if (finger_ >= 0 || was_) { int x, y; panel.place(scale(x_, ax_, panel.width), scale(y_, ay_, panel.height), flip, x, y); tell(finger_ < 0 ? 2 : was_ ? 1 : 0, x, y); }
                    was_ = finger_ >= 0;
                }
            }
    }

private:
    static int scale(int v, const input_absinfo& a, int n) { return (int)std::max<int64_t>(0, std::min<int64_t>(n - 1, (int64_t)(v - a.minimum) * (n - 1) / (a.maximum - a.minimum))); }
    Fd fd_;
    input_absinfo ax_{}, ay_{};
    int slot_ = 0, finger_ = -1, x_ = 0, y_ = 0;
    bool was_ = false;
};

} // namespace tz
