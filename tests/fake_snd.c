/* A pretend Key 61 sound system for the PC test, loaded before the pretend screen (fake_device.c).
 * Card 0 "M61": three MIDI inputs (pipes FAKE_MIDI0..2). Card 1 "ACVM": 4 outputs, written to FAKE_WAVE as the first channel.
 * Both are busy at first, as when the MPC software is only just closing. Every opening is noted in FAKE_ASKED. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sound/asound.h>

enum { None, Ctl0, Ctl1, Midi, Pcm };
static char kind[1024], sub_of[1024];
static int want = -1, midi_busy = 4, pcm_busy = 4, frames, set, slip = 200;
static long long begun;
static int no(int e) { errno = e; return -1; }
static long long us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000LL + t.tv_nsec / 1000; }
static void note(const char* w) { FILE* f = fopen(getenv("FAKE_ASKED"), "a"); if (f) { fprintf(f, "%s\n", w); fclose(f); } }
static int mark(int fd, int k) { if (fd >= 0) kind[fd] = (char)k; return fd; }

static int snd_open(const char* p, int how)
{
    int (*real)(const char*, int, ...) = dlsym(RTLD_NEXT, "open");
    if (!strcmp(p, "/dev/snd/controlC0")) return mark(real("/dev/null", O_RDWR), Ctl0);
    if (!strcmp(p, "/dev/snd/controlC1")) return mark(real("/dev/null", O_RDWR), Ctl1);
    if (!strcmp(p, "/dev/snd/midiC0D0"))
    {
        char n[] = "FAKE_MIDI0";
        if ((how & O_ACCMODE) == O_WRONLY) { note("lights"); return real(getenv("FAKE_LIGHTS"), O_WRONLY | O_CREAT | O_APPEND, 0600); }
        if (midi_busy-- > 0 || getenv("FAKE_DEAF")) return no(EBUSY);
        if (want < 0 || (how & O_ACCMODE) != O_RDONLY) return no(EINVAL);
        n[9] = (char)('0' + want); note("keys");
        int fd = mark(real(getenv(n), O_RDWR | O_NONBLOCK), Midi); if (fd >= 0) sub_of[fd] = (char)want;
        return fd;
    }
    if (!strcmp(p, "/dev/snd/pcmC1D0p")) { if (pcm_busy-- > 0 || getenv("FAKE_MUTE")) return no(EBUSY); note("sound"); return mark(real(getenv("FAKE_WAVE"), O_RDWR | O_CREAT, 0600), Pcm); }
    return no(ENOENT);
}
#define OPEN(name) int name(const char* p, int how, ...) { if (!strcmp(p, "/proc/asound/card0/usbid")) p = getenv("FAKE_USBID"); if (!strncmp(p, "/dev/snd/", 9)) return snd_open(p, how); va_list a; va_start(a, how); int m = va_arg(a, int); va_end(a); \
    int (*real)(const char*, int, ...) = dlsym(RTLD_NEXT, #name); return real(p, how, m); }
OPEN(open) OPEN(open64)
int close(int fd) { if (fd >= 0 && fd < 1024) kind[fd] = 0; int (*real)(int) = dlsym(RTLD_NEXT, "close"); return real(fd); }

#define VAL(p, i) (p)->intervals[(i) - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL]
static int is(struct snd_pcm_hw_params* p, int i, unsigned v) { return VAL(p, i).min == v && VAL(p, i).max == v; }
static int snd(int k, int fd, unsigned long what, void* arg)
{
    static const char* names[] = { "MPC Public", "MPC Private", "MPC MIDI Port A" };
    if (what == SNDRV_CTL_IOCTL_CARD_INFO) { struct snd_ctl_card_info* i = arg; strcpy((char*)i->id, k == Ctl0 ? "M61" : "ACVM"); strcpy((char*)i->name, k == Ctl0 ? "MPC Key 61" : "ACVM"); return 0; }
    if (what == SNDRV_CTL_IOCTL_RAWMIDI_NEXT_DEVICE) { *(int*)arg = k == Ctl0 && *(int*)arg < 0 ? 0 : -1; return 0; }
    if (what == SNDRV_CTL_IOCTL_PCM_NEXT_DEVICE) { *(int*)arg = k == Ctl1 && *(int*)arg < 0 ? 0 : -1; return 0; }
    if (what == SNDRV_CTL_IOCTL_RAWMIDI_PREFER_SUBDEVICE) { want = *(int*)arg; return 0; }
    if (what == SNDRV_CTL_IOCTL_RAWMIDI_INFO || what == SNDRV_RAWMIDI_IOCTL_INFO)
    {
        struct snd_rawmidi_info* i = arg;
        if (i->stream != SNDRV_RAWMIDI_STREAM_INPUT) return no(EINVAL);
        if (k == Midi) i->subdevice = (unsigned)sub_of[fd];
        if (i->subdevice > 2) return no(ENXIO);
        i->subdevices_count = 3; strcpy((char*)i->subname, names[i->subdevice]); return 0;
    }
    if (what == SNDRV_CTL_IOCTL_PCM_INFO) return ((struct snd_pcm_info*)arg)->stream == SNDRV_PCM_STREAM_PLAYBACK ? 0 : no(ENOENT);
    if (what == SNDRV_CTL_IOCTL_ELEM_LIST) { struct snd_ctl_elem_list* l = arg; l->count = l->used = 1; strcpy((char*)l->pids[0].name, "Master Playback Volume"); return 0; }
    if (what == SNDRV_CTL_IOCTL_ELEM_INFO) { struct snd_ctl_elem_info* i = arg; i->type = SNDRV_CTL_ELEM_TYPE_INTEGER; i->access = SNDRV_CTL_ELEM_ACCESS_READ; i->count = 2; i->value.integer.min = 0; i->value.integer.max = 127; return 0; }
    if (what == SNDRV_CTL_IOCTL_ELEM_READ) { struct snd_ctl_elem_value* v = arg; v->value.integer.value[0] = v->value.integer.value[1] = 99; return 0; }
    if (k != Pcm) return no(ENOTTY);
    struct snd_pcm_hw_params* p = arg;
    if (what == SNDRV_PCM_IOCTL_HW_REFINE) { VAL(p, SNDRV_PCM_HW_PARAM_CHANNELS).min = 2; VAL(p, SNDRV_PCM_HW_PARAM_CHANNELS).max = 4; VAL(p, SNDRV_PCM_HW_PARAM_RATE).min = VAL(p, SNDRV_PCM_HW_PARAM_RATE).max = 44100; return 0; }
    if (what == SNDRV_PCM_IOCTL_HW_PARAMS)
    {
        const struct snd_mask* m = p->masks;
        set = m[0].bits[0] == 1u << SNDRV_PCM_ACCESS_RW_INTERLEAVED && m[1].bits[0] == 1u << SNDRV_PCM_FORMAT_S32_LE && !m[1].bits[1] && is(p, SNDRV_PCM_HW_PARAM_CHANNELS, 4)
            && is(p, SNDRV_PCM_HW_PARAM_RATE, 44100) && is(p, SNDRV_PCM_HW_PARAM_PERIOD_SIZE, 256) && is(p, SNDRV_PCM_HW_PARAM_PERIODS, 3);
        return set ? 0 : no(EINVAL);
    }
    if (what == SNDRV_PCM_IOCTL_SW_PARAMS) { struct snd_pcm_sw_params* s = arg; return set && s->start_threshold <= 768 && s->stop_threshold == 768 ? 0 : no(EINVAL); }
    if (what == SNDRV_PCM_IOCTL_PREPARE) { begun = us(); frames = 0; return set ? 0 : no(EBADFD); }
    if (what == SNDRV_PCM_IOCTL_WRITEI_FRAMES)
    {
        struct snd_xferi* x = arg; int* b = x->buf; int one[1024];
        if (!begun || x->frames > 1024) return no(EBADFD);
        if (--slip == 0) return no(EPIPE);                                  /* one dropout, about a second in */
        for (unsigned i = 0; i < x->frames; ++i) { one[i] = b[i * 4]; if (b[i * 4 + 2] != one[i] || b[i * 4 + 3] != b[i * 4 + 1]) return no(EFAULT); }
        if (write(fd, one, x->frames * 4) < 0) return -1;
        frames += (int)x->frames; x->result = (long)x->frames;
        long long wait = begun + (frames - 768) * 1000000LL / 44100 - us(); if (wait > 0) usleep((unsigned)wait);
        return 0;
    }
    return no(ENOTTY);
}
int ioctl(int fd, unsigned long what, ...)
{
    va_list a; va_start(a, what); void* arg = va_arg(a, void*); va_end(a);
    if (fd >= 0 && fd < 1024 && kind[fd]) return snd(kind[fd], fd, what, arg);
    int (*real)(int, unsigned long, void*) = dlsym(RTLD_NEXT, "ioctl"); return real(fd, what, arg);
}
