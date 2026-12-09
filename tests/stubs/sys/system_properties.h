/* Host stub for bionic <sys/system_properties.h> (tests only).
 * Same prototypes as bionic (API 26+); two test-controlled properties (find calls are
 * counted for the first one only). */
#ifndef STUB_SYSTEM_PROPERTIES_H
#define STUB_SYSTEM_PROPERTIES_H
#include <stdint.h>
#include <string.h>

typedef struct prop_info prop_info;

struct prop_info {
    char name[96];
    char value[92];
    uint32_t serial;
    int exists;
};

extern struct prop_info stub_prop;
extern struct prop_info stub_prop2;
extern int stub_find_calls;

static inline const prop_info *__system_property_find(const char *name) {
    if (strcmp(name, stub_prop.name) == 0) {
        stub_find_calls++;
        return stub_prop.exists ? &stub_prop : 0;
    }
    if (strcmp(name, stub_prop2.name) == 0 && stub_prop2.exists)
        return &stub_prop2;
    return 0;
}

static inline uint32_t __system_property_serial(const prop_info *pi) {
    return pi->serial;
}

static inline void __system_property_read_callback(
    const prop_info *pi,
    void (*callback)(void *cookie, const char *name, const char *value, uint32_t serial),
    void *cookie) {
    callback(cookie, pi->name, pi->value, pi->serial);
}
#endif
