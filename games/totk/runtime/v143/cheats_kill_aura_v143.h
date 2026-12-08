/* TOTK 1.4.3: submit an external Shockwave result on the target's own Life calc.
   The stock external-damage route (31c618 -> 31cbe4) uses result class 12,
   a DamageType bitmask, and the Life calculator's extension before dispatch.
   31dbc0 owns rejection, native damage caps, source bookkeeping and the
   accumulator. Life still owns the health update, reaction and death. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE

enum { AURA_EXTERNAL_DAMAGE=12, AURA_SHOCKWAVE=9, AURA_MAX_TARGETS=1024, AURA_MAX_BONE_HEADS=128 };
static const uint64_t auraPulseLifetime=100000000ULL;

typedef struct {
    uintptr_t vtable, holder;
    uint32_t generation;
    uint8_t flags[4];
} AuraActorLink;

typedef struct {
    int32_t damage;
    uint8_t noAttackIdentity[0x10];
    uint32_t attackClass;
    int32_t cap;
    uint8_t hasCap, capPadding[3];
    AuraActorLink source;
    uint8_t contact[0x28];
    uint32_t damageTypes, damageTypePadding;
    uint64_t attributes;
    uint8_t reaction[8];
    uint32_t damageType;
    uint8_t metadata[0x34];
    float sourcePosition[3], sourcePreviousPosition[3];
    int32_t affiliation[6];
    uint8_t flags[8];
} AuraDamage;

_Static_assert(sizeof(AuraActorLink)==0x18 && offsetof(AuraActorLink,generation)==0x10 &&
               sizeof(AuraDamage)==0xe8 && offsetof(AuraDamage,attackClass)==0x14 &&
               offsetof(AuraDamage,source)==0x20 && offsetof(AuraDamage,damageTypes)==0x60 &&
               offsetof(AuraDamage,damageType)==0x78 && offsetof(AuraDamage,sourcePosition)==0xb0 &&
               offsetof(AuraDamage,affiliation)==0xc8 && offsetof(AuraDamage,flags)==0xe0,
               "native 1.4.3 external damage and actor-link layout");

typedef struct {
    uintptr_t holder;
    uint32_t generation;
} AuraTargetIdentity;

typedef struct {
    AuraActorLink player;
    uintptr_t scene;
    uint64_t at;
    float position[3], rangeSquared;
    int damage;
} AuraPulse;

typedef struct {
    pthread_mutex_t lock;
    AuraPulse pulse;
    AuraTargetIdentity targets[AURA_MAX_TARGETS];
    size_t targetCount;
    AuraTargetIdentity boneHeads[AURA_MAX_BONE_HEADS];
    size_t boneHeadCount;
} AuraPulseTracker;
#define AURA_PULSE_TRACKER_INIT {.lock=PTHREAD_MUTEX_INITIALIZER}

static uint8_t *auraImage;
static const _Atomic int *auraEnabled;
static AuraPulseTracker auraTracker=AURA_PULSE_TRACKER_INIT;
static void (*auraPrepareLife)(void *,void *);
static int (*auraLinkActor)(AuraActorLink *,void *,unsigned);
static void (*auraResolveActor)(const AuraActorLink *,CheatOneHitActor *);
static void (*auraReleaseActor)(CheatOneHitActor *);
static void (*auraDestroyLink)(AuraActorLink *);
static void (*auraSetSource)(AuraDamage *,const AuraActorLink *,const AuraActorLink *);
static void (*auraPrepareCap)(void *,AuraDamage *,void *);
static void (*auraAcceptDamage)(void *,void *,AuraDamage *);
static const uint8_t *(*auraTargetInfo)(const void *,unsigned);
static const AuraActorLink *(*auraTargetLink)(const uint8_t *);
static const void *(*auraFindHeldActor)(const void *,const char **,int);
static _Thread_local const void *auraDamageResult;
static int aura_enemy_targets_player(const void *parts,const AuraActorLink *player);

static int cheat_kill_aura_result(const void *result) {
    return result==auraDamageResult;
}

static uintptr_t aura_scene(void) {
    uintptr_t manager=pickup_ptr(auraImage,0x3add238);
    return manager?pickup_ptr((const void *)manager,0x1e8):0;
}

static int aura_actor_active(const uint8_t *actor) {
    uint32_t state=pickup_word(actor,0x24);
    return state>=2 && state<=6 && !(pickup_word(actor,0x5ac)&0x40);
}

static AuraActorLink aura_empty_link(void) {
    return (AuraActorLink){.vtable=pickup_ptr(auraImage,0x395d8c8)+0x10,
                          .generation=UINT32_MAX,.flags={1,0,0,0}};
}

static int aura_capture_pulse(const uint8_t *playerActor,uintptr_t scene,uint64_t now,int range,int damage,AuraPulse *pulse) {
    *pulse=(AuraPulse){.player=aura_empty_link(),.scene=scene,.at=now,
                       .rangeSquared=(float)range*range,.damage=damage};
    memcpy(pulse->position,playerActor+GAME_ACTOR_POS,sizeof pulse->position);
    /* Zero mode takes a weak ActorLink. Each target resolves it into a ScopedActor during dispatch. */
    return isfinite(pulse->position[0]) && isfinite(pulse->position[1]) && isfinite(pulse->position[2]) &&
           (auraLinkActor(&pulse->player,(void *)playerActor,0)&1);
}

static void aura_reset_pulse(AuraPulseTracker *tracker) {
    if (!pthread_mutex_trylock(&tracker->lock)) {
        tracker->pulse.at=0;
        pthread_mutex_unlock(&tracker->lock);
    }
}

/* Return whether target callbacks should run. A busy tracker keeps the last published state. */
static int aura_publish_pulse(AuraPulseTracker *tracker,const uint8_t *actor,int range,int damage,int interval) {
    uintptr_t scene=aura_scene();
    if (!actor || !scene || !runtime_gamepad_game_input() || !aura_actor_active(actor)) {
        aura_reset_pulse(tracker);
        return 0;
    }
    uint64_t now=runtime_now_ns();
    if (interval<1) return 0;
    if (pthread_mutex_trylock(&tracker->lock)) return -1;
    const AuraPulse *previous=&tracker->pulse;
    int due=previous->scene!=scene || !previous->at || now-previous->at>=auraPulseLifetime*(unsigned)interval;
    int open=!due && now-previous->at<auraPulseLifetime;
    pthread_mutex_unlock(&tracker->lock);
    if (!due) return open;

    AuraPulse next;
    if (!aura_capture_pulse(actor,scene,now,range,damage,&next)) return 0;
    if (pthread_mutex_trylock(&tracker->lock)) return -1;
    tracker->pulse=next;
    tracker->targetCount=0;
    tracker->boneHeadCount=0;
    pthread_mutex_unlock(&tracker->lock);
    return 1;
}

static int aura_has_identity(const AuraTargetIdentity *targets,size_t count,uintptr_t holder,uint32_t generation) {
    for (size_t i=0;i<count;i++) {
        if (targets[i].holder==holder && targets[i].generation==generation) return 1;
    }
    return 0;
}

static int aura_take_pulse(AuraPulseTracker *tracker,const uint8_t *actor,int checkOrigin,
                           const void *boneHeadAggro,AuraPulse *out) {
    uintptr_t scene=aura_scene();
    uint64_t now=runtime_now_ns();
    if (!scene || pthread_mutex_trylock(&tracker->lock)) return 0;
    const AuraPulse *pulse=&tracker->pulse;
    int accepted=0;
    if (pulse->at && now-pulse->at<auraPulseLifetime && pulse->scene==scene && tracker->targetCount<AURA_MAX_TARGETS) {
        int inRange=1;
        if (checkOrigin) {
            float pos[3];
            memcpy(pos,actor+GAME_ACTOR_POS,sizeof pos);
            float dx=pos[0]-pulse->position[0],dy=pos[1]-pulse->position[1],dz=pos[2]-pulse->position[2];
            inRange=dx*dx+dy*dy+dz*dz<=pulse->rangeSquared;
        }
        uintptr_t holder=pickup_ptr(actor,0x1a8);
        uint32_t generation=pickup_word(actor,0x10);
        if (holder && generation!=UINT32_MAX && inRange &&
            !aura_has_identity(tracker->targets,tracker->targetCount,holder,generation)) {
            /* Let a detached head retry this pulse when its body runs Life after the head. */
            if (!boneHeadAggro || aura_has_identity(tracker->boneHeads,tracker->boneHeadCount,holder,generation) ||
                aura_enemy_targets_player(boneHeadAggro,&pulse->player)) {
                tracker->targets[tracker->targetCount++]=(AuraTargetIdentity){holder,generation};
                *out=*pulse;
                accepted=1;
            }
        }
    }
    pthread_mutex_unlock(&tracker->lock);
    return accepted;
}

static void cheat_kill_aura_tick(void *player) {
    if (!auraEnabled) return;
    if (!atomic_load_explicit(auraEnabled,memory_order_relaxed)) {
        aura_reset_pulse(&auraTracker);
        return;
    }
    int range=runtime_cheat_value(CHEAT_KILL_AURA_RANGE),damage=runtime_cheat_value(CHEAT_KILL_AURA_DAMAGE);
    int interval=runtime_cheat_value(CHEAT_KILL_AURA_INTERVAL);
    if (range<1 || range>KILL_AURA_MAX_RANGE || damage<1 || damage>KILL_AURA_MAX_DAMAGE ||
        interval<1 || interval>KILL_AURA_MAX_INTERVAL) return;
    const uint8_t *actor=(const void *)pickup_ptr(player,0x18);
    aura_publish_pulse(&auraTracker,actor,range,damage*KILL_AURA_DAMAGE_STEP,interval);
}

static void aura_apply_damage(void *life,void *context,const AuraPulse *pulse,unsigned damageType,uint64_t attributes) {
    CheatOneHitActor player={0};
    auraResolveActor(&pulse->player,&player);
    uintptr_t playerParts=player.actor?pickup_ptr(player.actor,0x228):0;
    if (playerParts && pickup_ptr((const void *)playerParts,0x3a8) && aura_actor_active(player.actor)) {
        void *calculator=(uint8_t *)life+0x190;
        AuraDamage result={.damage=pulse->damage,.source=aura_empty_link(),.damageType=damageType,
                           .damageTypes=1u<<damageType,.attributes=attributes,
                           .sourcePosition={NAN},.sourcePreviousPosition={NAN},
                           .affiliation={12,12,12,12,12,39}};
        auraPrepareCap(calculator,&result,life);
        result.attackClass=AURA_EXTERNAL_DAMAGE;
        const AuraActorLink *noSecondarySource=(const void *)pickup_ptr(auraImage,0x395f798);
        if (noSecondarySource) {
            auraSetSource(&result,&pulse->player,noSecondarySource);
            if (result.affiliation[0]==6 && result.source.generation==pulse->player.generation) {
                const void *extension=(const void *)pickup_ptr(calculator,0x20);
                if (extension) {
                    uintptr_t vtable=pickup_ptr(extension,0);
                    void (*prepare)(const void *,AuraDamage *)=(void *)pickup_ptr((const void *)vtable,0x68);
                    void (*finalize)(const void *,AuraDamage *)=(void *)pickup_ptr((const void *)vtable,0x70);
                    prepare(extension,&result);
                    finalize(extension,&result);
                }
                const void *previous=auraDamageResult;
                auraDamageResult=&result;
                auraAcceptDamage(calculator,context,&result);
                auraDamageResult=previous;
            }
        }
        result.source.vtable=pickup_ptr(auraImage,0x395d8d0)+0x10;
        auraDestroyLink(&result.source);
    }
    auraReleaseActor(&player);
}

static int aura_enemy_targets_player(const void *parts,const AuraActorLink *player) {
    const void *brain=(const void *)pickup_ptr(parts,0x158);
    const void *targets=(const void *)pickup_ptr(parts,0x4b0);
    if (!brain || !targets) return 0;
    /* QueryBSAGetBrainVerb reads +58. The enum at +3635280 distinguishes discovery and battle
       from suspicion, loss of contact, and returning home. TargetInfo must name this Link. */
    uint32_t verb=pickup_word(brain,0x58);
    if (!(verb==6 || (verb>=12 && verb<=15) || verb==21 || verb==33 || verb==44 || verb==52 || verb==55)) return 0;
    static const unsigned battleSlots[]={0,13,14}; /* Main, SubBattleTarget_00, SubBattleTarget_01 */
    for (size_t i=0;i<sizeof battleSlots/sizeof *battleSlots;i++) {
        const uint8_t *info=auraTargetInfo(targets,battleSlots[i]);
        if (!info || info[0xe2]!=2) continue; /* Native TargetInfo::Actor, not a position or search hint. */
        const AuraActorLink *link=auraTargetLink(info);
        if (link && link->holder==player->holder && link->generation==player->generation) return 1;
    }
    return 0;
}

/* Skeleton bodies own a native BoneHead slot even before the head detaches.
   Share a qualifying body's aggro with that exact head for this pulse. */
static void aura_allow_bone_head(AuraPulseTracker *tracker,const void *parts,const AuraPulse *pulse) {
    const void *component=(const void *)pickup_ptr(parts,0xc8);
    if (!auraFindHeldActor || !component) return;
    const char *key="BoneHead";
    const void *entry=auraFindHeldActor(component,&key,0);
    if (!entry) return;
    const void *table=(const void *)pickup_ptr(entry,0);
    uintptr_t copy=pickup_ptr(table,0xa8);
    if (copy!=(uintptr_t)(auraImage+0x1b12dd4)) return;
    AuraActorLink link=aura_empty_link();
    ((void (*)(const void *,AuraActorLink *))copy)(entry,&link);
    if (link.holder && link.generation!=UINT32_MAX && !pthread_mutex_trylock(&tracker->lock)) {
        if (tracker->pulse.at==pulse->at && tracker->pulse.scene==pulse->scene &&
            tracker->boneHeadCount<AURA_MAX_BONE_HEADS &&
            !aura_has_identity(tracker->boneHeads,tracker->boneHeadCount,link.holder,link.generation)) {
            tracker->boneHeads[tracker->boneHeadCount++]=(AuraTargetIdentity){link.holder,link.generation};
        }
        pthread_mutex_unlock(&tracker->lock);
    }
    link.vtable=pickup_ptr(auraImage,0x395d8d0)+0x10;
    auraDestroyLink(&link);
}

static const uint8_t *aura_life_actor(const void *life) {
    const uint8_t *actor=(const void *)pickup_ptr(life,0x18);
    if (!actor || !aura_actor_active(actor)) return NULL;
    uintptr_t parts=pickup_ptr(actor,0x228);
    if (!parts || pickup_ptr((const void *)parts,0x2f8)!=(uintptr_t)life ||
        pickup_ptr((const void *)parts,0x3a8)) return NULL;
    uintptr_t health=pickup_ptr(life,0x1830);
    return health && (int32_t)pickup_word((const void *)health,8)>0 ? actor : NULL;
}

static void cheat_kill_aura_life(void *contacts,void *context) {
    auraPrepareLife(contacts,context);
    if (!runtime_gamepad_game_input() || !atomic_load_explicit(auraEnabled,memory_order_relaxed)) return;
    uint8_t *life=(uint8_t *)contacts-0x90;
    const uint8_t *actor=aura_life_actor(life);
    if (!actor) return;
    const char *name=(const void *)pickup_ptr(actor,GAME_ACTOR_NAME);
    if (!name) return;
    uintptr_t parts=pickup_ptr(actor,0x228);
    int enemy=!strncmp(name,"Enemy_",6);
    if (enemy) {
        if (!runtime_cheat_enabled(CHEAT_KILL_AURA_ENEMIES)) return;
        const void *affiliation=(const void *)pickup_ptr((const void *)parts,0xf0);
        if (!affiliation) return;
        uint32_t group=pickup_word(affiliation,0x28);
        if (group!=1 && group!=2 && group!=3 && group!=4 && group!=11) return;
    } else if (!runtime_cheat_enabled(CHEAT_KILL_AURA_ANIMALS) ||
               (strncmp(name,"Animal_",7) && strncmp(name,"GameRomHorse",12))) return;

    int onlyAggro=enemy && runtime_cheat_enabled(CHEAT_KILL_AURA_AGGRO);
    const char *bone=onlyAggro?strstr(name,"_Bone_Junior"):NULL;
    int head=bone && !strncmp(bone,"_Bone_Junior_Head",17);
    AuraPulse pulse;
    if (!aura_take_pulse(&auraTracker,actor,1,head?(const void *)parts:NULL,&pulse)) return;
    if (onlyAggro && !head) {
        if (!aura_enemy_targets_player((const void *)parts,&pulse.player)) return;
        if (bone) aura_allow_bone_head(&auraTracker,(const void *)parts,&pulse);
    }
    aura_apply_damage(life,context,&pulse,AURA_SHOCKWAVE,0);
}

static void cheats_kill_aura_install(Module *m) {
    static const struct { uint64_t site; uint32_t expected; } guards[]={
        {0x44016c,0xf9400e74},{0x4401c8,0x91024260},{0x4401cc,0x8b080261},
        {0x4401d0,0x940090c9},{0x4644f4,0xa9ba7bfd},{0x441060,0x97fb72d8},
        {0x31dbc0,0xd10103ff},{0x31dc50,0x9466c397},{0x31e49c,0x880b7d2a},
        {0x440424,0x4b08014d},{0x440458,0x5400334d},{0x31cbe4,0x940003f7},
        {0x31cbc0,0xd63f0100},{0x31cbd4,0xd63f0100},
        {0x1cd18d0,0xd10183ff},{0x1cd1908,0x97937b43},{0x1cd1950,0xb900ca68},
        {0x14f334,0xd100c3ff},{0x14f36c,0xf940d428},{0x14f39c,0x350000d4},
        {0x1cd24a8,0x528000e8},{0x1cd2538,0xb9001828},
        {0x5fe3cc,0xaa0803f3},{0x5fe4d4,0xb940492a},{0x5fe4e0,0xf9402128},{0x5fe634,0x880a7ee9},
        {0x1aff9c,0xa9bb7bfd},{0xc7b9ec,0x39402008},{0xa6d35c,0xb9402809},{0x1952a10,0xf9417d00},
        {0x25eba24,0xf940ad09},{0x25eba3c,0xb940592a}, /* QueryBSAGetBrainVerb */
        {0xb146ec,0xf9425900},{0xb146fc,0x9100a008},{0xb14704,0x52801d0a},
        {0x270bac4,0x39438808},{0x4640c4,0xb9401808},{0x464314,0x91002268},
    };
    if (getenv("TOTK_EXPORT_IOS") || m->size<0x3add240 || m->file_size<0x3647b71 ||
        memcmp(m->base+0x3647b67,"Shockwave",10)) return;
    for (unsigned i=0;i<sizeof guards/sizeof *guards;i++) {
        if (guards[i].site+4>m->text_end || pickup_word(m->base,guards[i].site)!=guards[i].expected) return;
    }
    uint64_t resolver=cheat_reserve_stub(m,80);
    if (resolver==UINT64_MAX) return;
    uint32_t shim[]={0xaa0103e8,branch(resolver+4,0x5fe3b0),0xd503201f,0xd503201f};
    memcpy(m->base+resolver,shim,sizeof shim);
    auraImage=m->base;
    auraPrepareLife=(void *)(m->base+0x4644f4);
    auraLinkActor=(void *)(m->base+0x14f334);
    auraResolveActor=(void *)(m->base+resolver);
    auraReleaseActor=(void *)(m->base+0xc7b9ec);
    auraDestroyLink=(void *)(m->base+0x1aff9c);
    auraSetSource=(void *)(m->base+0x1cd18d0);
    auraPrepareCap=(void *)(m->base+0x1cd24a8);
    auraAcceptDamage=(void *)(m->base+0x31dbc0);
    auraTargetInfo=(void *)(m->base+0xb146fc);
    auraTargetLink=(void *)(m->base+0x4640c4);
    if (pickup_word(m->base,0x4fc4d8)==0xf9401408 &&
        pickup_word(m->base,0x1b12dd4)==0xaa0103e8) auraFindHeldActor=(void *)(m->base+0x4fc4d8);
    auraEnabled=runtime_cheat_switch(CHEAT_KILL_AURA);
    /* While disabled, tail-call the original entirely on the native path. */
    uint64_t gate=resolver+16;
    uint32_t code[16]={
        0x58000150, /* ldr x16, aura switch at +40 */
        0x88dffe11, /* ldar w17, [x16] */
        0x350000b1, /* cbnz w17, +20 */
        0xd503201f,0xd503201f,0xd503201f,
        branch(gate+24,0x4644f4),
        0x580000f0, /* ldr x16, callback at +56 */
        0xd61f0200, /* br x16, keep the caller's LR */
        0xd503201f,0,0,0,0,0,0,
    };
    uintptr_t flag=(uintptr_t)auraEnabled;
    uintptr_t callback=(uintptr_t)runtime_hle_wrap_named((void *)cheat_kill_aura_life,"TOTK 1.4.3 Kill Aura");
    memcpy(code+10,&flag,sizeof flag);
    memcpy(code+14,&callback,sizeof callback);
    memcpy(m->base+gate,code,sizeof code);
    uint32_t call=branch(0x4401d0,gate)|0x80000000u;
    memcpy(m->base+0x4401d0,&call,sizeof call);
    runtime_cheat_available_set(CHEAT_KILL_AURA,1);
    runtime_cheat_available_set(CHEAT_KILL_AURA_RANGE,1);
    runtime_cheat_available_set(CHEAT_KILL_AURA_DAMAGE,1);
    runtime_cheat_available_set(CHEAT_KILL_AURA_INTERVAL,1);
    runtime_cheat_available_set(CHEAT_KILL_AURA_ENEMIES,1);
    runtime_cheat_available_set(CHEAT_KILL_AURA_ANIMALS,1);
    runtime_cheat_available_set(CHEAT_KILL_AURA_AGGRO,1);
    fprintf(stderr,"[cheats] 1.4.3 Kill Aura: native external damage on eligible Life calc (default off)\n");
}
#endif
