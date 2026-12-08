/* Exercise installed Dragon cooldown hooks through the original native update. */
#include <TargetConditionals.h>
#include <assert.h>
#include <libkern/OSCacheControl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "runtime.h"
#include "common/cheats.h"

static _Atomic int requested[CHEAT_COUNT];
static _Atomic int available[CHEAT_COUNT];

const _Atomic int *runtime_cheat_switch(int index) {
    return &requested[index];
}

void runtime_cheat_available_set(int index, int value) {
    atomic_store(&available[index], value);
}

int runtime_cheat_enabled(int index) {
    return atomic_load(&available[index]) && atomic_load(&requested[index]);
}

void *runtime_hle_wrap_named(void *fn, const char *name) {
    (void)name;
    return fn;
}

static uint32_t branch(uint64_t pc, uint64_t target) {
    int64_t offset = (int64_t)target - (int64_t)pc;
    assert(!(offset & 3) && offset >= -0x8000000 && offset < 0x8000000);
    return 0x14000000u | ((offset >> 2) & 0x3ffffffu);
}

#define TOTK_GAME_V143 1
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_cooldowns_v143.h"

static unsigned checks;
static unsigned attempts;
static unsigned drops;
static unsigned saves;
static int hasHit = 1;
static int dropType = 1;
static int32_t nowMinute = 1000;
static int32_t savedMinute;
static float nowSecond = 30;
static uint32_t savedHash;
static uint8_t gameData[8];

#define CHECK(test) do { \
    checks++; \
    if (!(test)) { \
        fprintf(stderr, "FAIL %d: %s\n", __LINE__, #test); \
        abort(); \
    } \
} while (0)

static const struct {
    size_t site;
    uint32_t expected;
} hookCalls[] = {
    {0xc3e7c4, 0x9400009c},
    {0xc3e984, 0x9400002c},
    {0x1c6a834, 0x97bf5080},
    {0x1c6a988, 0x97bf502b},
    {0x1c6aa68, 0x97bf4ff3},
    {0x1c6aabc, 0x97bf4fde},
    {0x1c6aadc, 0x97bf4fd6},
    {0x1c6bcb8, 0x97bf4b5f},
    {0x1c6bcd8, 0x97bf4b57},
};

static const size_t guardSites[] = {
    0xc3ea34, 0xc3ea40, 0xc3ea58,
    0x1c6a7c0, 0x1c6a804, 0x1c6a80c, 0x1c6a814,
    0x1c6a848, 0x1c6a84c, 0x1c6a8a8, 0x1c6a8ac,
    0x1c6a990, 0x1c6a9c8, 0x1c6a9d0,
    0x1c6aa70, 0x1c6aaa8, 0x1c6aab0,
    0x1c64fd4, 0xe38f88, 0xe38f8c,
};

static void pointer(void *base, size_t offset, const void *value) {
    memcpy((uint8_t *)base + offset, &value, sizeof value);
}

static void word(void *base, size_t offset, uint32_t value) {
    memcpy((uint8_t *)base + offset, &value, sizeof value);
}

static uint32_t read_word(const void *base, size_t offset) {
    uint32_t value;
    memcpy(&value, (const uint8_t *)base + offset, sizeof value);
    return value;
}

static void bind(Module *module, size_t offset, void *callback) {
    word(module->base, offset, 0x58000050);     /* ldr x16, literal at +8 */
    word(module->base, offset + 4, 0xd61f0200); /* br x16 */
    pointer(module->base, offset + 8, callback);
}

static uint64_t clock_now(void *self) {
    (void)self;
    uint32_t seconds;
    memcpy(&seconds, &nowSecond, sizeof seconds);
    return (uint32_t)nowMinute | ((uint64_t)seconds << 32);
}

static void no_presentation_update(void) {
}

static int no_presentation(void) {
    return 0;
}

static int create_material(void *state, void *record, int *type, void *output) {
    (void)state;
    (void)record;
    (void)output;
    attempts++;
    if (!hasHit) {
        return 0;
    }
    *type = dropType;
    drops++;
    return 1;
}

static int save_timestamp(void *root, int minute, uint32_t hash) {
    CHECK(root == gameData);
    savedHash = hash;
    savedMinute = minute;
    saves++;
    return 1;
}

static void set_timestamp(uint8_t *state, int32_t minute, float seconds) {
    memcpy(state + 0x28, &minute, sizeof minute);
    memcpy(state + 0x2c, &seconds, sizeof seconds);
}

static int32_t timestamp_minute(const uint8_t *state) {
    return (int32_t)read_word(state, 0x28);
}

static float timestamp_seconds(const uint8_t *state) {
    float seconds;
    memcpy(&seconds, state + 0x2c, sizeof seconds);
    return seconds;
}

static void reset_image(Module *module, const uint8_t *original, size_t size) {
    memset(module->base, 0, module->size);
    memcpy(module->base, original, size);
    cheatStubTop = 0;
}

static void check_original_calls(Module *module, size_t changedSite) {
    for (unsigned i = 0; i < sizeof hookCalls / sizeof *hookCalls; i++) {
        uint32_t expected = hookCalls[i].expected;
        if (hookCalls[i].site == changedSite) {
            expected = 0xd503201f;
        }
        CHECK(read_word(module->base, hookCalls[i].site) == expected);
    }
}

int main(int argc, char **argv) {
    CHECK(argc == 2);
    FILE *file = fopen(argv[1], "rb");
    CHECK(file);
    CHECK(fseek(file, 0, SEEK_END) == 0);
    long fileSize = ftell(file);
    CHECK(fileSize > 0);
    size_t size = (size_t)fileSize;
    rewind(file);
    uint8_t *original = malloc(size);
    CHECK(original);
    CHECK(fread(original, 1, size, file) == size);
    fclose(file);

    Module module = {
        .name = "offline-dragon-cooldown",
        .file_size = 0x5000000,
        .size = 0x5004000,
        .text_end = 0x2bb9c00,
        .patch_off = 0x4800000,
    };
    CHECK(size < module.patch_off);
    module.base = mmap(NULL, module.size, PROT_READ | PROT_WRITE | PROT_EXEC,
                       MAP_PRIVATE | MAP_ANON | MAP_JIT, -1, 0);
    CHECK(module.base != MAP_FAILED);
    pthread_jit_write_protect_np(0);
    reset_image(&module, original, size);
    cheats_master_sword_recharge_install(&module);
    cheats_dragon_cooldown_install(&module);
    CHECK(atomic_load(&available[CHEAT_MASTER_SWORD_RECHARGE]));
    CHECK(atomic_load(&available[CHEAT_DRAGON_COOLDOWN]));
    CHECK(!runtime_cheat_enabled(CHEAT_DRAGON_COOLDOWN));
    CHECK(!runtime_cheat_enabled(CHEAT_MASTER_SWORD_RECHARGE));
    for (unsigned i = 0; i < sizeof hookCalls / sizeof *hookCalls; i++) {
        CHECK(read_word(module.base, hookCalls[i].site) != hookCalls[i].expected);
    }
    CHECK(!memcmp(module.base + 0xc3ea34, original + 0xc3ea34, 0x64));
    CHECK(read_word(module.base, 0x1c64fd4) == 0x97bf6698);
    CHECK(read_word(module.base, 0x1c6b114) == 0x94000318);

    /* Keep the original update, ready gate, remaining-time and packed-time helpers.
       Only actor creation, presentation, clock and GameData boundaries are mocked. */
    bind(&module, 0x1c6b0dc, create_material);
    bind(&module, 0x224d94, no_presentation_update);
    bind(&module, 0xc32658, no_presentation_update);
    bind(&module, 0x1c6b8d8, no_presentation);
    bind(&module, 0x1c6bab0, no_presentation_update);
    bind(&module, 0x2ab3acc, save_timestamp);
    uint8_t service[0xe0] = {0};
    uint8_t clock[8] = {0};
    uintptr_t clockVtable[7] = {0};
    clockVtable[6] = (uintptr_t)clock_now;
    pointer(clock, 0, clockVtable);
    pointer(service, 0xd0, clock);
    void *servicePointer = service;
    void *root = gameData;
    pointer(module.base, 0x395dc20, &servicePointer);
    pointer(module.base, 0x3a83968, service);
    pointer(module.base, 0x395dff0, &root);
    sys_icache_invalidate(module.base, module.size);
    pthread_jit_write_protect_np(1);

    uint8_t parameter[0xa8] = {0};
    uint8_t parameterCopy[sizeof parameter];
    uint8_t state[0x1a00] = {0};
    word(parameter, 0x98, 600);
    parameter[0x9c] = 1;
    parameter[0x9d] = 1;
    pointer(state, 0x18, parameter);
    void (*tick)(void *, const float *) = (void *)(module.base + 0x1c6a7c0);
    const int32_t *(*originalInterval)(void *) = (void *)(module.base + 0xc3ea34);
    float distance = 10;
    /* Fire, Ice, Electric and harvestable Light Dragon. The original actor data
       has separate hashes but the same native ItemDropSetting implementation. */
    const uint32_t hashes[] = {2963196182u, 4253632112u, 1352849821u, 304836076u};
    const float secondCases[] = {0, 30, 59};
    for (unsigned dragon = 0; dragon < sizeof hashes / sizeof *hashes; dragon++) {
        for (dropType = 1; dropType <= 4; dropType++) {
            for (unsigned secondCase = 0; secondCase < sizeof secondCases / sizeof *secondCases; secondCase++) {
                nowMinute = 1000;
                nowSecond = secondCases[secondCase];
                word(parameter, 0x94, hashes[dragon]);
                memcpy(parameterCopy, parameter, sizeof parameter);
                attempts = drops = saves = 0;
                atomic_store(&requested[CHEAT_DRAGON_COOLDOWN], 0);
                set_timestamp(state, nowMinute + 600, nowSecond);
                tick(state, &distance);
                CHECK(!attempts && !drops && !saves);
                CHECK(timestamp_minute(state) == nowMinute + 600);
                CHECK(originalInterval(parameter) == (const int32_t *)(parameter + 0x98));
                CHECK(cheats_dragon_interval(parameter) == originalInterval(parameter));

                /* One native game minute is about one real second. Enabling
                   clamps an existing long wait; time must still advance. */
                atomic_store(&requested[CHEAT_DRAGON_COOLDOWN], 1);
                tick(state, &distance);
                CHECK(!attempts && !drops && !saves);
                CHECK(timestamp_minute(state) == nowMinute + 1);
                CHECK(timestamp_seconds(state) == nowSecond);
                CHECK(*cheats_dragon_interval(parameter) == 1);
                CHECK(*originalInterval(parameter) == 600);
                for (unsigned frame = 0; frame < 5; frame++) {
                    tick(state, &distance);
                    CHECK(!attempts && !drops && !saves);
                }

                nowMinute++;
                tick(state, &distance);
                CHECK(attempts == 1 && drops == 1 && saves == 1);
                CHECK(savedHash == hashes[dragon] && savedMinute == nowMinute + 1);
                CHECK(timestamp_minute(state) == nowMinute + 1);
                CHECK(timestamp_seconds(state) == nowSecond);
                for (unsigned frame = 0; frame < 5; frame++) {
                    tick(state, &distance);
                    CHECK(attempts == 1 && drops == 1 && saves == 1);
                }
                nowMinute++;
                tick(state, &distance);
                CHECK(attempts == 2 && drops == 2 && saves == 2);
                CHECK(timestamp_minute(state) == nowMinute + 1);
                CHECK(timestamp_seconds(state) == nowSecond);

                atomic_store(&requested[CHEAT_DRAGON_COOLDOWN], 0);
                tick(state, &distance);
                CHECK(attempts == 2 && drops == 2 && saves == 2);
                nowMinute++;
                tick(state, &distance);
                CHECK(attempts == 3 && drops == 3 && saves == 3);
                CHECK(timestamp_minute(state) == nowMinute + 600);
                CHECK(timestamp_seconds(state) == nowSecond);
                tick(state, &distance);
                CHECK(attempts == 3 && drops == 3 && saves == 3);
                CHECK(!memcmp(parameter, parameterCopy, sizeof parameter));
            }
        }
    }

    atomic_store(&requested[CHEAT_DRAGON_COOLDOWN], 1);
    hasHit = 0;
    attempts = drops = saves = 0;
    set_timestamp(state, nowMinute, nowSecond);
    tick(state, &distance);
    CHECK(attempts == 1 && !drops && !saves);
    CHECK(timestamp_minute(state) == nowMinute);
    hasHit = 1;
    attempts = drops = saves = 0;
    distance = 301;
    set_timestamp(state, nowMinute + 600, nowSecond);
    tick(state, &distance);
    tick(state, &distance);
    CHECK(!attempts && !drops && !saves);
    CHECK(timestamp_minute(state) == nowMinute + 1);
    atomic_store(&requested[CHEAT_DRAGON_COOLDOWN], 0);
    set_timestamp(state, nowMinute + 1800, nowSecond);
    tick(state, &distance);
    CHECK(timestamp_minute(state) == nowMinute + 600);
    CHECK(!attempts && !drops && !saves);
    CHECK(read_word(module.base, 0x1c64fd4) == 0x97bf6698);
    CHECK(read_word(module.base, 0x1c6b114) == 0x94000318);
    CHECK(read_word(module.base, 0xe38f88) == 0x52804b08);
    CHECK(read_word(module.base, 0xe38f8c) == 0x29137c08);

    /* A requested feature stays inactive if its native installation is unavailable. */
    atomic_store(&requested[CHEAT_DRAGON_COOLDOWN], 1);
    atomic_store(&available[CHEAT_DRAGON_COOLDOWN], 0);
    CHECK(!runtime_cheat_enabled(CHEAT_DRAGON_COOLDOWN));
    CHECK(cheats_dragon_interval(parameter) == originalInterval(parameter));

    pthread_jit_write_protect_np(0);
    for (unsigned i = 0; i < sizeof guardSites / sizeof *guardSites; i++) {
        reset_image(&module, original, size);
        word(module.base, guardSites[i], 0xd503201f);
        cheats_dragon_cooldown_install(&module);
        CHECK(!atomic_load(&available[CHEAT_DRAGON_COOLDOWN]));
        check_original_calls(&module, SIZE_MAX);
        CHECK(read_word(module.base, guardSites[i]) == 0xd503201f);
        CHECK(cheatStubTop == 0);
    }
    for (unsigned i = 0; i < sizeof hookCalls / sizeof *hookCalls; i++) {
        reset_image(&module, original, size);
        word(module.base, hookCalls[i].site, 0xd503201f);
        cheats_dragon_cooldown_install(&module);
        CHECK(!atomic_load(&available[CHEAT_DRAGON_COOLDOWN]));
        check_original_calls(&module, hookCalls[i].site);
        CHECK(cheatStubTop == 0);
    }

    reset_image(&module, original, size);
    uint64_t textEnd = module.text_end;
    module.text_end = 0xc3ea34;
    cheats_dragon_cooldown_install(&module);
    CHECK(!atomic_load(&available[CHEAT_DRAGON_COOLDOWN]));
    check_original_calls(&module, SIZE_MAX);
    module.text_end = textEnd;

    /* Reserve all nine veneers together: insufficient space or a nonzero byte
       anywhere in that block must leave every call site untouched. */
    reset_image(&module, original, size);
    cheatStubTop = module.patch_off + sizeof hookCalls / sizeof *hookCalls * 32 - 16;
    uint64_t exhaustedTop = cheatStubTop;
    cheats_dragon_cooldown_install(&module);
    CHECK(!atomic_load(&available[CHEAT_DRAGON_COOLDOWN]));
    CHECK(cheatStubTop == exhaustedTop);
    check_original_calls(&module, SIZE_MAX);

    reset_image(&module, original, size);
    uint64_t poolTop = (((module.file_size + 0x3fff) & ~0x3fffULL) - 128) & ~15ULL;
    uint64_t blockedByte = poolTop - sizeof hookCalls / sizeof *hookCalls * 32 + 128;
    module.base[blockedByte] = 1;
    cheats_dragon_cooldown_install(&module);
    CHECK(!atomic_load(&available[CHEAT_DRAGON_COOLDOWN]));
    CHECK(cheatStubTop == poolTop);
    CHECK(module.base[blockedByte] == 1);
    check_original_calls(&module, SIZE_MAX);
    CHECK(!cheat_hook_call(&module, 0, 0, NULL, NULL, 0));

    free(original);
    munmap(module.base, module.size);
    printf("PASS: %u Dragon cooldown checks; installed native update, four dragons and drop types, "
           "one-minute clamp, same-time suppression, elapsed-time rearm, off/on/off, packed-time carry, distance and hit gates, "
           "unchanged params/serializer, guard failures and atomic allocation failure.\n", checks);
    return 0;
}
