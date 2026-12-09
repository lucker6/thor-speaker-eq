/*
 * thor-speaker-eq: fixed speaker correction effect for the AYN Thor.
 *
 * Chain (same order as JamesDSP's JamesDSPProcess()):
 *   10 RBJ biquads (fit of the JamesDSP GraphicEQ preset)
 *   -> mid/side stereo widener (Liveprog stereowide.eel, width 2.0)
 *   -> post gain +15 dB -> JamesDSP peak limiter (-0.1 dB, 60 ms release)
 *
 * Declared as a device effect on AUDIO_DEVICE_OUT_SPEAKER (audio_effects.xml).
 * The AYN stock audioserver turns it into a global (session 0) effect that
 * follows the active music output, so the effect also gates itself on the
 * output device (EFFECT_FLAG_DEVICE_IND / EFFECT_CMD_SET_DEVICE): it only
 * processes when the output is the built-in speaker and passes everything
 * else (headphones, USB, Bluetooth, HDMI) through untouched.
 *
 * Runtime switch: system property persist.vendor.audio.thoreq.enable
 * ("0" = bypass, anything else or unset = on). It is read lock-free at most
 * every 50 ms of audio; changes cross-fade over 20 ms.
 * Optional override: persist.vendor.audio.thoreq.limiter_release_ms (1-5000) sets the
 * limiter release (default 60 ms, chosen in a blind test against the preset's 500 ms);
 * unset or invalid = default.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include <android/log.h>
#include <sys/system_properties.h>

#include "effect_api.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define LOG_TAG "thoreq"
#define ALOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define ALOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

#define EXPORT __attribute__((visibility("default")))

enum bq_kind { BQ_PEAK, BQ_LOWSHELF, BQ_HIGHSHELF };

struct thoreq_section {
    enum bq_kind kind;
    double f0;
    double q;
    double gain_db;
};

#include "thoreq_params.h"

#define THOREQ_PROP "persist.vendor.audio.thoreq.enable"
#define THOREQ_RELEASE_PROP "persist.vendor.audio.thoreq.limiter_release_ms"
#define FADE_MS 20.0
#define DENORMAL_FLUSH 1e-20

/* type d8ab6734-4780-463e-8ca2-e9d9eab48c68 (own, not an OpenSL ES type) */
/* a02b4c79-197e-4a65-ad91-46af642889d9 */
static const effect_uuid_t kImplUuid = {
    0xa02b4c79, 0x197e, 0x4a65, 0xad91, {0x46, 0xaf, 0x64, 0x28, 0x89, 0xd9}};

static const effect_descriptor_t kDescriptor = {
    .type = {0xd8ab6734, 0x4780, 0x463e, 0x8ca2, {0xe9, 0xd9, 0xea, 0xb4, 0x8c, 0x68}},
    .uuid = {0xa02b4c79, 0x197e, 0x4a65, 0xad91, {0x46, 0xaf, 0x64, 0x28, 0x89, 0xd9}},
    .apiVersion = EFFECT_CONTROL_API_VERSION,
    .flags = EFFECT_FLAG_TYPE_POST_PROC | EFFECT_FLAG_INSERT_LAST | EFFECT_FLAG_DEVICE_IND,
    .cpuLoad = 5,     /* units of 0.1 MIPS, rough estimate */
    .memoryUsage = 1, /* KB */
    .name = "Thor Speaker EQ",
    .implementor = "lucker6",
};

struct biquad {
    double b0, b1, b2, a1, a2;
};

/* Two doubles {L, R}: both channels go through each biquad together (one NEON
 * float64x2 operation on arm64), same arithmetic per channel as scalar code. */
typedef double v2d __attribute__((vector_size(16)));

struct thoreq_ctx {
    const struct effect_interface_s *itfe; /* must be first */
    effect_config_t config;
    bool configured;
    bool enabled;   /* EFFECT_CMD_ENABLE/DISABLE */
    bool user_on;   /* property state */
    bool on_speaker; /* last EFFECT_CMD_SET_DEVICE was the built-in speaker */
    struct biquad bq[THOREQ_NUM_SECTIONS];
    v2d z[THOREQ_NUM_SECTIONS][2]; /* transposed DF2 state, lanes = {L, R} */
    double post_gain;
    double lim_threshold;
    double lim_rel_coef;
    double lim_env;
    double mix;      /* 0 = dry, 1 = wet */
    double mix_step; /* per frame */
    /* property watch */
    const prop_info *pi;
    uint32_t pi_serial;
    size_t frames_since_find;
    /* limiter release override (listening test) */
    double release_ms;
    const prop_info *rel_pi;
    uint32_t rel_serial;
    unsigned rel_reads;
};

static bool uuid_eq(const effect_uuid_t *a, const effect_uuid_t *b) {
    return memcmp(a, b, sizeof(*a)) == 0;
}

static void design(struct biquad *out, const struct thoreq_section *s, double fs) {
    double a = pow(10.0, s->gain_db / 40.0);
    double w = 2.0 * M_PI * s->f0 / fs;
    double cw = cos(w), sw = sin(w);
    double al = sw / (2.0 * s->q);
    double b0, b1, b2, a0, a1, a2;
    if (s->f0 >= 0.49 * fs) { /* outside the band at this rate: pass through */
        *out = (struct biquad){1.0, 0.0, 0.0, 0.0, 0.0};
        return;
    }
    switch (s->kind) {
    case BQ_LOWSHELF: {
        double sa = 2.0 * sqrt(a) * al;
        b0 = a * ((a + 1) - (a - 1) * cw + sa);
        b1 = 2 * a * ((a - 1) - (a + 1) * cw);
        b2 = a * ((a + 1) - (a - 1) * cw - sa);
        a0 = (a + 1) + (a - 1) * cw + sa;
        a1 = -2 * ((a - 1) + (a + 1) * cw);
        a2 = (a + 1) + (a - 1) * cw - sa;
        break;
    }
    case BQ_HIGHSHELF: {
        double sa = 2.0 * sqrt(a) * al;
        b0 = a * ((a + 1) + (a - 1) * cw + sa);
        b1 = -2 * a * ((a - 1) + (a + 1) * cw);
        b2 = a * ((a + 1) + (a - 1) * cw - sa);
        a0 = (a + 1) - (a - 1) * cw + sa;
        a1 = 2 * ((a - 1) - (a + 1) * cw);
        a2 = (a + 1) - (a - 1) * cw - sa;
        break;
    }
    case BQ_PEAK:
    default:
        b0 = 1 + al * a;
        b1 = -2 * cw;
        b2 = 1 - al * a;
        a0 = 1 + al / a;
        a1 = -2 * cw;
        a2 = 1 - al / a;
        break;
    }
    out->b0 = b0 / a0;
    out->b1 = b1 / a0;
    out->b2 = b2 / a0;
    out->a1 = a1 / a0;
    out->a2 = a2 / a0;
}

static void reset_state(struct thoreq_ctx *c) {
    memset(c->z, 0, sizeof(c->z));
    c->lim_env = 0.0;
}

static void setup(struct thoreq_ctx *c, uint32_t rate) {
    double fs = (double)rate;
    for (int i = 0; i < THOREQ_NUM_SECTIONS; i++)
        design(&c->bq[i], &kSections[i], fs);
    c->post_gain = pow(10.0, THOREQ_POST_GAIN_DB / 20.0);
    c->lim_threshold = pow(10.0, THOREQ_LIMITER_THRESHOLD_DB / 20.0);
    /* JamesDSP dynamic.c JLimiterSetCoefficients() */
    c->lim_rel_coef = exp(-1000.0 / (c->release_ms * round(fs)));
    c->mix_step = 1000.0 / (FADE_MS * fs);
    reset_state(c);
}

static bool prop_value_on(const char *v) {
    return !(v[0] == '0' && v[1] == '\0');
}

struct prop_read {
    bool on;
    uint32_t serial;
};

static void prop_cb(void *cookie, const char *name, const char *value, uint32_t serial) {
    struct prop_read *r = cookie;
    (void)name;
    r->on = prop_value_on(value);
    r->serial = serial;
}

/*
 * Check the on/off property (public NDK API only). The lookup runs at most once
 * per second until the property exists; afterwards the value is read lock-free
 * at most every 50 ms of audio (a short memcpy, no syscall).
 */
static void rel_cb(void *cookie, const char *name, const char *value, uint32_t serial) {
    struct thoreq_ctx *c = cookie;
    (void)name;
    if (serial == c->rel_serial && serial != 0)
        return;
    char *end = NULL;
    double ms = strtod(value, &end);
    if (end == value || *end != '\0' || !(ms >= 1.0 && ms <= 5000.0))
        ms = THOREQ_LIMITER_RELEASE_MS;
    c->rel_serial = serial;
    if (ms != c->release_ms) {
        c->release_ms = ms;
        c->lim_rel_coef = exp(-1000.0 / (ms * round((double)c->config.inputCfg.samplingRate)));
        ALOGI("limiter release %.0f ms", ms);
    }
}

/* Release override: looked up once per second until it exists, then read with the switch. */
static void poll_release(struct thoreq_ctx *c) {
    if (c->rel_pi == NULL) {
        if (c->rel_reads++ % 20 != 0)
            return;
        c->rel_pi = __system_property_find(THOREQ_RELEASE_PROP);
        if (c->rel_pi == NULL)
            return;
        c->rel_serial = 0;
    }
    __system_property_read_callback(c->rel_pi, rel_cb, c); /* no-op while the serial is unchanged */
}

static void poll_property(struct thoreq_ctx *c, size_t frames) {
    uint32_t rate = c->config.inputCfg.samplingRate;
    c->frames_since_find += frames;
    if (c->pi == NULL) {
        if (c->frames_since_find < rate)
            return;
        c->frames_since_find = 0;
        c->pi = __system_property_find(THOREQ_PROP);
        if (c->pi == NULL)
            return;
        c->pi_serial = 0;
    } else if (c->frames_since_find < rate / 20) {
        return;
    }
    c->frames_since_find = 0;
    poll_release(c);
    struct prop_read r = {true, 0};
    __system_property_read_callback(c->pi, prop_cb, &r);
    if (r.serial == c->pi_serial && c->pi_serial != 0)
        return;
    c->pi_serial = r.serial;
    if (r.on != c->user_on)
        ALOGI("switched %s", r.on ? "on" : "off");
    c->user_on = r.on;
}

static inline v2d run_cascade(struct thoreq_ctx *c, v2d x) {
    for (int i = 0; i < THOREQ_NUM_SECTIONS; i++) {
        const struct biquad *q = &c->bq[i];
        v2d *z = c->z[i];
        v2d y = q->b0 * x + z[0];
        z[0] = q->b1 * x - q->a1 * y + z[1];
        z[1] = q->b2 * x - q->a2 * y;
        x = y;
    }
    return x;
}

/* Process one stereo frame in place (doubles). */
static inline void process_frame(struct thoreq_ctx *c, double *l, double *r) {
    double dl = *l, dr = *r;
    v2d x = run_cascade(c, (v2d){dl, dr});
    double xl = x[0], xr = x[1];
    /* stereowide.eel: m = (L+R)/2, s = (R-L) * width/2, L = m - s, R = m + s */
    double m = (xl + xr) * 0.5;
    double s = (xr - xl) * (THOREQ_STEREO_WIDTH * 0.5);
    xl = (m - s) * c->post_gain;
    xr = (m + s) * c->post_gain;
    /* JamesDSP output limiter */
    double peak = fmax(fabs(xl), fabs(xr));
    if (peak < c->lim_threshold)
        peak = c->lim_threshold;
    if (peak > c->lim_env)
        c->lim_env = peak;
    else
        c->lim_env = peak + c->lim_rel_coef * (c->lim_env - peak);
    double g = c->lim_threshold / c->lim_env;
    xl *= g;
    xr *= g;
    if (c->mix < 1.0) {
        *l = dl + (xl - dl) * c->mix;
        *r = dr + (xr - dr) * c->mix;
    } else {
        *l = xl;
        *r = xr;
    }
}

static void flush_denormals(struct thoreq_ctx *c) {
    for (int i = 0; i < THOREQ_NUM_SECTIONS; i++)
        for (int k = 0; k < 2; k++)
            for (int ch = 0; ch < 2; ch++)
                if (fabs(c->z[i][k][ch]) < DENORMAL_FLUSH)
                    c->z[i][k][ch] = 0.0;
}

static int32_t thoreq_process(effect_handle_t self, audio_buffer_t *in, audio_buffer_t *out) {
    struct thoreq_ctx *c = (struct thoreq_ctx *)self;
    if (c == NULL || in == NULL || out == NULL || in->raw == NULL || out->raw == NULL ||
        in->frameCount != out->frameCount || !c->configured)
        return -EINVAL;
    size_t n = in->frameCount;
    bool accumulate = c->config.outputCfg.accessMode == EFFECT_BUFFER_ACCESS_ACCUMULATE;
    bool is_float = c->config.inputCfg.format == AUDIO_FORMAT_PCM_FLOAT;

    poll_property(c, n);
    bool target_on = c->enabled && c->user_on && c->on_speaker;
    bool active = target_on || c->mix > 0.0;

    if (!active) {
        if (!c->enabled)
            return -ENODATA; /* tells the framework the effect is fully off */
        /* user bypass: pass through untouched */
        if (in->raw != out->raw || accumulate) {
            size_t samples = n * 2;
            if (is_float) {
                for (size_t i = 0; i < samples; i++)
                    out->f32[i] = accumulate ? out->f32[i] + in->f32[i] : in->f32[i];
            } else {
                for (size_t i = 0; i < samples; i++) {
                    int32_t v = accumulate ? out->s16[i] + in->s16[i] : in->s16[i];
                    out->s16[i] = (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
                }
            }
        }
        return 0;
    }

    if (target_on && c->mix == 0.0)
        reset_state(c); /* fresh start after bypass */

    for (size_t i = 0; i < n; i++) {
        if (target_on) {
            if (c->mix < 1.0)
                c->mix = fmin(1.0, c->mix + c->mix_step);
        } else {
            c->mix = fmax(0.0, c->mix - c->mix_step);
        }
        double l, r;
        if (is_float) {
            l = in->f32[2 * i];
            r = in->f32[2 * i + 1];
        } else {
            l = in->s16[2 * i] * (1.0 / 32768.0);
            r = in->s16[2 * i + 1] * (1.0 / 32768.0);
        }
        process_frame(c, &l, &r);
        if (is_float) {
            if (accumulate) {
                out->f32[2 * i] += (float)l;
                out->f32[2 * i + 1] += (float)r;
            } else {
                out->f32[2 * i] = (float)l;
                out->f32[2 * i + 1] = (float)r;
            }
        } else {
            double a = l * 32768.0, b = r * 32768.0;
            if (accumulate) {
                a += out->s16[2 * i];
                b += out->s16[2 * i + 1];
            }
            a = a > 32767.0 ? 32767.0 : (a < -32768.0 ? -32768.0 : a);
            b = b > 32767.0 ? 32767.0 : (b < -32768.0 ? -32768.0 : b);
            out->s16[2 * i] = (int16_t)lrint(a);
            out->s16[2 * i + 1] = (int16_t)lrint(b);
        }
    }
    flush_denormals(c);
    return 0;
}

static int config_ok(const effect_config_t *cfg) {
    const buffer_config_t *i = &cfg->inputCfg, *o = &cfg->outputCfg;
    if (i->samplingRate == 0 || i->samplingRate != o->samplingRate)
        return 0;
    if (i->channels != AUDIO_CHANNEL_OUT_STEREO || o->channels != AUDIO_CHANNEL_OUT_STEREO)
        return 0;
    if (i->format != o->format)
        return 0;
    if (i->format != AUDIO_FORMAT_PCM_FLOAT && i->format != AUDIO_FORMAT_PCM_16_BIT)
        return 0;
    if (o->accessMode != EFFECT_BUFFER_ACCESS_WRITE &&
        o->accessMode != EFFECT_BUFFER_ACCESS_ACCUMULATE)
        return 0;
    return 1;
}

static int reply_int(uint32_t *replySize, void *pReplyData, int32_t value) {
    if (replySize == NULL || pReplyData == NULL || *replySize < sizeof(int32_t))
        return -EINVAL;
    *(int32_t *)pReplyData = value;
    *replySize = sizeof(int32_t);
    return 0;
}

/* True if the output goes only to the built-in speaker. */
static bool speaker_only(uint32_t dev) {
    const uint32_t spk = AUDIO_DEVICE_OUT_SPEAKER | AUDIO_DEVICE_OUT_SPEAKER_SAFE;
    return (dev & AUDIO_DEVICE_BIT_IN) == 0 && (dev & spk) != 0 && (dev & ~spk) == 0;
}

static int32_t thoreq_command(effect_handle_t self, uint32_t cmd, uint32_t cmdSize, void *pCmd,
                              uint32_t *replySize, void *pReply) {
    struct thoreq_ctx *c = (struct thoreq_ctx *)self;
    if (c == NULL)
        return -EINVAL;
    switch (cmd) {
    case EFFECT_CMD_INIT:
        return reply_int(replySize, pReply, 0);
    case EFFECT_CMD_SET_CONFIG: {
        if (pCmd == NULL || cmdSize != sizeof(effect_config_t))
            return -EINVAL;
        const effect_config_t *cfg = (const effect_config_t *)pCmd;
        int32_t st = 0;
        if (config_ok(cfg)) {
            c->config = *cfg;
            c->configured = true;
            setup(c, cfg->inputCfg.samplingRate);
            ALOGI("config: %u Hz, %s", cfg->inputCfg.samplingRate,
                  cfg->inputCfg.format == AUDIO_FORMAT_PCM_FLOAT ? "float" : "int16");
        } else {
            st = -EINVAL;
        }
        return reply_int(replySize, pReply, st);
    }
    case EFFECT_CMD_GET_CONFIG:
        if (replySize == NULL || pReply == NULL || *replySize < sizeof(effect_config_t))
            return -EINVAL;
        memcpy(pReply, &c->config, sizeof(effect_config_t));
        *replySize = sizeof(effect_config_t);
        return 0;
    case EFFECT_CMD_RESET:
        reset_state(c);
        if (replySize != NULL && pReply != NULL)
            return reply_int(replySize, pReply, 0);
        return 0;
    case EFFECT_CMD_ENABLE:
        if (!c->enabled)
            c->mix = 0.0; /* fade in */
        c->enabled = true;
        return reply_int(replySize, pReply, 0);
    case EFFECT_CMD_DISABLE:
        c->enabled = false;
        c->mix = 0.0;
        return reply_int(replySize, pReply, 0);
    case EFFECT_CMD_GET_PARAM: {
        /* no parameters: answer with status -EINVAL inside the param struct */
        if (pCmd == NULL || cmdSize < sizeof(effect_param_t) || replySize == NULL ||
            pReply == NULL || *replySize < sizeof(effect_param_t))
            return -EINVAL;
        const effect_param_t *p = (const effect_param_t *)pCmd;
        size_t need = sizeof(effect_param_t) + p->psize;
        if (p->psize > cmdSize - sizeof(effect_param_t) || *replySize < need)
            return -EINVAL;
        memcpy(pReply, pCmd, need);
        effect_param_t *r = (effect_param_t *)pReply;
        r->status = -EINVAL;
        r->vsize = 0;
        *replySize = (uint32_t)need;
        return 0;
    }
    case EFFECT_CMD_SET_PARAM:
        return reply_int(replySize, pReply, -EINVAL);
    case EFFECT_CMD_SET_DEVICE: {
        if (pCmd == NULL || cmdSize < sizeof(uint32_t))
            return -EINVAL;
        uint32_t dev;
        memcpy(&dev, pCmd, sizeof(dev));
        bool spk = speaker_only(dev);
        if (spk != c->on_speaker)
            ALOGI("output device 0x%x: %s", dev, spk ? "speaker, active" : "not speaker, bypass");
        c->on_speaker = spk;
        return 0;
    }
    case EFFECT_CMD_SET_AUDIO_MODE:
    case EFFECT_CMD_SET_INPUT_DEVICE:
    case EFFECT_CMD_SET_AUDIO_SOURCE:
        return 0;
    case EFFECT_CMD_SET_VOLUME:
        /* not a volume controller; leave the volume reply untouched */
        if (replySize != NULL)
            *replySize = 0;
        return 0;
    case EFFECT_CMD_OFFLOAD:
        return reply_int(replySize, pReply, -EINVAL);
    default:
        return -EINVAL;
    }
}

static int32_t thoreq_get_descriptor(effect_handle_t self, effect_descriptor_t *d) {
    if (self == NULL || d == NULL)
        return -EINVAL;
    *d = kDescriptor;
    return 0;
}

static const struct effect_interface_s kInterface = {
    .process = thoreq_process,
    .command = thoreq_command,
    .get_descriptor = thoreq_get_descriptor,
    .process_reverse = NULL,
};

static int32_t lib_create(const effect_uuid_t *uuid, int32_t session, int32_t io,
                          effect_handle_t *handle) {
    (void)session;
    (void)io;
    if (uuid == NULL || handle == NULL || !uuid_eq(uuid, &kImplUuid))
        return -EINVAL;
    struct thoreq_ctx *c = calloc(1, sizeof(*c));
    if (c == NULL)
        return -ENOMEM;
    c->itfe = &kInterface;
    c->user_on = true;
    c->on_speaker = true; /* until the framework tells otherwise */
    c->frames_since_find = (size_t)-1 / 2; /* look up the property on the first call */
    c->release_ms = THOREQ_LIMITER_RELEASE_MS;
    *handle = (effect_handle_t)c;
    ALOGI("created (session %d, io %d)", session, io);
    return 0;
}

static int32_t lib_release(effect_handle_t handle) {
    if (handle == NULL)
        return -EINVAL;
    free(handle);
    return 0;
}

static int32_t lib_get_descriptor(const effect_uuid_t *uuid, effect_descriptor_t *d) {
    if (uuid == NULL || d == NULL || !uuid_eq(uuid, &kImplUuid))
        return -EINVAL;
    *d = kDescriptor;
    return 0;
}

EXPORT audio_effect_library_t AUDIO_EFFECT_LIBRARY_INFO_SYM = {
    .tag = AUDIO_EFFECT_LIBRARY_TAG,
    .version = EFFECT_LIBRARY_API_VERSION,
    .name = "Thor Speaker EQ",
    .implementor = "lucker6",
    .create_effect = lib_create,
    .release_effect = lib_release,
    .get_descriptor = lib_get_descriptor,
};
