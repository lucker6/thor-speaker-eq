/*
 * Host test for effect/thor_eq.c (built with tests/stubs instead of bionic).
 * Build: cc -O2 -std=c11 -Wall -Wextra -Werror -Itests/stubs -Ieffect tests/host_test.c -lm
 */
#include "../effect/thor_eq.c"
#include "expected.h"

#include <stdio.h>

struct prop_info stub_prop = {THOREQ_PROP, "", 0, 0};
struct prop_info stub_prop2 = {THOREQ_RELEASE_PROP, "", 0, 0};
int stub_find_calls = 0;

static int failures = 0;
#define CHECK(cond, ...)                                                                           \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            failures++;                                                                            \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);                                            \
            printf(__VA_ARGS__);                                                                   \
            printf("\n");                                                                          \
        }                                                                                          \
    } while (0)

static const effect_uuid_t kImpl = {
    0xa02b4c79, 0x197e, 0x4a65, 0xad91, {0x46, 0xaf, 0x64, 0x28, 0x89, 0xd9}};

static effect_handle_t make(uint32_t rate, uint8_t format, uint8_t access) {
    effect_handle_t h = NULL;
    CHECK(AELI.create_effect(&kImpl, 0, 0, &h) == 0 && h != NULL, "create");
    effect_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.inputCfg.samplingRate = cfg.outputCfg.samplingRate = rate;
    cfg.inputCfg.channels = cfg.outputCfg.channels = AUDIO_CHANNEL_OUT_STEREO;
    cfg.inputCfg.format = cfg.outputCfg.format = format;
    cfg.inputCfg.accessMode = EFFECT_BUFFER_ACCESS_READ;
    cfg.outputCfg.accessMode = access;
    int32_t reply = 1;
    uint32_t rs = sizeof(reply);
    CHECK((*h)->command(h, EFFECT_CMD_INIT, 0, NULL, &rs, &reply) == 0 && reply == 0, "init");
    rs = sizeof(reply);
    CHECK((*h)->command(h, EFFECT_CMD_SET_CONFIG, sizeof(cfg), &cfg, &rs, &reply) == 0 &&
              reply == 0,
          "set_config");
    rs = sizeof(reply);
    CHECK((*h)->command(h, EFFECT_CMD_ENABLE, 0, NULL, &rs, &reply) == 0 && reply == 0, "enable");
    return h;
}

/* stereo float sine through the effect in 240-frame blocks; returns gain dB of channel 0 */
static double sine_gain_db(effect_handle_t h, double rate, double f, double ampl, double ampr) {
    enum { B = 240 };
    float buf[2 * B];
    /* settle 0.6 s, then measure over a whole number of periods */
    size_t skip = (size_t)(rate * 0.6);
    size_t period_frames = (size_t)(rate / f * ceil(0.4 * f));
    size_t total = skip + ((period_frames + B - 1) / B) * B;
    double ein = 0, eout = 0;
    for (size_t pos = 0; pos < total; pos += B) {
        for (int i = 0; i < B; i++) {
            double v = sin(2 * M_PI * f * (double)(pos + (size_t)i) / rate);
            buf[2 * i] = (float)(ampl * v);
            buf[2 * i + 1] = (float)(ampr * v);
        }
        float in0[B];
        for (int i = 0; i < B; i++)
            in0[i] = buf[2 * i];
        audio_buffer_t ab = {.frameCount = B, .f32 = buf};
        (*h)->process(h, &ab, &ab);
        if (pos >= skip)
            for (int i = 0; i < B; i++) {
                ein += (double)in0[i] * in0[i];
                eout += (double)buf[2 * i] * buf[2 * i];
            }
    }
    return 10 * log10(eout / ein);
}

static void test_library(void) {
    CHECK(AELI.tag == AUDIO_EFFECT_LIBRARY_TAG, "tag");
    CHECK(AELI.version == EFFECT_LIBRARY_API_VERSION, "version");
    effect_descriptor_t d;
    CHECK(AELI.get_descriptor(&kImpl, &d) == 0, "get_descriptor");
    CHECK((d.flags & 7u) == EFFECT_FLAG_TYPE_POST_PROC, "post proc type");
    CHECK((d.flags & 0xe00u) == EFFECT_FLAG_DEVICE_IND, "device indication flag");
    effect_uuid_t other = kImpl;
    other.timeLow ^= 1;
    effect_handle_t h = NULL;
    CHECK(AELI.create_effect(&other, 0, 0, &h) == -EINVAL, "reject foreign uuid");
}

static void test_config_reject(void) {
    effect_handle_t h = NULL;
    AELI.create_effect(&kImpl, 0, 0, &h);
    effect_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.inputCfg.samplingRate = cfg.outputCfg.samplingRate = 48000;
    cfg.inputCfg.channels = cfg.outputCfg.channels = 0x1; /* mono */
    cfg.inputCfg.format = cfg.outputCfg.format = AUDIO_FORMAT_PCM_FLOAT;
    int32_t reply = 0;
    uint32_t rs = sizeof(reply);
    (*h)->command(h, EFFECT_CMD_SET_CONFIG, sizeof(cfg), &cfg, &rs, &reply);
    CHECK(reply == -EINVAL, "mono must be rejected");
    AELI.release_effect(h);
}

static void test_response(double rate, int col) {
    double worst_fit = 0, worst_tgt = 0;
    for (int k = 0; k < EXPECTED_POINTS; k++) {
        double f = kExpected[k][0];
        if (f >= 0.45 * rate)
            continue;
        effect_handle_t h = make((uint32_t)rate, AUDIO_FORMAT_PCM_FLOAT, EFFECT_BUFFER_ACCESS_WRITE);
        double g = sine_gain_db(h, rate, f, 0.01, 0.01) - THOREQ_POST_GAIN_DB;
        AELI.release_effect(h);
        double dfit = fabs(g - kExpected[k][col]);
        double dtgt = fabs(g - kExpected[k][1]);
        double lim = (f >= 100 && f <= 16000) ? 1.0 : 2.1;
        double fit_lim = f >= 60 ? 0.05 : 0.1; /* low tones: measurement window limited */
        CHECK(dfit < fit_lim, "%.0f Hz @%.0f: %.3f dB vs cascade %.3f", f, rate, g,
              kExpected[k][col]);
        CHECK(dtgt < lim, "%.0f Hz @%.0f: %.3f dB vs JamesDSP %.3f", f, rate, g, kExpected[k][1]);
        if (dfit > worst_fit)
            worst_fit = dfit;
        if (f >= 100 && f <= 16000 && dtgt > worst_tgt)
            worst_tgt = dtgt;
    }
    printf("response @%.0f Hz: max |measured-cascade| %.3f dB, max |measured-JamesDSP| "
           "(100 Hz-16 kHz) %.3f dB\n",
           rate, worst_fit, worst_tgt);
}

static void test_widener(void) {
    effect_handle_t h = make(48000, AUDIO_FORMAT_PCM_FLOAT, EFFECT_BUFFER_ACCESS_WRITE);
    enum { B = 480 };
    float buf[2 * B];
    double el = 0, er = 0, cross = 0;
    for (int blk = 0; blk < 100; blk++) {
        for (int i = 0; i < B; i++) {
            buf[2 * i] = (float)(0.005 * sin(2 * M_PI * 1000.0 * (blk * B + i) / 48000.0));
            buf[2 * i + 1] = 0.0f;
        }
        audio_buffer_t ab = {.frameCount = B, .f32 = buf};
        (*h)->process(h, &ab, &ab);
        if (blk > 50)
            for (int i = 0; i < B; i++) {
                el += (double)buf[2 * i] * buf[2 * i];
                er += (double)buf[2 * i + 1] * buf[2 * i + 1];
                cross += (double)buf[2 * i] * buf[2 * i + 1];
            }
    }
    double ratio = sqrt(er / el);
    CHECK(fabs(ratio - 1.0 / 3.0) < 1e-3, "widener |R|/|L| %.4f, expected 1/3", ratio);
    CHECK(cross < 0, "widener: R must be inverted relative to L");
    AELI.release_effect(h);
}

static void test_limiter(void) {
    effect_handle_t h = make(48000, AUDIO_FORMAT_PCM_FLOAT, EFFECT_BUFFER_ACCESS_WRITE);
    enum { B = 480 };
    float buf[2 * B];
    double peak = 0, thr = pow(10.0, THOREQ_LIMITER_THRESHOLD_DB / 20.0);
    for (int blk = 0; blk < 200; blk++) {
        for (int i = 0; i < B; i++) {
            float v = (float)(0.9 * sin(2 * M_PI * 10000.0 * (blk * B + i) / 48000.0));
            buf[2 * i] = v;
            buf[2 * i + 1] = v;
        }
        audio_buffer_t ab = {.frameCount = B, .f32 = buf};
        (*h)->process(h, &ab, &ab);
        for (int i = 0; i < 2 * B; i++)
            if (fabs(buf[i]) > peak)
                peak = fabs(buf[i]);
    }
    CHECK(peak <= thr + 1e-6, "limiter peak %.6f > threshold %.6f", peak, thr);
    printf("limiter: peak %.5f (threshold %.5f)\n", peak, thr);
    AELI.release_effect(h);
}

static void test_property_and_bypass(void) {
    stub_prop.exists = 0;
    stub_find_calls = 0;
    effect_handle_t h = make(48000, AUDIO_FORMAT_PCM_FLOAT, EFFECT_BUFFER_ACCESS_WRITE);
    enum { B = 480 }; /* 10 ms */
    float buf[2 * B], ref[2 * B];
    for (int blk = 0; blk < 200; blk++) { /* 2 s, property absent */
        for (int i = 0; i < 2 * B; i++)
            buf[i] = 0.001f;
        audio_buffer_t ab = {.frameCount = B, .f32 = buf};
        (*h)->process(h, &ab, &ab);
    }
    CHECK(stub_find_calls >= 2 && stub_find_calls <= 3, "find calls %d over 2 s", stub_find_calls);
    /* switch off */
    stub_prop.exists = 1;
    strcpy(stub_prop.value, "0");
    stub_prop.serial += 2;
    for (int blk = 0; blk < 150; blk++) { /* > 1 s find interval + 20 ms fade */
        for (int i = 0; i < 2 * B; i++)
            ref[i] = buf[i] = (float)(0.3 * sin(0.01 * (blk * 2 * B + i)));
        audio_buffer_t ab = {.frameCount = B, .f32 = buf};
        (*h)->process(h, &ab, &ab);
    }
    CHECK(memcmp(buf, ref, sizeof(buf)) == 0, "bypass must be bit-exact");
    struct thoreq_ctx *c = (struct thoreq_ctx *)h;
    CHECK(!c->user_on && c->mix == 0.0, "state after off: user_on %d mix %f", c->user_on, c->mix);
    /* switch on again */
    strcpy(stub_prop.value, "1");
    stub_prop.serial += 2;
    for (int blk = 0; blk < 10; blk++) { /* 50 ms read interval + 20 ms fade */
        audio_buffer_t ab = {.frameCount = B, .f32 = buf};
        (*h)->process(h, &ab, &ab);
    }
    CHECK(c->user_on && c->mix == 1.0, "state after on: user_on %d mix %f", c->user_on, c->mix);
    /* framework disable -> -ENODATA */
    int32_t reply;
    uint32_t rs = sizeof(reply);
    (*h)->command(h, EFFECT_CMD_DISABLE, 0, NULL, &rs, &reply);
    audio_buffer_t ab = {.frameCount = B, .f32 = buf};
    CHECK((*h)->process(h, &ab, &ab) == -ENODATA, "disabled process must return -ENODATA");
    AELI.release_effect(h);
    stub_prop.exists = 0;
}

static void run_blocks(effect_handle_t h, int blocks) {
    enum { B = 480 };
    float buf[2 * B];
    for (int blk = 0; blk < blocks; blk++) {
        for (int i = 0; i < 2 * B; i++)
            buf[i] = (float)(0.3 * sin(0.01 * (blk * 2 * B + i)));
        audio_buffer_t ab = {.frameCount = B, .f32 = buf};
        (*h)->process(h, &ab, &ab);
    }
}

static void test_release_override(void) {
    stub_prop.exists = 1;
    strcpy(stub_prop.value, "1");
    stub_prop.serial += 2;
    effect_handle_t h = make(48000, AUDIO_FORMAT_PCM_FLOAT, EFFECT_BUFFER_ACCESS_WRITE);
    struct thoreq_ctx *c = (struct thoreq_ctx *)h;
    double def = c->lim_rel_coef;
    stub_prop2.exists = 1;
    CHECK(c->release_ms == 60.0, "default release %f ms, want 60", c->release_ms);
    strcpy(stub_prop2.value, "500");
    stub_prop2.serial += 2;
    run_blocks(h, 150); /* > 1 s lookup interval */
    CHECK(c->release_ms == 500.0, "release %f ms, want 500", c->release_ms);
    CHECK(fabs(c->lim_rel_coef - exp(-1000.0 / (500.0 * 48000.0))) < 1e-15, "coef for 500 ms");
    strcpy(stub_prop2.value, "abc"); /* invalid -> default */
    stub_prop2.serial += 2;
    run_blocks(h, 10);
    CHECK(c->release_ms == THOREQ_LIMITER_RELEASE_MS && c->lim_rel_coef == def,
          "invalid value must restore the default, got %f ms", c->release_ms);
    printf("limiter release override: OK\n");
    AELI.release_effect(h);
    stub_prop2.exists = 0;
    stub_prop.exists = 0;
}

static void set_device(effect_handle_t h, uint32_t dev) {
    int32_t reply = 0;
    uint32_t rs = sizeof(reply);
    CHECK((*h)->command(h, EFFECT_CMD_SET_DEVICE, sizeof(dev), &dev, &rs, &reply) == 0,
          "set_device 0x%x", dev);
}

/* run 100 ms of a sine; returns 1 if output == input bit-exactly in the last block */
static int passes_through(effect_handle_t h) {
    enum { B = 480 };
    float buf[2 * B], ref[2 * B];
    int same = 0;
    for (int blk = 0; blk < 10; blk++) {
        for (int i = 0; i < 2 * B; i++)
            ref[i] = buf[i] = (float)(0.3 * sin(0.01 * (blk * 2 * B + i)));
        audio_buffer_t ab = {.frameCount = B, .f32 = buf};
        (*h)->process(h, &ab, &ab);
        same = memcmp(buf, ref, sizeof(buf)) == 0;
    }
    return same;
}

static void test_device_gate(void) {
    effect_handle_t h = make(48000, AUDIO_FORMAT_PCM_FLOAT, EFFECT_BUFFER_ACCESS_WRITE);
    struct thoreq_ctx *c = (struct thoreq_ctx *)h;
    CHECK(!passes_through(h) && c->mix == 1.0, "default (before SET_DEVICE) must process");
    const uint32_t bypass_devs[] = {0x4u /* wired headset */, 0x8u /* headphone */,
                                    0x80u /* BT A2DP */, 0x4000u /* USB device */,
                                    0x2u | 0x4u /* speaker + headset */};
    for (size_t k = 0; k < sizeof(bypass_devs) / sizeof(bypass_devs[0]); k++) {
        set_device(h, AUDIO_DEVICE_OUT_SPEAKER);
        CHECK(!passes_through(h), "speaker must process");
        set_device(h, bypass_devs[k]);
        CHECK(passes_through(h) && c->mix == 0.0, "device 0x%x must pass through bit-exact",
              bypass_devs[k]);
    }
    set_device(h, AUDIO_DEVICE_OUT_SPEAKER_SAFE);
    CHECK(!passes_through(h), "speaker_safe must process");
    set_device(h, AUDIO_DEVICE_OUT_SPEAKER | AUDIO_DEVICE_OUT_SPEAKER_SAFE);
    CHECK(!passes_through(h), "speaker|speaker_safe must process");
    CHECK((*h)->command(h, EFFECT_CMD_SET_DEVICE, 0, NULL, NULL, NULL) == -EINVAL,
          "SET_DEVICE without data must fail");
    AELI.release_effect(h);
}

static void test_int16_and_accumulate(void) {
    effect_handle_t hf = make(48000, AUDIO_FORMAT_PCM_FLOAT, EFFECT_BUFFER_ACCESS_WRITE);
    effect_handle_t hi = make(48000, AUDIO_FORMAT_PCM_16_BIT, EFFECT_BUFFER_ACCESS_WRITE);
    effect_handle_t ha = make(48000, AUDIO_FORMAT_PCM_FLOAT, EFFECT_BUFFER_ACCESS_ACCUMULATE);
    enum { B = 480 };
    float fin[2 * B], fout[2 * B], aout[2 * B];
    int16_t sin16[2 * B], sout[2 * B];
    double maxdiff = 0, maxacc = 0;
    for (int blk = 0; blk < 50; blk++) {
        for (int i = 0; i < 2 * B; i++) {
            double v = 0.05 * sin(2 * M_PI * 3000.0 * (blk * B + i / 2) / 48000.0);
            sin16[i] = (int16_t)lrint(v * 32768.0);
            fin[i] = (float)(sin16[i] / 32768.0);
            aout[i] = 0.25f;
        }
        audio_buffer_t a = {.frameCount = B, .f32 = fin}, b = {.frameCount = B, .f32 = fout};
        (*hf)->process(hf, &a, &b);
        audio_buffer_t c = {.frameCount = B, .s16 = sin16}, d = {.frameCount = B, .s16 = sout};
        (*hi)->process(hi, &c, &d);
        audio_buffer_t e = {.frameCount = B, .f32 = aout};
        (*ha)->process(ha, &a, &e);
        for (int i = 0; i < 2 * B; i++) {
            double df = fabs(sout[i] / 32768.0 - fout[i]);
            if (df > maxdiff)
                maxdiff = df;
            double da = fabs((aout[i] - 0.25f) - fout[i]);
            if (da > maxacc)
                maxacc = da;
        }
    }
    CHECK(maxdiff < 2.0 / 32768.0, "int16 vs float max diff %g", maxdiff);
    CHECK(maxacc < 1e-6, "accumulate max diff %g", maxacc);
    AELI.release_effect(hf);
    AELI.release_effect(hi);
    AELI.release_effect(ha);
}

static void test_silence_flush(void) {
    effect_handle_t h = make(48000, AUDIO_FORMAT_PCM_FLOAT, EFFECT_BUFFER_ACCESS_WRITE);
    enum { B = 480 };
    float buf[2 * B];
    for (int i = 0; i < 2 * B; i++)
        buf[i] = 0.5f;
    audio_buffer_t ab = {.frameCount = B, .f32 = buf};
    (*h)->process(h, &ab, &ab);
    for (int blk = 0; blk < 6000; blk++) { /* 60 s of silence */
        memset(buf, 0, sizeof(buf));
        (*h)->process(h, &ab, &ab);
    }
    struct thoreq_ctx *c = (struct thoreq_ctx *)h;
    int nonzero = 0;
    for (int ch = 0; ch < 2; ch++)
        for (int i = 0; i < THOREQ_NUM_SECTIONS; i++)
            for (int k = 0; k < 2; k++)
                nonzero += c->z[i][k][ch] != 0.0;
    CHECK(nonzero == 0, "%d filter states not flushed after 60 s silence", nonzero);
    AELI.release_effect(h);
}

int main(void) {
    test_library();
    test_config_reject();
    test_response(48000.0, 3);
    test_response(44100.0, 2);
    test_widener();
    test_limiter();
    test_property_and_bypass();
    test_release_override();
    test_device_gate();
    test_int16_and_accumulate();
    test_silence_flush();
    printf(failures ? "%d FAILURES\n" : "all tests passed\n", failures);
    return failures != 0;
}
