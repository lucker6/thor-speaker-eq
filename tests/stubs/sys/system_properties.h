/* Host stub for bionic <sys/system_properties.h> (tests only).
 * Same prototypes as bionic (API 26+); one test-controlled property. */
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
extern int stub_find_calls;

static inline const prop_info *__system_property_find(const char *name) {
    stub_find_calls++;
    if (!stub_prop.exists || strcmp(name, stub_prop.name) != 0)
        return 0;
    return &stub_prop;
}

static inline void __system_property_read_callback(
    const prop_info *pi,
    void (*callback)(void *cookie, const char *name, const char *value, uint32_t serial),
    void *cookie) {
    callback(cookie, pi->name, pi->value, pi->serial);
}
#endif
