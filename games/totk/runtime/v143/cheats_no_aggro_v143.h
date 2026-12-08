#pragma once
#include "../common/cheats.h"

#if !TARGET_OS_IPHONE
/* Native Target updates run on their owning Actor. Keep the normal AI active and
   remove current and prospective combat targets only when they resolve to Link. */
enum {
    NO_AGGRO_ACTOR_TARGET=2,
    NO_AGGRO_MAIN=0,
    NO_AGGRO_BATTLE_0=13,
    NO_AGGRO_BATTLE_1=14,
    NO_AGGRO_NEXT_ATTACK=16
};

static const uint8_t *noAggroImage;
static const void *(*noAggroAINBOwner)(const void *);
static uint8_t *(*noAggroTargetInfo)(const void *,unsigned);
static const void *(*noAggroTargetLink)(const uint8_t *);
static void (*noAggroResolveLink)(const void *,CheatOneHitActor *);
static void (*noAggroReleaseLink)(CheatOneHitActor *);
static void (*noAggroClearTarget)(uint8_t *,unsigned,unsigned);
static void (*noAggroNativeUpdate)(void *,const void *);
static void (*noAggroNativeCopy)(uint8_t *,const uint8_t *);
static int (*noAggroNativeDiscover)(const void *,const void *);

static int no_aggro_enemy(const void *actor) {
    if (!actor) return 0;
    const uint8_t *parts=(const void *)pickup_ptr(actor,0x228);
    if (!parts || !pickup_ptr(parts,0x158) || pickup_ptr(parts,0x3a8)) return 0;
    const void *affiliation=(const void *)pickup_ptr(parts,0xf0);
    if (!affiliation) return 0;
    uint32_t group=pickup_word(affiliation,0x28);
    if (!(group>=1 && group<=4) && group!=11) return 0;
    const char *name=(const void *)pickup_ptr(actor,GAME_ACTOR_NAME);
    if (!name || strncmp(name,"Enemy_",6)) return 0;
    /* The replacement applies to gameplay AI. Event-controlled scenes keep their
       stock targeting for actors directed by a cutscene or quest sequence. */
    const void *events=(const void *)pickup_ptr(noAggroImage,0x3ada558);
    return !events || (!pickup_ptr(events,0x58) && !(pickup_word(events,0xa8)&(1u<<14)));
}

static int no_aggro_is_link(const uint8_t *info) {
    if (!info || info[0xe2]!=NO_AGGRO_ACTOR_TARGET) return 0;
    const void *link=noAggroTargetLink(info);
    if (!link) return 0;
    /* Resolve through the stock scoped link before reading the actor. An expired
       link can still have the same slot and actor type until the next update. */
    CheatOneHitActor resolved={0};
    noAggroResolveLink(link,&resolved);
    const void *actor=resolved.actor;
    const void *parts=actor?(const void *)pickup_ptr(actor,0x228):NULL;
    const void *player=parts?(const void *)pickup_ptr(parts,0x3a8):NULL;
    int isLink=player && pickup_ptr(player,0x18)==(uintptr_t)actor;
    noAggroReleaseLink(&resolved);
    return isLink;
}

static void no_aggro_update(void *targets,const void *frame) {
    const void *actor=(const void *)pickup_ptr(targets,0x18);
    if (no_aggro_enemy(actor)) {
        static const unsigned slots[]={NO_AGGRO_MAIN,NO_AGGRO_BATTLE_0,NO_AGGRO_BATTLE_1,NO_AGGRO_NEXT_ATTACK};
        for (unsigned i=0;i<sizeof slots/sizeof *slots;i++) {
            uint8_t *info=noAggroTargetInfo(targets,slots[i]);
            if (no_aggro_is_link(info)) noAggroClearTarget(info,0,0);
        }
    }
    noAggroNativeUpdate(targets,frame);
}

static void no_aggro_copy_target(uint8_t *dest,const uint8_t *source,const void *node) {
    const void *actor=noAggroAINBOwner(node);
    const void *parts=actor?(const void *)pickup_ptr(actor,0x228):NULL;
    const void *targets=parts?(const void *)pickup_ptr(parts,0x4b0):NULL;
    if (targets &&
        (dest==noAggroTargetInfo(targets,NO_AGGRO_MAIN) ||
         dest==noAggroTargetInfo(targets,NO_AGGRO_BATTLE_0) ||
         dest==noAggroTargetInfo(targets,NO_AGGRO_BATTLE_1) ||
         dest==noAggroTargetInfo(targets,NO_AGGRO_NEXT_ATTACK)) &&
        no_aggro_enemy(actor) && no_aggro_is_link(source)) return;
    noAggroNativeCopy(dest,source);
}

static int no_aggro_discover(const void *receiver,const void *position) {
    if (no_aggro_enemy((const void *)pickup_ptr(receiver,0x18))) return 0;
    return noAggroNativeDiscover(receiver,position);
}

static void install_no_aggro(Module *m) {
    static const struct { uint64_t site; uint32_t expected; } guards[]={
        {0x420ff8,0x39408009},{0x421004,0x94004193},{0x431650,0xd10283ff},{0x4316c4,0xf9400e68},
        {0x25a1c88,0xaa0003f3},{0x25a1ce0,0x97df38b9},{0x25a2148,0xaa1303e0},{0x25a2170,0x97df3795},
        {0x1d6ffc4,0xa9be7bfd},{0x26d43c4,0x97920f65},{0x26d43d8,0x97d3cc4c},{0x1bc7508,0xaa0003e8},
        {0x9a89c4,0xf9400408},{0x9a89cc,0xf940fd00},{0xb146ec,0xf9425900},{0xb146fc,0x9100a008},
        {0x153f50,0xd10383ff},{0x154030,0x39038a7f},{0x4640c4,0xb9401808},{0x464314,0x91002268},
        {0x5fe3b0,0xd10183ff},{0x5fe3cc,0xaa0803f3},{0x5fe4d4,0xb940492a},{0xc7b9ec,0x39402008},
        {0x2686e20,0x9000a2a8},{0x2686e24,0x91156108},{0x2686e2c,0xf9402d09},
    };
    if (getenv("TOTK_EXPORT_IOS") || m->size<0x3ada560 || m->file_size<0x363ab27 ||
        memcmp(m->base+0x363aab7," SubBattleTarget_00",sizeof " SubBattleTarget_00") ||
        memcmp(m->base+0x2c5a323,"OneShotTargetSetInfoFromPerceiveData",sizeof "OneShotTargetSetInfoFromPerceiveData")) return;
    for (unsigned i=0;i<sizeof guards/sizeof *guards;i++)
        if (guards[i].site+4>m->text_end || pickup_word(m->base,guards[i].site)!=guards[i].expected) return;

    const _Atomic int *enabled=runtime_cheat_switch(CHEAT_NO_AGGRO);
    if (!enabled) return;
    uint64_t stub=cheat_reserve_stub(m,16+3*48);
    if (stub==UINT64_MAX) return;
    uint32_t resolver[]={0xaa0103e8,branch(stub+4,0x5fe3b0),0xd503201f,0xd503201f};
    memcpy(m->base+stub,resolver,sizeof resolver);
    noAggroImage=m->base;
    noAggroAINBOwner=(void *)(m->base+0x9a89c4);
    noAggroTargetInfo=(void *)(m->base+0xb146fc);
    noAggroTargetLink=(void *)(m->base+0x4640c4);
    noAggroResolveLink=(void *)(m->base+stub);
    noAggroReleaseLink=(void *)(m->base+0xc7b9ec);
    noAggroClearTarget=(void *)(m->base+0x153f50);
    noAggroNativeUpdate=(void *)(m->base+0x431650);
    noAggroNativeCopy=(void *)(m->base+0x1d6ffc4);
    noAggroNativeDiscover=(void *)(m->base+0x1bc7508);
    const struct { uint64_t site,native,additionalSite; uint32_t prepare; void *callback; } hooks[]={
        {0x421004,0x431650,0,0xd503201f,(void *)no_aggro_update},
        {0x25a1ce0,0x1d6ffc4,0x25a2170,0xaa1303e2,(void *)no_aggro_copy_target}, /* x19 = AINB node */
        {0x26d43d8,0x1bc7508,0,0xd503201f,(void *)no_aggro_discover},
    };
    for (unsigned i=0;i<sizeof hooks/sizeof *hooks;i++) {
        uint64_t gate=stub+16+i*48;
        uint32_t code[]={
            0x58000110, /* ldr x16, enabled at +32 */
            0x88dffe11, /* ldar w17, [x16] */
            0x35000051, /* cbnz w17, +8 */
            branch(gate+12,hooks[i].native),
            hooks[i].prepare,
            0x580000b0, /* ldr x16, callback at +40 */
            0xd61f0200, /* br x16, retaining the original LR */
            0xd503201f,0,0,0,0
        };
        uintptr_t flag=(uintptr_t)enabled;
        uintptr_t callback=(uintptr_t)runtime_hle_wrap_named(hooks[i].callback,"TOTK 1.4.3 No Aggro");
        memcpy(code+8,&flag,sizeof flag);
        memcpy(code+10,&callback,sizeof callback);
        memcpy(m->base+gate,code,sizeof code);
        uint32_t call=branch(hooks[i].site,gate)|0x80000000u;
        memcpy(m->base+hooks[i].site,&call,sizeof call);
        if (hooks[i].additionalSite) {
            call=branch(hooks[i].additionalSite,gate)|0x80000000u;
            memcpy(m->base+hooks[i].additionalSite,&call,sizeof call);
        }
    }
    runtime_cheat_available_set(CHEAT_NO_AGGRO,1);
    fprintf(stderr,"[cheats] 1.4.3 No Aggro: Link discovery and hostile combat targets (default off)\n");
}
#endif
