/* 1.4.3 ordinary item pickup. Run after PlayerComponent refreshes its interaction context each simulation frame, then
   submit the same native action request as ExecutePlayerCommonDo. No global A repeats or inventory grants.
   Included after cheats_patch_v143.h, before the module's text/data permissions are sealed. */
#include "pickup_assist.h"
#if !TARGET_OS_IPHONE
static void (*pickupPlayerUpdate)(void *);
static void *(*pickupCurrent)(void *, void *, int, int);
static void (*pickupRequest)(void *, unsigned, void *);
static void *(*pickupItemInfo)(void *, const void *);
static uintptr_t *pickupItemRoot;
static uintptr_t *pickupInventoryRoot;
static uint64_t pickupLastSince, pickupLastRepeat;
static _Atomic uint64_t pickupTicks, pickupEligible, pickupRequests;
static uintptr_t pickup_ptr(const void *base, size_t offset) {
    uintptr_t value; memcpy(&value, (const uint8_t *)base + offset, sizeof value); return value;
}
static unsigned pickup_word(const void *base, size_t offset) {
    unsigned value; memcpy(&value, (const uint8_t *)base + offset, sizeof value); return value;
}
static unsigned pickup_half(const void *base, size_t offset) {
    uint16_t value; memcpy(&value, (const uint8_t *)base + offset, sizeof value); return value;
}
static unsigned pickup_category(void *target) {
    /* Ordinary items such as meat and growing mushrooms have no PouchContent component at +0x208.
       Resolve their actual PouchActorInfo row, just as the native item acquisition code at +0x20ae2b4 does.
       Actor +0x18 is the SafeString returned by +0x2ae6b18, not a guessed actor-name prefix. */
    uintptr_t root = pickupItemRoot ? *pickupItemRoot : 0;
    uintptr_t table = root ? pickup_ptr((void *)root, 0x60) : 0;
    void *row = table ? pickupItemInfo((void *)table, (uint8_t *)target + 0x18) : NULL;
    const char *category = row ? (const char *)pickup_ptr(row, 0x80) : NULL;
    if (!category) return UINT32_MAX;
    static const char *const names[] = {"Weapon","Bow","Arrow","Shield","Armor","Material","Food",
                                       "SpecialParts","KeyItem","Rupee","Grain","SpecialPower"};
    for (unsigned i=0;i<sizeof names/sizeof *names;i++) if (!strcmp(category,names[i])) return i;
    return UINT32_MAX;
}
static int pickup_target_allowed(void *target) {
    unsigned category=pickup_category(target);
    if (pickup_category_allowed(category)) return 1;
    if (category!=8) return 0;
    /* Poes are stockable KeyItems, not equipment or an event interaction. These exact IDs cover
       Poe / Large Poe / Grand Poe (1/5/20). Do not broaden this exception to other key items. */
    const char *name=(const char *)pickup_ptr(target,0x18);
    return name && (!strcmp(name,"MinusRupee_00") || !strcmp(name,"MinusRupee_01") ||
                    !strcmp(name,"MinusRupee_02"));
}
static void pickup_tick(void *receiver) {
    uintptr_t actor = pickup_ptr(receiver, 0x18);
    uintptr_t components = actor ? pickup_ptr((void *)actor, 0x228) : 0;
    uintptr_t player = components ? pickup_ptr((void *)components, 0x3a8) : 0;
    if (!player || pickup_ptr((void *)components,0x128)!=(uintptr_t)receiver) return;
    atomic_fetch_add_explicit(&pickupTicks, 1, memory_order_relaxed);
    int automatic = runtime_pickup_setting(3), hold = runtime_pickup_setting(0);
    if ((!automatic && !hold) || !runtime_gamepad_game_input() ||
        (pickup_word((void *)actor, 0x5ac) & 0x40) || (pickup_half(receiver, 0x194) & 0x80) ||
        pickup_word((void *)player,0x118c)!=2) return; /* native ordinary-item prompt, not carry/ability context */
    /* Items can become Catch targets during placement before the Put debit finishes. Do not submit a request
       while either native held-material list is still non-empty, even if the prompt already became Catch.
       Holding/cancelling alone does not start or refresh the three-second deadline. */
    uintptr_t inventory=pickupInventoryRoot?*pickupInventoryRoot:0;
    if (inventory && (pickup_word((void *)inventory,0x1ad8)||pickup_word((void *)inventory,0x1ce8))) return;
    uint64_t now = runtime_now_ns(), since = runtime_pickup_hold_started();
    /* Placement pauses only automatic pickup. An explicit A hold can still repeat during those three seconds,
       even when both switches are on. Both paths retain the same last-request time and configured cadence. */
    int autoReady=automatic&&now>=runtime_pickup_auto_resume_time();
    if (since != pickupLastSince) { pickupLastSince = since; if(!automatic)pickupLastRepeat = 0; }
    int interval = runtime_pickup_setting(2);
    if (autoReady) {
        if (pickupLastRepeat && (now < pickupLastRepeat || now-pickupLastRepeat < (uint64_t)interval*1000000)) return;
    } else if (!hold||!pickup_repeat_due(now,since,pickupLastRepeat,runtime_pickup_setting(1),interval)) return;
    void *slot = pickupCurrent(receiver, NULL, -1, -1);
    uintptr_t client = slot ? pickup_ptr(slot,0) : 0;
    if (!client || !(pickup_half((void *)client,0x20)&1)) return;
    /* Captured live in 1.4.3: ordinary meat/mushrooms/arrows=9; weapons/bows/shields=8,
       investigation=10, carryable rocks=4, NPC conversation=1. Only ordinary Catch requests are automated.
       The native getter supplies its current in-range eligible target; no radius or candidate list is expanded. */
    if (pickup_word((void *)client,0x34)!=9) return;
    uintptr_t target=pickup_ptr((void *)client,8);
    if (!target || !(pickup_word((void *)target,0x5a8)&0x10) ||
        !pickup_target_allowed((void *)target)) return;
    atomic_fetch_add_explicit(&pickupEligible, 1, memory_order_relaxed);
    /* Original +0x1b27264 performs the ActorLink/event bookkeeping. The game's item actor still decides whether
       acquisition succeeds and handles inventory limits, pickup effects and actor removal through its normal AI. */
    pickupRequest(receiver,9,NULL);
    pickupLastRepeat=now;
    atomic_fetch_add_explicit(&pickupRequests, 1, memory_order_relaxed);
}
static void pickup_player_update(void *player) {
    pickupPlayerUpdate(player); /* refreshes +0x118c and the native prompt before we inspect it */
    uintptr_t actor = pickup_ptr(player,0x18);
    uintptr_t components = actor ? pickup_ptr((void *)actor,0x228) : 0;
    uintptr_t receiver = components ? pickup_ptr((void *)components,0x128) : 0;
    if (receiver && pickup_ptr((void *)components,0x3a8)==(uintptr_t)player)
        pickup_tick((void *)receiver);
#ifdef TOTK_GAME_EDITORS_TICK
    TOTK_GAME_EDITORS_TICK(player);
#endif
}
static void patch_pickup_assist(Module *m) {
    const uint64_t pickupSites[] = {0x446078};
    static const struct { uint64_t site; uint32_t expected; } guards[] = {
        /* Actor calc (frame-stamped at +0x5b4) -> PlayerComponent calc -> interaction context update.
           A live stack reached Player calc on both sides of this call; unlike the AttentionReceiver lifecycle slot,
           this direct call runs continuously. Keep the original update and its ordering intact. */
        {0x41bb64,0xf94002a8},{0x41bb68,0xb9415516},{0x41bb6c,0xb945b408},
        {0x41dc60,0x9400a0f1},{0x446074,0xaa1303e0},{0x446078,0x9401b47f},{0x44607c,0xaa1303e0},
        {0x4b3274,0xfc190fe8},{0x4b3298,0xf9400c14},{0x4b329c,0x52823188},
        {0x4b32a4,0xf828681f},{0x4b32c4,0x9404bea4},{0x4b3614,0x910a03ff},
        {0x1b27264,0x79432808},{0x1b27268,0x36380048},{0x1b2727c,0x32190108},
        {0x1b27288,0x1a8103e8},{0x1b27290,0xb9010808},{0x1b27314,0x32180108},
        {0x63307c,0xa9be7bfd},{0x6330e8,0xf9400029},
        {0x2ae6b20,0x91006109},{0x2ae6b2c,0x9a890140},
        {0x1b276e4,0xd000fac8},{0x1b276e8,0x9119e108}, /* native PouchMgr singleton main+0x3a81678 */
        {0x20b066c,0xb95ada68},{0x20b06b0,0xb95cea68}, /* the two held-material list counters */
    };
    if (getenv("TOTK_EXPORT_IOS") || 0x3a81680>m->size) return;
    for (unsigned i=0;i<sizeof guards/sizeof *guards;i++) {
        uint32_t word=0;
        if (guards[i].site+4<=m->text_end) memcpy(&word,m->base+guards[i].site,4);
        if (word!=guards[i].expected) return;
    }
    pickupPlayerUpdate=(void *)(m->base+0x4b3274);
    pickupCurrent=(void *)(m->base+0x5e2d54);pickupRequest=(void *)(m->base+0x1b27264);
    pickupItemInfo=(void *)(m->base+0x63307c);
    pickupItemRoot=(uintptr_t *)pickup_ptr(m->base,0x395f900);
    pickupInventoryRoot=(uintptr_t *)(m->base+0x3a81678);
    if (!cheat_hook_call(m,pickupSites[0],0x9401b47f,(void *)pickup_player_update,NULL,0)) return;
    runtime_pickup_available_set(1);
    fprintf(stderr,"[pickup] 1.4.3 Player simulation interaction update installed; native ordinary Catch action; hold/auto default off\n");
}
#endif
