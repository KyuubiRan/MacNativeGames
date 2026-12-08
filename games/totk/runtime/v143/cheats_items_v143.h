/* 1.4.3 Mac inventory cheats. Only native consumption sites are changed: no polling, inventory snapshots, grants,
   fixed stock quantities or changes to pickups, shops, upgrades and quest/event removals. All toggles are read live.
   Included after cheats_patch_v143.h, before the main module is sealed executable. */
#include "../common/cheats.h"
#include "../common/pickup_assist.h"
#if !TARGET_OS_IPHONE
typedef void (*CheatCountDelta)(void *, int, void *, uint32_t);
typedef void (*CheatScalarDelta)(void *, int, uint32_t);
typedef void (*CheatRemoveName)(void *, const void *, int, int, uint64_t, int);
typedef void (*CheatRemoveIndex)(void *, uint64_t, int, int, int, uint64_t, int);
static CheatCountDelta cheatItemsCountDelta;
static CheatScalarDelta cheatItemsScalarDelta;
static CheatRemoveName cheatItemsRemoveName;
static CheatRemoveIndex cheatItemsRemoveIndex;
static void *(*cheatItemsPouchInfo)(void *, const void *);
static uintptr_t *cheatItemsPouchRoot;
static uintptr_t *cheatItemsGameDataRoot;
static int (*cheatItemsCategoryCount)(void *, uint64_t);
static int (*cheatItemsEntry)(void *, void *, const void *, uint32_t, int);
static int (*cheatItemsEntryName)(void *, void *, const void *, uint32_t);

/* The debit's callers retain their original pre-debit count for a "last item" branch. When no debit is made, a
   pre-count of 1 must NOT clear the slot's actor name. Adjust just that caller-local branch input, never the stock. */
static void cheat_keep_slot(int *previous) { if (previous && *previous == 1) *previous = 2; }
static void cheat_food_delta(void *data, int delta, void *entry, uint32_t field, int *previous) {
    if (delta < 0 && runtime_cheat_enabled(CHEAT_FOOD)) { cheat_keep_slot(previous); return; }
    cheatItemsCountDelta(data, delta, entry, field);
}
static void cheat_arrow_delta(void *data, int delta, void *entry, uint32_t field) {
    if (delta < 0 && runtime_cheat_enabled(CHEAT_ARROWS)) return;
    cheatItemsCountDelta(data, delta, entry, field);
}
static void cheat_material_delta(void *data, int delta, void *entry, uint32_t field, int *previous) {
    if (delta < 0 && runtime_cheat_enabled(CHEAT_ITEMS)) { cheat_keep_slot(previous); return; }
    cheatItemsCountDelta(data, delta, entry, field);
}
static void cheat_food_scalar(void *data, int delta, uint32_t field) {
    if (delta < 0 && runtime_cheat_enabled(CHEAT_FOOD)) return;
    cheatItemsScalarDelta(data, delta, field);
}
static void cheat_material_scalar(void *data, int delta, uint32_t field) {
    if (delta < 0 && runtime_cheat_enabled(CHEAT_ITEMS)) return;
    cheatItemsScalarDelta(data, delta, field);
}
static uintptr_t cheat_items_ptr(const void *base, size_t offset) {
    uintptr_t value; memcpy(&value, (const uint8_t *)base + offset, sizeof value); return value;
}
/* PouchActorInfo::Category is taken from the game's own resolved RSDB row, not actor-name prefixes. */
static int cheat_items_named_category(const void *name) {
    uintptr_t root = cheatItemsPouchRoot ? *cheatItemsPouchRoot : 0;
    uintptr_t table = root ? cheat_items_ptr((void *)root, 0x60) : 0;
    void *info = table && name ? cheatItemsPouchInfo((void *)table, name) : NULL;
    const char *category = info ? (const char *)cheat_items_ptr(info, 0x80) : NULL;
    if (!category) return -1;
    if (!strcmp(category, "Material")) return 5;
    if (!strcmp(category, "SpecialParts")) return 7;
    return -1;
}
/* Fuse may supply the deployed actor ID (e.g. SpObj_WindGenerator_A_01), whereas PouchActorInfo is keyed by the
   capsule ID. Native RemoveName handles that miss at +0x209ba4c by resolving owned SpecialParts entries and
   comparing their CapsuleContent paths. Mirror that exact lookup only for Fuse; actor prefixes cannot establish
   that a world device came from an owned capsule. No quantity, selection or reservation state is changed here. */
static int cheat_items_owned_capsule(void *manager, const void *name) {
    uintptr_t root=cheatItemsPouchRoot?*cheatItemsPouchRoot:0;
    uintptr_t table=root?cheat_items_ptr((void *)root,0x60):0;
    uintptr_t data=cheatItemsGameDataRoot?*cheatItemsGameDataRoot:0;
    const char *actor=name?(const char *)cheat_items_ptr(name,0):NULL;
    if(!manager||!table||!data||!actor||!actor[0])return 0;
    char content[256];
    int length=snprintf(content,sizeof content,"Work/Actor/%s.engine__actor__ActorParam.gyml",actor);
    if(length<0||(size_t)length>=sizeof content)return 0;
    int count=cheatItemsCategoryCount(manager,7);
    if(count<=0||count>1024)return 0;
    uint32_t profile;memcpy(&profile,(const uint8_t *)manager+0x188,4);
    const uint8_t *list=(const uint8_t *)manager+8+(profile<2?profile*0xc0:0)+0x70;
    for(int i=0;i<count;i++){
        uint8_t entry[16]={0};const char *id="";
        if(!cheatItemsEntry((void *)data,entry,list,0x4290322e,i)||
           !cheatItemsEntryName((void *)data,&id,entry,0x25efa387)||!id||!id[0])continue;
        void *info=cheatItemsPouchInfo((void *)table,&id);
        const char *category=info?(const char *)cheat_items_ptr(info,0x80):NULL;
        const char *capsule=info?(const char *)cheat_items_ptr(info,0x38):NULL;
        if(category&&!strcmp(category,"SpecialParts")&&capsule&&!strcmp(capsule,content))return 1;
    }
    return 0;
}
static int cheat_items_preserve_named(int category, uint64_t reason) {
    /* The native reason enum (main+0x37cecd8): Use=2, Put=3, ScraBuild=11. Do not touch Sell=5, Upgrade=8,
       Event=9, Script=10 or AutoBuilder=12. Equipment and important items are not ordinary consumables. */
    return runtime_cheat_enabled(CHEAT_ITEMS) && (category == 5 || category == 7) &&
           (reason == 2 || reason == 3 || reason == 11);
}
static void cheat_items_remove(void *manager, const void *name, int count, int flags, uint64_t reason, int update) {
    if (count > 0 && (reason == 2 || reason == 3 || reason == 11)) {
        int infinite=runtime_cheat_enabled(CHEAT_ITEMS);
        int category=(reason==3||infinite)?cheat_items_named_category(name):-1;
        if(infinite&&reason==11&&category<0&&cheat_items_owned_capsule(manager,name))category=7;
        /* Put=3 is the native release operation, including copies inlined into the pouch update.
           The standalone +0x20b07fc function is not the only route. Use=2, Fuse=11, selling and event
           removals must not start this window. Do this before the infinite-items no-debit return. */
        if (reason==3 && (category==5||category==7)) runtime_pickup_drop_committed();
        if (cheat_items_preserve_named(category,reason)) return;
    }
    cheatItemsRemoveName(manager, name, count, flags, reason, update);
}
static void cheat_items_takeout(void *manager, uint64_t category, int index, int count, int flags,
                                uint64_t reason, int profile) {
    /* Index-based reservation commit, not the Player's A-place release path: native 0x9216c0 removes `count` at `index`.
       Its enclosing 0x20b06ec still clears both reservation lists and updates visuals. Cancel (0x20b0638)
       merely clears those lists; it never credits inventory, so a cancelled hold cannot accumulate stock. */
    if (count > 0 && category == 5 && reason == 3 && runtime_cheat_enabled(CHEAT_ITEMS)) return;
    cheatItemsRemoveIndex(manager, category, index, count, flags, reason, profile);
}
static int cheat_items_guards(Module *m, const uint64_t *sites, const uint32_t *expected, unsigned count) {
    for (unsigned i = 0; i < count; i++) {
        uint32_t got;
        if (sites[i] + 4 > m->text_end) return 0;
        memcpy(&got, m->base + sites[i], 4);
        if (got != expected[i]) return 0;
    }
    return 1;
}
static void cheats_items_install(Module *m) {
    /* These are direct callsites from the verified 1.4.3 main, not patches to a shared GameData setter. Native
       healing, buff effects, projectile creation, fusion and hand/world actor transitions still run. */
    if (m->size <= 0x395f908 || m->text_end <= 0x2a9f6fc) return;
    cheatItemsCountDelta = (CheatCountDelta)(void *)(m->base + 0x2a9f6f8);
    cheatItemsScalarDelta = (CheatScalarDelta)(void *)(m->base + 0x2a9f550);
    cheatItemsRemoveName = (CheatRemoveName)(void *)(m->base + 0x209b754);
    cheatItemsRemoveIndex = (CheatRemoveIndex)(void *)(m->base + 0x9216c0);
    cheatItemsPouchInfo = (void *(*)(void *, const void *))(void *)(m->base + 0x63307c);
    /* main+0x395f900 is a relocated GOT pointer to the RSDB manager's singleton slot. */
    cheatItemsPouchRoot = (uintptr_t *)cheat_items_ptr(m->base, 0x395f900);
    cheatItemsGameDataRoot=(uintptr_t *)cheat_items_ptr(m->base,0x395dff0);
    cheatItemsCategoryCount=(void *)(m->base+0xd61d6c);
    cheatItemsEntry=(void *)(m->base+0x282ed8);
    cheatItemsEntryName=(void *)(m->base+0x6e76d0);

    /* EatMaterial and EatCooking both call 0x20b356c. Its own nutrition/effect work precedes this selected-entry
       quantity decrement; the count-at-one cleanup uses sp+0x14. The scalar is its matching aggregate counter. */
    const uint64_t foodSites[] = {0x20b3acc, 0x20b3b8c};
    const uint32_t foodWords[] = {0x9427af0b, 0x9427ae71};
    const uint32_t foodCount[] = {0x910053e4}; /* add x4, sp, #0x14 */
    if (cheat_items_guards(m, foodSites, foodWords, 2)) {
        int ok = cheat_hook_call(m, foodSites[0], foodWords[0], (void *)cheat_food_delta, foodCount, 1);
        ok &= cheat_hook_call(m, foodSites[1], foodWords[1], (void *)cheat_food_scalar, NULL, 0);
        runtime_cheat_available_set(CHEAT_FOOD, ok);
    }

    /* EquipmentUser's arrow-use path: selected Arrow entry (+0x20), the same 0x90b81999 selector and
       0x22344481 count field as QueryGetCurrentArrowNum at 0x7108e4. The native shot still completes. */
    const uint64_t arrowSites[] = {0x1b78ce4};
    const uint32_t arrowWords[] = {0x943c9a85};
    if (cheat_items_guards(m, arrowSites, arrowWords, 1))
        runtime_cheat_available_set(CHEAT_ARROWS,
            cheat_hook_call(m, arrowSites[0], arrowWords[0], (void *)cheat_arrow_delta, NULL, 0));

    /* Direct selected-entry material spawning/throwing and the capsule/held-item spawn path. Both retain the
       caller's pre-count so the last stock item's name survives. Named removals below cover capsule Use, bow
       ScraBuild, and the material Put paths; their own RSDB category and reason must also permit suppression. */
    const uint64_t itemSites[] = {0x20a74b4, 0x20a7538, 0x20b2a2c, 0x1b5ca7c, 0x1d1fa58,
                                0x1cdb998, 0x20b0854, 0x8998dc, 0x899a40, 0x24f71ec, 0x20b0740};
    const uint32_t itemWords[] = {0x9427e091, 0x9427e006, 0x9427b333, 0x9414fb36, 0x940def3f,
                                 0x940eff6f, 0x97ffabc0, 0x9460079e, 0x94600745, 0x97ee915a, 0x97a1c3e0};
    const uint32_t materialCount[] = {0x910093e4}; /* add x4, sp, #0x24 */
    const uint32_t capsuleCount[] = {0x910083e4};  /* add x4, sp, #0x20 */
    const uint64_t heldReleaseSites[]={0x20b080c,0x20b0828,0x20b0838,0x20b0844,0x20b0858,0x20b0860,0x20b0870,
                                      0x8998c8,0x899a2c,0x1cdb990};
    const uint32_t heldReleaseWords[]={0xf94d6814,0xd1014281,0x52800022,0x52800064,0xf9400694,0xeb15003f,0x97a1ced2,
                                      0x52800064,0x52800064,0x52800064};
    const uint64_t capsuleResolveSites[]={0x209ba50,0x209ba58,0x209ba94,0x209baa0,0x209baa4,0x209baa8,
                                         0x209baac,0x209bad0,0x209baec,0x209bb08,0x209bb20};
    const uint32_t capsuleResolveWords[]={0x528000e1,0x97b318c5,0x9101c119,0x528645da,0x72a8521a,0x529470f4,
                                         0x72a4bdf4,0x97879d02,0x97992ef9,0x97965d5d,0xf9401c08};
    if (cheat_items_guards(m, itemSites, itemWords, sizeof itemSites / sizeof *itemSites)&&
        cheat_items_guards(m,heldReleaseSites,heldReleaseWords,sizeof heldReleaseSites/sizeof *heldReleaseSites)&&
        cheat_items_guards(m,capsuleResolveSites,capsuleResolveWords,sizeof capsuleResolveSites/sizeof *capsuleResolveSites)) {
        int ok = cheat_hook_call(m, itemSites[0], itemWords[0], (void *)cheat_material_delta, materialCount, 1);
        ok &= cheat_hook_call(m, itemSites[1], itemWords[1], (void *)cheat_material_scalar, NULL, 0);
        ok &= cheat_hook_call(m, itemSites[2], itemWords[2], (void *)cheat_material_delta, capsuleCount, 1);
        for (unsigned i = 3; i < 10; i++)
            ok &= cheat_hook_call(m, itemSites[i], itemWords[i],(void *)cheat_items_remove, NULL, 0);
        ok &= cheat_hook_call(m, itemSites[10], itemWords[10], (void *)cheat_items_takeout, NULL, 0);
        runtime_cheat_available_set(CHEAT_ITEMS, ok);
    }
    fprintf(stderr, "[cheats] inventory 1.4.3: food=%d arrows=%d items=%d (guarded native debits; default off)\n",
            runtime_cheat_available(CHEAT_FOOD), runtime_cheat_available(CHEAT_ARROWS), runtime_cheat_available(CHEAT_ITEMS));
}
#endif
