/*
 * Minimal subset of the Android audio effect C ABI used by this library.
 *
 * Definitions are copied from AOSP android-13.0.0_r75:
 *   system/media/audio/include/system/audio_effect.h
 *   system/media/audio/include/system/audio_effect-base.h
 *   hardware/libhardware/include/hardware/audio_effect.h
 * (Apache License 2.0). Only what this effect needs is reproduced; the
 * static asserts below pin the LP64 layout the effect HAL expects.
 */
#ifndef THOREQ_EFFECT_API_H
#define THOREQ_EFFECT_API_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t timeLow;
    uint16_t timeMid;
    uint16_t timeHiAndVersion;
    uint16_t clockSeq;
    uint8_t node[6];
} effect_uuid_t;

#define EFFECT_STRING_LEN_MAX 64

typedef struct effect_descriptor_s {
    effect_uuid_t type;
    effect_uuid_t uuid;
    uint32_t apiVersion;
    uint32_t flags;
    uint16_t cpuLoad;
    uint16_t memoryUsage;
    char name[EFFECT_STRING_LEN_MAX];
    char implementor[EFFECT_STRING_LEN_MAX];
} effect_descriptor_t;

enum effect_command_e {
    EFFECT_CMD_INIT,
    EFFECT_CMD_SET_CONFIG,
    EFFECT_CMD_RESET,
    EFFECT_CMD_ENABLE,
    EFFECT_CMD_DISABLE,
    EFFECT_CMD_SET_PARAM,
    EFFECT_CMD_SET_PARAM_DEFERRED,
    EFFECT_CMD_SET_PARAM_COMMIT,
    EFFECT_CMD_GET_PARAM,
    EFFECT_CMD_SET_DEVICE,
    EFFECT_CMD_SET_VOLUME,
    EFFECT_CMD_SET_AUDIO_MODE,
    EFFECT_CMD_SET_CONFIG_REVERSE,
    EFFECT_CMD_SET_INPUT_DEVICE,
    EFFECT_CMD_GET_CONFIG,
    EFFECT_CMD_GET_CONFIG_REVERSE,
    EFFECT_CMD_GET_FEATURE_SUPPORTED_CONFIGS,
    EFFECT_CMD_GET_FEATURE_CONFIG,
    EFFECT_CMD_SET_FEATURE_CONFIG,
    EFFECT_CMD_SET_AUDIO_SOURCE,
    EFFECT_CMD_OFFLOAD,
    EFFECT_CMD_DUMP,
    EFFECT_CMD_FIRST_PROPRIETARY = 0x10000
};

typedef struct audio_buffer_s {
    size_t frameCount;
    union {
        void *raw;
        float *f32;
        int32_t *s32;
        int16_t *s16;
        uint8_t *u8;
    };
} audio_buffer_t;

typedef int32_t (*buffer_function_t)(void *cookie, audio_buffer_t *buffer);

typedef struct buffer_provider_s {
    buffer_function_t getBuffer;
    buffer_function_t releaseBuffer;
    void *cookie;
} buffer_provider_t;

enum {
    EFFECT_CONFIG_BUFFER = 1 << 0,
    EFFECT_CONFIG_SMP_RATE = 1 << 1,
    EFFECT_CONFIG_CHANNELS = 1 << 2,
    EFFECT_CONFIG_FORMAT = 1 << 3,
    EFFECT_CONFIG_ACC_MODE = 1 << 4,
};

typedef struct buffer_config_s {
    audio_buffer_t buffer;
    uint32_t samplingRate;
    uint32_t channels;
    buffer_provider_t bufferProvider;
    uint8_t format;
    uint8_t accessMode;
    uint16_t mask;
} buffer_config_t;

typedef struct effect_config_s {
    buffer_config_t inputCfg;
    buffer_config_t outputCfg;
} effect_config_t;

typedef struct effect_param_s {
    int32_t status;
    uint32_t psize;
    uint32_t vsize;
    char data[];
} effect_param_t;

/* audio_effect-base.h */
#define EFFECT_FLAG_TYPE_POST_PROC 4u
#define EFFECT_FLAG_INSERT_LAST 16u
#define EFFECT_FLAG_DEVICE_IND 512u /* 1 << EFFECT_FLAG_DEVICE_SHIFT (9) */

/* audio-hal-enums.h (android-13.0.0_r75) */
#define AUDIO_DEVICE_BIT_IN 0x80000000u
#define AUDIO_DEVICE_OUT_SPEAKER 0x2u
#define AUDIO_DEVICE_OUT_SPEAKER_SAFE 0x400000u
#define EFFECT_BUFFER_ACCESS_WRITE 0
#define EFFECT_BUFFER_ACCESS_READ 1
#define EFFECT_BUFFER_ACCESS_ACCUMULATE 2

/* audio-base.h / audio-hal-enums.h */
#define AUDIO_FORMAT_PCM_16_BIT 0x1u
#define AUDIO_FORMAT_PCM_FLOAT 0x5u
#define AUDIO_CHANNEL_OUT_STEREO 0x3u

/* hardware/audio_effect.h */
#define EFFECT_MAKE_API_VERSION(M, m) (((M) << 16) | ((m) & 0xFFFF))
#define EFFECT_CONTROL_API_VERSION EFFECT_MAKE_API_VERSION(2, 0)
#define EFFECT_LIBRARY_API_VERSION EFFECT_MAKE_API_VERSION(3, 0)
#define AUDIO_EFFECT_LIBRARY_TAG ((('A') << 24) | (('E') << 16) | (('L') << 8) | ('T'))
#define AUDIO_EFFECT_LIBRARY_INFO_SYM AELI

typedef struct effect_interface_s **effect_handle_t;

struct effect_interface_s {
    int32_t (*process)(effect_handle_t self, audio_buffer_t *inBuffer, audio_buffer_t *outBuffer);
    int32_t (*command)(effect_handle_t self, uint32_t cmdCode, uint32_t cmdSize, void *pCmdData,
                       uint32_t *replySize, void *pReplyData);
    int32_t (*get_descriptor)(effect_handle_t self, effect_descriptor_t *pDescriptor);
    int32_t (*process_reverse)(effect_handle_t self, audio_buffer_t *inBuffer,
                               audio_buffer_t *outBuffer);
};

typedef struct audio_effect_library_s {
    uint32_t tag;
    uint32_t version;
    const char *name;
    const char *implementor;
    int32_t (*create_effect)(const effect_uuid_t *uuid, int32_t sessionId, int32_t ioId,
                             effect_handle_t *pHandle);
    int32_t (*release_effect)(effect_handle_t handle);
    int32_t (*get_descriptor)(const effect_uuid_t *uuid, effect_descriptor_t *pDescriptor);
} audio_effect_library_t;

#if defined(__LP64__)
_Static_assert(sizeof(effect_uuid_t) == 16, "effect_uuid_t");
_Static_assert(sizeof(effect_descriptor_t) == 172, "effect_descriptor_t");
_Static_assert(sizeof(audio_buffer_t) == 16, "audio_buffer_t");
_Static_assert(offsetof(buffer_config_t, format) == 48, "buffer_config_t.format");
_Static_assert(sizeof(buffer_config_t) == 56, "buffer_config_t");
_Static_assert(sizeof(effect_config_t) == 112, "effect_config_t");
_Static_assert(sizeof(audio_effect_library_t) == 48, "audio_effect_library_t");
#endif

#endif /* THOREQ_EFFECT_API_H */
