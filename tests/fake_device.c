/* An MPC's screen and touch panel that are not there, for check_start.py. Loaded into the real program with LD_PRELOAD.
 * The display is a file with raw pixels (FAKE_SCREEN), the finger a pipe with input events (FAKE_TOUCH). FAKE_KIND: "portrait"
 * (as on the Key 61), "landscape", "odd" (a size nobody knows) or "none". It fails what a real display fails: drawing without
 * being the owner, numbers that were never given out, a picture that is too small. */
#define _GNU_SOURCE
#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <errno.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static int made, pending; static void shown(int id) { const char* n = getenv("FAKE_SHOWN"); if (!n) return; FILE* f = fopen(n, "w"); if (f) { fprintf(f, "%d", id - 9); fclose(f); } }
static int card = -1, touch = -1, master, asked, W, H;
static const char* kind(void) { const char* k = getenv("FAKE_KIND"); return k ? k : "none"; }
static int no(int e) { errno = e; return -1; }

static int fake_open(const char* p, int* fd)
{
    if (strncmp(p, "/dev/dri/", 9) && strncmp(p, "/dev/input/", 11)) return 0;
    *fd = no(ENOENT);
    if (!strcmp(kind(), "none")) return 1;
    int (*real)(const char*, int, ...) = dlsym(RTLD_NEXT, "open");
    if (!strcmp(p, "/dev/dri/card1")) { W = !strcmp(kind(), "landscape") ? 1280 : !strcmp(kind(), "odd") ? 1920 : 800; H = W == 1280 ? 800 : W == 800 ? 1280 : 1080; *fd = card = real(getenv("FAKE_SCREEN"), O_RDWR | O_CREAT, 0600); }
    if (!strcmp(p, "/dev/input/event2") && getenv("FAKE_TOUCH")) *fd = touch = real(getenv("FAKE_TOUCH"), O_RDWR | O_NONBLOCK);
    return 1;
}
#define OPEN(name) int name(const char* p, int how, ...) { int fd; if (fake_open(p, &fd)) return fd; va_list a; va_start(a, how); int m = va_arg(a, int); va_end(a); \
    int (*real)(const char*, int, ...) = dlsym(RTLD_NEXT, #name); return real(p, how, m); }
OPEN(open) OPEN(open64)

static int drm(unsigned long what, void* arg)
{
    const uint32_t con = 31, enc = 41, crtc = 51;
    if (what == DRM_IOCTL_MODE_GETRESOURCES) { struct drm_mode_card_res* r = arg; if (r->count_connectors < 1 || r->count_crtcs < 2) return no(EINVAL); *(uint32_t*)(uintptr_t)r->connector_id_ptr = con;
        ((uint32_t*)(uintptr_t)r->crtc_id_ptr)[0] = 50; ((uint32_t*)(uintptr_t)r->crtc_id_ptr)[1] = crtc; *(uint32_t*)(uintptr_t)r->encoder_id_ptr = enc; r->count_connectors = r->count_encoders = 1; r->count_crtcs = 2; return 0; }
    if (what == DRM_IOCTL_MODE_GETCONNECTOR) { struct drm_mode_get_connector* c = arg; if (c->connector_id != con || !c->count_modes) return no(ENOENT); struct drm_mode_modeinfo* m = (void*)(uintptr_t)c->modes_ptr; memset(m, 0, sizeof *m);
        m->hdisplay = W; m->vdisplay = H; m->type = DRM_MODE_TYPE_PREFERRED; *(uint32_t*)(uintptr_t)c->encoders_ptr = enc; c->count_modes = c->count_encoders = 1; c->encoder_id = 0; c->connection = 1; c->connector_type = DRM_MODE_CONNECTOR_DSI; return 0; }
    if (what == DRM_IOCTL_MODE_GETENCODER) { struct drm_mode_get_encoder* e = arg; if (e->encoder_id != enc) return no(ENOENT); e->crtc_id = 0; e->possible_crtcs = 2; return 0; }
    if (what == DRM_IOCTL_SET_MASTER) { if (asked++ < 3) return no(EBUSY); master = 1; return 0; }       /* the MPC software takes a moment to let go */
    if (!master) return no(EACCES);
    if (what == DRM_IOCTL_MODE_CREATE_DUMB) { struct drm_mode_create_dumb* d = arg; if ((int)d->width != W || (int)d->height != H || d->bpp != 32) return no(EINVAL); d->handle = 7 + made; d->pitch = W * 4 + 64; d->size = (uint64_t)d->pitch * H; ++made; return ftruncate(card, (off_t)d->size * made); }
    if (what == DRM_IOCTL_MODE_ADDFB2) { struct drm_mode_fb_cmd2* f = arg; if (f->handles[0] < 7 || (int)f->handles[0] >= 7 + made || f->pitches[0] != (uint32_t)W * 4 + 64) return no(EINVAL); f->fb_id = 2 + f->handles[0]; return 0; }
    if (what == DRM_IOCTL_MODE_MAP_DUMB) { struct drm_mode_map_dumb* m = arg; if (m->handle < 7) return no(ENOENT); m->offset = (uint64_t)(m->handle - 7) * (W * 4 + 64) * H; return 0; }
    if (what == DRM_IOCTL_MODE_SETCRTC) { struct drm_mode_crtc* c = arg; shown((int)c->fb_id); return c->crtc_id == crtc && c->fb_id == 9 && c->count_connectors == 1 && *(uint32_t*)(uintptr_t)c->set_connectors_ptr == con && c->mode_valid && c->mode.hdisplay == W ? 0 : no(EINVAL); }
    if (what == DRM_IOCTL_MODE_PAGE_FLIP && getenv("FAKE_TURNS")) { struct drm_mode_crtc_page_flip* p = arg; if (pending) return no(EBUSY); if (p->crtc_id != crtc || p->fb_id < 9 || p->fb_id > 10 || p->flags != DRM_MODE_PAGE_FLIP_EVENT) return no(EINVAL); pending = 1; shown((int)p->fb_id); return 0; }
    if (what == DRM_IOCTL_MODE_DIRTYFB) return no(ENOSYS);
    return no(ENOTTY);
}
int ioctl(int fd, unsigned long what, ...)
{
    va_list a; va_start(a, what); void* arg = va_arg(a, void*); va_end(a);
    if (fd >= 0 && fd == card) return drm(what, arg);
    if (fd >= 0 && fd == touch)
    {
        if (what == EVIOCGABS(ABS_MT_POSITION_X) || what == EVIOCGABS(ABS_MT_POSITION_Y)) { struct input_absinfo* i = arg; memset(i, 0, sizeof *i); i->maximum = 4095; return 0; }
        if (_IOC_NR(what) == 0x20 + EV_ABS) { ((unsigned char*)arg)[ABS_MT_POSITION_X / 8] |= 1 << ABS_MT_POSITION_X % 8; ((unsigned char*)arg)[ABS_MT_POSITION_Y / 8] |= 1 << ABS_MT_POSITION_Y % 8; return 0; }
    }
    int (*real)(int, unsigned long, void*) = dlsym(RTLD_NEXT, "ioctl"); return real(fd, what, arg);
}

ssize_t read(int fd, void* b, size_t n)                       /* the display tells when a picture has come on */
{
    ssize_t (*real)(int, void*, size_t) = dlsym(RTLD_NEXT, "read");
    if (fd < 0 || fd != card) return real(fd, b, n);
    if (!pending || n < sizeof(struct drm_event_vblank)) return no(EAGAIN);
    usleep(12000); pending = 0; struct drm_event_vblank e; memset(&e, 0, sizeof e); e.base.type = DRM_EVENT_FLIP_COMPLETE; e.base.length = sizeof e; memcpy(b, &e, sizeof e); return sizeof e;
}
