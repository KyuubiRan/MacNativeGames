/* 1.4.3 ordinary item pickup. Run after PlayerComponent refreshes its interaction context each simulation frame, then
   submit the same native action request as ExecutePlayerCommonDo. No global A repeats or inventory grants.
   Included after cheats_patch_v143.h, before the module's text/data permissions are sealed. */
#include "../common/pickup_assist.h"
#if !TARGET_OS_IPHONE
static void (*pickupPlayerUpdate)(void *);
static void *(*pickupCurrent)(void *, void *, int, int);
static void (*pickupRequest)(void *, unsigned, void *);
static void *(*pickupItemInfo)(void *, const void *);
static int (*pickupCapacity)(void *,const void *,int,void *,int);
static int (*pickupWorldSpawn)(uintptr_t,uintptr_t,uintptr_t,uintptr_t,uintptr_t,uintptr_t,
                              uintptr_t,uintptr_t,uintptr_t,uintptr_t,uintptr_t);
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
#include "pickup_state_v143.h"
/* PouchContentParam::Category, verified against 1.4.3's enum table at main+0x3663d88.
   Key items and special powers may open events; they are deliberately left to a manual press. */
static inline int pickup_category_allowed(unsigned category) {
    return category == 2 || category == 5 || category == 6 || category == 7 || category == 9 || category == 10;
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
#ifdef TOTK_PICKUP_EVENT_ITEM
    if (TOTK_PICKUP_EVENT_ITEM(target)) return 0;
#endif
    unsigned category=pickup_category(target);
    if (pickup_category_allowed(category)) return 1;
    if (category!=8) return 0;
    /* Poes are stockable KeyItems, not equipment or an event interaction. These exact IDs cover
       Poe / Large Poe / Grand Poe (1/5/20). Do not broaden this exception to other key items. */
    const char *name=(const char *)pickup_ptr(target,0x18);
    return name && (!strcmp(name,"MinusRupee_00") || !strcmp(name,"MinusRupee_01") ||
                    !strcmp(name,"MinusRupee_02"));
}
static int pickup_name_has_room(const char *name) {
    void *inventory=pickupInventoryRoot?(void *)*pickupInventoryRoot:NULL;
    if (!inventory||!name||!*name||!pickupCapacity) return 0;
    /* Same one-unit admission query as the game's CanGetPouch. The quantity check resolves bundles,
       observes the installed stack-ceiling patch and applies the world pickup overflow policy. */
    return (pickupCapacity(inventory,&name,1,NULL,0)&1)!=0;
}
static int pickup_within_range(const void *actor,const void *target,int rangeM) {
    if (rangeM==PICKUP_AUTO_RANGE_NATIVE) return 1;
    /* Native Actor::position is X, Y (up), Z, in metres. */
    float origin[3],position[3];
    memcpy(origin,(const uint8_t *)actor+0x2b4,sizeof origin);
    memcpy(position,(const uint8_t *)target+0x2b4,sizeof position);
    float dx=position[0]-origin[0],dy=position[1]-origin[1],dz=position[2]-origin[2];
    float radius=(float)rangeM;
    return dx*dx+dy*dy+dz*dz<=radius*radius;
}
static int pickup_quick_drop(uintptr_t manager,uintptr_t name,uintptr_t pose,uintptr_t context) {
    /* This caller's seven remaining arguments are zero. The native return bit reports whether the actor manager
       accepted the spawn. Obstructed placement and selection for arrow attachment exit before this call. */
    int result=pickupWorldSpawn(manager,name,pose,context,0,0,0,0,0,0,0);
    if (result&1) runtime_pickup_drop_committed();
    return result;
}
static int pickup_current_target(void *receiver,const void *actor,int rangeM) {
    void *slot=pickupCurrent(receiver,NULL,-1,-1);
    uintptr_t client=slot?pickup_ptr(slot,0):0;
    /* Catch=9 is distinct from equipment, NPC conversation, carrying, and investigation. */
    if (!client||!(pickup_half((void *)client,0x20)&1)||pickup_word((void *)client,0x34)!=9) return 0;
    uintptr_t target=pickup_ptr((void *)client,8);
    return target&&(pickup_word((void *)target,0x5a8)&0x10)&&pickup_target_allowed((void *)target)&&
        pickup_within_range(actor,(const void *)target,rangeM)&&
        pickup_name_has_room((const void *)pickup_ptr((const void *)target,0x18));
}
static void pickup_tick(void *receiver) {
    uintptr_t actor = pickup_ptr(receiver, 0x18);
    uintptr_t components = actor ? pickup_ptr((void *)actor, 0x228) : 0;
    uintptr_t player = components ? pickup_ptr((void *)components, 0x3a8) : 0;
    if (!player || pickup_ptr((void *)components,0x128)!=(uintptr_t)receiver) return;
    atomic_fetch_add_explicit(&pickupTicks, 1, memory_order_relaxed);
    int automatic = runtime_pickup_setting(PICKUP_AUTO_ENABLED), hold = runtime_pickup_setting(PICKUP_HOLD_ENABLED);
    if (!automatic&&!hold) return;
    uint64_t now=runtime_now_ns();
#ifdef TOTK_PICKUP_MODAL_READY
    if (!TOTK_PICKUP_MODAL_READY(now)) return;
#endif
    if (!runtime_gamepad_game_input() || !pickup_action_ready((const void *)actor) ||
        (pickup_word((void *)actor, 0x5ac) & 0x40) || (pickup_half(receiver, 0x194) & 0x80)) return;
    /* Items can become Catch targets during placement before the Put debit finishes. Do not submit a request
       while either native held-material list is still non-empty, even if the prompt already became Catch.
       Holding/cancelling alone does not start or refresh the three-second deadline. */
    uintptr_t inventory=pickupInventoryRoot?*pickupInventoryRoot:0;
    if (inventory && (pickup_word((void *)inventory,0x1ad8)||pickup_word((void *)inventory,0x1ce8))) return;
    uint64_t since = runtime_pickup_hold_started();
    /* Placement pauses only automatic pickup. An explicit A hold can still repeat during those three seconds,
       even when both switches are on. Both paths retain the same last-request time and configured cadence. */
    int autoReady=automatic&&now>=runtime_pickup_auto_resume_time();
    if (since != pickupLastSince) { pickupLastSince = since; if(!automatic)pickupLastRepeat = 0; }
    int interval = runtime_pickup_setting(PICKUP_INTERVAL_MS);
    int holdReady=hold&&pickup_repeat_due(now,since,pickupLastRepeat,runtime_pickup_setting(PICKUP_HOLD_MS),interval);
    if (autoReady) {
        if (pickupLastRepeat && (now < pickupLastRepeat || now-pickupLastRepeat < (uint64_t)interval*1000000)) return;
    } else if (!holdReady) return;
    int rangeM=autoReady&&!holdReady?runtime_pickup_setting(PICKUP_AUTO_RANGE_M):PICKUP_AUTO_RANGE_NATIVE;
    unsigned prompt=pickup_word((void *)player,0x118c);
    if (prompt==2&&pickup_current_target(receiver,(const void *)actor,rangeM)) {
#ifdef TOTK_PICKUP_ASSISTED_REQUEST
        if (!TOTK_PICKUP_ASSISTED_REQUEST(receiver,(const void *)actor,rangeM,now)) return;
#else
        pickupRequest(receiver,9,NULL);
#endif
    } else {
#ifdef TOTK_PICKUP_REMOTE_QUEUE
        /* Missing or out-of-range Catch prompts may use the nearest loaded item in the custom radius.
           A physical A hold and the game's other interaction states retain their normal input path. */
        if ((prompt!=0&&prompt!=2)||since||rangeM==PICKUP_AUTO_RANGE_NATIVE||
            !TOTK_PICKUP_REMOTE_QUEUE(receiver,(const void *)actor,rangeM,now)) return;
#else
        return;
#endif
    }
    atomic_fetch_add_explicit(&pickupEligible, 1, memory_order_relaxed);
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
#ifdef TOTK_ESP_TICK
    TOTK_ESP_TICK(player);
#endif
#ifdef TOTK_KILL_AURA_TICK
    TOTK_KILL_AURA_TICK(player);
#endif
#ifdef TOTK_AUTO_BREAK_TICK
    TOTK_AUTO_BREAK_TICK(player);
#endif
}
static void pickup_install_quick_drop(Module *m) {
    static const struct { uint64_t site; uint32_t expected; } guards[] = {
        {0x599670,0xa9ba7bfd},{0x599cc0,0x360019e0},
        {0x20a746c,0x390003ff},{0x20a7470,0xaa1f03e4},{0x20a7474,0xaa1f03e5},
        {0x20a747c,0xaa1f03e6},{0x20a7480,0xaa1f03e7},{0x20a7484,0xa900ffff},
    };
    for (unsigned i=0;i<sizeof guards/sizeof *guards;i++)
        if (guards[i].site+4>m->text_end||pickup_word(m->base,guards[i].site)!=guards[i].expected) return;
    pickupWorldSpawn=(void *)(m->base+0x599670);
    cheat_hook_call(m,0x20a7488,0x9793c87a,(void *)pickup_quick_drop,NULL,0);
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
        {0x20ae25c,0xd10383ff}, /* PouchMgr CanGetPouch admission entry */
        {0x4b3494,0x51018348},{0x4b3498,0x7100d11f},{0x4b34a4,0xd280002a},{0x4b34a8,0xf2a0a00a},
        {0x4b34ac,0x9ac82129},{0x4b34b0,0xf2c0034a},{0x4b34b4,0xf2e0020a},
        {0x4b34bc,0x54000ac1}, /* native action mask -> no interaction prompt */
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
    pickupCapacity=(void *)(m->base+0x20ae25c);
    pickupItemRoot=(uintptr_t *)pickup_ptr(m->base,0x395f900);
    pickupInventoryRoot=(uintptr_t *)(m->base+0x3a81678);
    if (!cheat_hook_call(m,pickupSites[0],0x9401b47f,(void *)pickup_player_update,NULL,0)) return;
    pickup_install_quick_drop(m);
    runtime_pickup_available_set(1);
    fprintf(stderr,"[pickup] 1.4.3 Player simulation interaction update installed; native ordinary Catch action; hold/auto default off\n");
}
#endif
