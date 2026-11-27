/* Only the 1.4.3 Mac pickup action's input predicate is extended. The normal HID state, dialog/menu input and every
   other interaction keep their original edge semantics. Included after branch() in game_patches_v143.c. */
#include "pickup_assist.h"
#if !TARGET_OS_IPHONE
static uint64_t pickupLastSince, pickupLastRepeat;
static int pickupLog;
static void *(*pickupCurrent)(void *, void *, int, int);
static void *pickupCategoryMethod;
static uintptr_t pickup_ptr(const void *base, size_t offset) {
    uintptr_t value; memcpy(&value, (const uint8_t *)base + offset, sizeof value); return value;
}
static unsigned pickup_word(const void *base, size_t offset) {
    unsigned value; memcpy(&value, (const uint8_t *)base + offset, sizeof value); return value;
}
/* PouchContent's strong enum return uses the indirect-result register x8, including for a four-byte enum. */
__asm__(".text\n.p2align 2\n_pickup_category_native:\n"
        "stp x29, x30, [sp, #-32]!\nmov x29, sp\nadd x8, sp, #16\nblr x1\n"
        "ldr w0, [sp, #16]\nldp x29, x30, [sp], #32\nret\n");
extern unsigned pickup_category_native(void *pouch_reference, void *method);
static void *pickup_target(void *actor, unsigned *action, unsigned *category) {
    *action = *category = UINT32_MAX;
    uintptr_t components = actor ? pickup_ptr(actor, 0x228) : 0;
    uintptr_t receiver = components ? pickup_ptr((void *)components, 0x128) : 0;
    if (!receiver) return NULL;
    /* AttentionReceiver's own current, eligible DoAction client. This is the same getter that the unmodified
       ExecutePlayerPickUp immediately calls through GetDoActionActorLink, not a nearby-actor search. */
    void *slot = pickupCurrent((void *)receiver, NULL, -1, -1);
    uintptr_t client = slot ? pickup_ptr(slot, 0) : 0;
    uint16_t valid = 0;
    if (!client) return NULL;
    memcpy(&valid, (void *)(client + 0x20), sizeof valid);
    if (!(valid & 1)) return NULL;
    *action = pickup_word((void *)client, 0x34);
    uintptr_t target = pickup_ptr((void *)client, 8);
    if (!target) return NULL;
    components = pickup_ptr((void *)target, 0x228);
    uintptr_t pouch = components ? pickup_ptr((void *)components, 0x208) : 0;
    if (pouch) *category = pickup_category_native(&pouch, pickupCategoryMethod);
    else if (pickup_word((void *)target, 0x5a8) & 0x10) {
        /* Loose arrows use ExecutePlayerPickUp's Actor flag path, without PouchContent. Keep the name check
           as well: other objects with that flag must not acquire an invented pouch category. */
        const char *name = (const char *)pickup_ptr((void *)target, GAME_ACTOR_NAME);
        if (name && !strncmp(name, "Obj_Arrow", 9)) *category = 2;
    }
    return (void *)target;
}
static int pickup_pressed(void *player, unsigned key, void *actor) {
    /* Exactly the original native predicate at main+0x1bcc238. A genuine press always retains its original behavior. */
    uintptr_t bits = pickup_ptr(player, 0x38);
    int pressed = bits && key < 64 ? (int)((pickup_ptr((void *)bits, 0) >> key) & 1) : 0;
    if (key != 4) return pressed;
    /* The native pause-group flag also protects inventory, map, dialogs and cutscene pauses. A genuine press still
       reaches the game's normal handler; a long hold never creates a pickup while the Player is paused. */
    if(!pressed&&(!actor||(pickup_word(actor,0x5ac)&0x40)))return 0;
    uint64_t now = runtime_now_ns(), since = runtime_pickup_hold_started();
    if (since != pickupLastSince) { pickupLastSince = since; pickupLastRepeat = 0; }
    int enabled = runtime_pickup_setting(0);
    /* The mapped HID A hold is the source of truth, including while walking between targets. Do not require
       a second game-side input bit, whose action processing can consume/filter it independently. */
    if (!pressed && (!enabled || !runtime_gamepad_game_input() ||
        !pickup_repeat_due(now, since, pickupLastRepeat, runtime_pickup_setting(1), runtime_pickup_setting(2)))) return 0;
    if (pressed && !pickupLog) return 1;
    unsigned action, category;
    void *target = pickup_target(actor, &action, &category);
    unsigned active = pickup_word(player, 0x118c);
    /* Player's pickup state and AttentionClient's DoAction are separate enums (e.g. pickup state 2 can target
       a loose arrow whose client action is 9). Comparing their numeric values rejected valid pickups. */
    int allowed = target && (active == 1 || active == 2 || active == 29) && pickup_category_allowed(category);
    if (pickupLog && (pressed || allowed)) {
        const char *name = target ? (const char *)pickup_ptr(target, GAME_ACTOR_NAME) : "(none)";
        fprintf(stderr, "[pickup] %s target=%.80s action=%u native-action=%u category=%u eligible=%d\n",
                pressed ? "manual" : "repeat", name ? name : "(unnamed)", action, active, category, allowed);
    }
    if (pressed) return 1;
    if (!allowed) return 0;
    pickupLastRepeat = now;
    return 1;
}
static void patch_pickup_assist(Module *m, uint64_t site, uint32_t original) {
    /* The top 96 bytes already belong to the two camera veneers and VR B2. Reserve the next 32, checking all bytes. */
    uint64_t data = (m->file_size + 0x3fff) & ~0x3fffULL, stub = (data - 128) & ~15ULL;
    uint32_t got; memcpy(&got, m->base + site, 4);
    const uint32_t predicate[] = {0xf9401c08, 0xf9400108, 0x9ac12508, 0x12000100, 0xd65f03c0};
    if (getenv("TOTK_EXPORT_IOS") || got != original || stub < m->patch_off ||
        memcmp(m->base + 0x1bcc238, predicate, sizeof predicate)) return;
    for (unsigned i = 0; i < 32; i++) if (m->base[stub + i]) return;
    uint64_t hook = (uintptr_t)runtime_hle_wrap_named((void *)pickup_pressed, "TOTK 1.4.3 pickup predicate");
    uint32_t code[] = {0xaa1503e2, 0x58000070, 0xd61f0200, 0xd503201f, 0, 0};
    memcpy(code + 4, &hook, 8); memcpy(m->base + stub, code, sizeof code);
    uint32_t call = branch(site, stub) | 0x80000000u;
    memcpy(m->base + site, &call, 4);
    pickupCurrent = (void *)(m->base + 0x5e2d54);
    pickupCategoryMethod = m->base + 0x1fd418; pickupLog = getenv("TOTK_PICKUP_LOG") && atoi(getenv("TOTK_PICKUP_LOG"));
    runtime_pickup_available_set(1);
    fprintf(stderr, "[pickup] 1.4.3 native pickup predicate installed at main+%#llx; default off; HID unchanged\n", (unsigned long long)site);
}
#endif
