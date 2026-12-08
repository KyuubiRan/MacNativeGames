#include <TargetConditionals.h>
#include <assert.h>
#include <libkern/OSCacheControl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "runtime.h"
#include "common/cheats.h"

static _Atomic int mode;
static int available;
const _Atomic int *runtime_cheat_switch(int id) {
    assert(id == CHEAT_MASTER_SWORD_STATE);
    return &mode;
}
void runtime_cheat_available_set(int id, int value) {
    assert(id == CHEAT_MASTER_SWORD_STATE);
    available = value;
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
#include "v143/cheats_master_sword_v143.h"

extern int run_selection(void *code, void *node, void *context);
__asm__(".text\n"
        ".p2align 2\n"
        "_run_selection:\n"
        "stp x19, x30, [sp, #-16]!\n"
        "mov x19, x1\n"
        "mov x8, x2\n"
        "blr x0\n"
        "ldp x19, x30, [sp], #16\n"
        "ret\n");

static void put(void *base, size_t offset, uint64_t value) {
    memcpy((uint8_t *)base + offset, &value, sizeof value);
}
static void put_word(Module *m, uint64_t offset, uint32_t word) {
    memcpy(m->base + offset, &word, sizeof word);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    FILE *input = fopen(argv[1], "rb");
    assert(input);
    Module m = {.name = "master-sword-fixture", .file_size = 0x5000000, .size = 0x5000000,
                .text_end = 0x2bb9c00, .patch_off = 0x4800000};
    m.base = mmap(NULL, m.size, PROT_READ | PROT_WRITE | PROT_EXEC,
                  MAP_PRIVATE | MAP_ANON | MAP_JIT, -1, 0);
    assert(m.base != MAP_FAILED);
    const uint64_t select = 0x236b084;
    const uint64_t commit = 0x236b4dc;
    uint8_t native_selection[0x980];
    assert(fseek(input, select, SEEK_SET) == 0);
    assert(fread(native_selection, 1, sizeof native_selection, input) == sizeof native_selection);
    fclose(input);
    pthread_jit_write_protect_np(0);
    memcpy(m.base + select, native_selection, sizeof native_selection);
    assert(!cheat_hook_call(&m, select, 0xf940266a, NULL, NULL, 0));
    put_word(&m, commit, 0xd503201f);
    cheats_master_sword_install(&m);
    assert(!available && !cheatStubTop);
    put_word(&m, commit, 0xb900226a);
    cheats_master_sword_install(&m);
    assert(available && cheatStubTop);
    /* Keep the actual selectors and state store. Return the selected native form before game-world work. */
    put_word(&m, 0x236b0a4, 0xb9402260); /* ldr w0, [x19,#0x20] */
    put_word(&m, 0x236b0a8, 0xd65f03c0); /* ret */
    sys_icache_invalidate(m.base, m.size);
    pthread_jit_write_protect_np(1);

    uint8_t node[0x60] = {0}, context[0x10] = {0}, owner[0x200] = {0}, actor[0x220] = {0};
    uint32_t equipment = 0;
    uint8_t full = 0, half = 0;
    put(node, 0x48, (uintptr_t)&equipment | 3);
    put(node, 0x50, (uintptr_t)&full);
    put(node, 0x58, (uintptr_t)&half);
    put(context, 8, (uintptr_t)owner);
    put(owner, 0x1f8, (uintptr_t)actor);
    const char names[][40] = {"Weapon_Sword_070", "Weapon_Sword_077", "Weapon_Sword_070_ForGrabEvent",
                               "Weapon_Sword_070_Broken", "OtherActor"};
    for (unsigned n = 0; n <= sizeof names / sizeof *names; ++n) {
        const char *name = n < sizeof names / sizeof *names ? names[n] : NULL;
        put(actor, 0x218, (uintptr_t)name);
        for (int selection = 0; selection < 4; ++selection) {
            atomic_store(&mode, selection);
            for (int native = 0; native < 3; ++native) {
                full = native == 2;
                half = native == 1;
                int vanilla = full ? 3 : half ? 2 : 0;
                int expected = n || !selection ? vanilla : selection == 1 ? 0 : selection;
                for (equipment = 0; equipment <= 4; ++equipment) {
                    put(node, 0x20, 0);
                    int form = run_selection(m.base + select, node, context);
                    assert(form == (equipment == 2 ? 1 : expected));
                }
            }
        }
    }
    put(actor, 0x218, (uintptr_t)names[0]);
    equipment = 0;
    half = 1;
    full = 0;
    atomic_store(&mode, 3);
    assert(run_selection(m.base + select, node, context) == 3);
    atomic_store(&mode, 1);
    assert(run_selection(m.base + select, node, context) == 0);
    atomic_store(&mode, 0);
    assert(run_selection(m.base + select, node, context) == 2);
    assert(munmap(m.base, m.size) == 0);
    puts("PASS: Master Sword native form selection, live switching, actor scope and equipment transitions.");
    return 0;
}
