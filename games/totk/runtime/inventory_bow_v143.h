/* TOTK 1.4.3 (277178B7DBA1B6D4). Pouch_Bow persists one effect type and an S32 value.
   Use an otherwise unused type tag for per-slot shot overrides, leaving the numerical effect intact.
   Decode back to the native enum for all normal modifier consumers. */
#pragma once
#include "game_editors.h"

enum { BOW_MODIFIERS = 0x029f, BOW_INIT_OVERRIDE = 0x100 };
static const uint32_t bow_pouch_tag=0x4d4e4200, bow_pouch_mask=0xffffffc0;
static const uint32_t bow_legacy_three_way=0x54535b3c; /* ThreeWayZoom from older editor builds. */
static int inventory_bow_supported;
static _Thread_local uint32_t inventory_bow_copy_type;
static int (*inventory_bow_native_index)(uint32_t);
static void (*inventory_bow_native_parameter)(void *,const void *,const int32_t *);
static void (*inventory_bow_native_enum)(void *,uint32_t,const void *,uint32_t);

static uint32_t inventory_bow_pack(int modifier,int shots) {
    return bow_pouch_tag|((uint32_t)shots<<4)|(uint32_t)modifier;
}

static unsigned inventory_bow_stored_shots(uint32_t type) {
    if(type==bow_legacy_three_way)return 3;
    if((type&bow_pouch_mask)!=bow_pouch_tag||!(BOW_MODIFIERS&(1u<<(type&15u))))return 0;
    return (type>>4)&3u;
}

static int inventory_bow_modifier(uint32_t type) {
    if(inventory_bow_stored_shots(type))return type==bow_legacy_three_way?0:(int)(type&15u);
    return inventory_bow_native_index(type);
}

static int inventory_bow_spawn_modifier(uint32_t type) {
    int index=inventory_bow_modifier(type);
    unsigned shots=inventory_bow_stored_shots(type);
    return shots?(int)(BOW_INIT_OVERRIDE|(shots<<4)|(unsigned)index):index;
}

static void inventory_bow_spawn_parameter(void *request,const void *key,const int32_t *native,uint32_t type) {
    if(inventory_bow_stored_shots(type)){
        int32_t encoded=inventory_bow_spawn_modifier(type);
        inventory_bow_native_parameter(request,key,&encoded);
    }else{
        inventory_bow_native_parameter(request,key,native);
    }
}

static unsigned inventory_bow_live_shots(const void *bow) {
    return (((const uint8_t *)bow)[0x654]>>4)&3u;
}

static void inventory_bow_writeback(void *data,uint32_t type,const void *effect,uint32_t field,const void *bow) {
    unsigned shots=inventory_bow_live_shots(bow);
    uint32_t modifier=pickup_word(bow,0x4f8);
    if(shots&&modifier<16&&(BOW_MODIFIERS&(1u<<modifier)))type=inventory_bow_pack((int)modifier,(int)shots);
    inventory_bow_native_enum(data,type,effect,field);
}

static void inventory_bow_copy_effect(void *data,uint32_t type,const void *effect,uint32_t field,int category) {
    if(category==GE_BOW&&inventory_bow_copy_type)type=inventory_bow_copy_type;
    inventory_bow_native_enum(data,type,effect,field);
}

static int inventory_bow_install(Module *m) {
    static const uint64_t bowSites[]={0x20c3b20,0xd4b8c4,0x1b2cea0,
        0x20a607c,0x20af794,0x20b1924,0x20a8920,0x20ab974,0x209f340,0x209a844};
    static const uint32_t expected[]={0xa9be7bfd,0xb944fa88,0x97ff6c15,
        0x97df241b,0x97defe55,0x97def5f1,0x94006c80,0x9400606b,0x978343b4,0x97835673};
    enum { INDEX, APPLY, SITE_COUNT=sizeof bowSites/sizeof *bowSites,
           VENEER_COUNT=7, VENEER_SIZE=32, APPLY_SIZE=112, SPREAD_SIZE=48 };
    _Static_assert(sizeof expected/sizeof *expected==SITE_COUNT,"bow guards");
    for(unsigned i=0;i<SITE_COUNT;i++){
        if(bowSites[i]+4>m->text_end||pickup_word(m->base,bowSites[i])!=expected[i])return 0;
    }
    uint64_t stub=cheat_reserve_stub(m,16+APPLY_SIZE+SPREAD_SIZE+VENEER_COUNT*VENEER_SIZE);
    if(stub==UINT64_MAX)return 0;
    uint32_t originalIndex[]={expected[INDEX],branch(stub+4,bowSites[INDEX]+4)};
    memcpy(m->base+stub,originalIndex,sizeof originalIndex);
    inventory_bow_native_index=(void *)(m->base+stub);
    inventory_bow_native_parameter=(void *)(m->base+0x186f0e8);
    inventory_bow_native_enum=(void *)(m->base+0x170210);

    uint64_t apply=stub+16;
    /* At BowComponent initialization, w8 is the usual effect ordinal and x20 the component.
       Consume the saved shot count, then let the native attack/rapid fire/five-way cases run. */
    const uint32_t applyCode[]={
        0xb944fa88,0x53067d09,0x7100113f,0x540000c0, /* load effect; branch if transport tag */
        0x7100211f,0x54000221,0x52800008,0x52800069,0x14000003, /* legacy ordinal 8 */
        0x53041509,0x12000d08, /* count in w9, original modifier in w8 */
        0xb904fa88,0xb9065289, /* store modifier and BowShotNum */
        0x3959528a,0x121a754a,0x121f794a,0x2a09114a, /* keep native flags; store override in bits 4–5 */
        0x7100053f,0x1a9f97eb,0x2a0b014a,0x3919528a, /* set native multishot flag iff count > 1 */
        branch(apply+0x54,bowSites[APPLY]+4),
        0x3959528a,0x121a754a,0x3919528a, /* no override: clear a stale marker on reused components */
        branch(apply+0x64,bowSites[APPLY]+4),
    };
    memcpy(m->base+apply,applyCode,sizeof applyCode);
    uint64_t spread=apply+APPLY_SIZE;
    /* Ordinary single-shot bows have an unused spread parameter. Use the native three-way angle
       when an explicit multishot count is applied. Leave the FiveWay branch's angle intact. */
    const uint32_t spreadCode[]={
        0x39595008,0x721c051f,0x540000c0, /* native spread if there is no override */
        0xb944f808,0x7100251f,0x54000060, /* native spread if the modifier is FiveWay */
        0x1e211000,0xd65f03c0,branch(spread+0x20,0x1b07ef4), /* otherwise 3 degrees */
    };
    memcpy(m->base+spread,spreadCode,sizeof spreadCode);

    uint64_t veneers=spread+SPREAD_SIZE;
    cheat_write_veneer(m,veneers,(void *)inventory_bow_modifier,NULL,0);
    static const uint32_t spawnRaw[]={0xb94057e3,0xb9400be3,0xb9424be3}; /* raw enum already on the guest stack */
    for(unsigned i=0;i<sizeof spawnRaw/sizeof *spawnRaw;i++)
        cheat_write_veneer(m,veneers+(i+1)*VENEER_SIZE,(void *)inventory_bow_spawn_parameter,&spawnRaw[i],1);
    uint64_t cache=veneers+4*VENEER_SIZE;
    cheat_write_veneer(m,cache,(void *)inventory_bow_spawn_modifier,NULL,0);
    const uint32_t liveBow=0xaa1703e4, category=0x2a1603e4; /* x4=x23, w4=w22 */
    cheat_write_veneer(m,cache+VENEER_SIZE,(void *)inventory_bow_writeback,&liveBow,1);
    cheat_write_veneer(m,cache+2*VENEER_SIZE,(void *)inventory_bow_copy_effect,&category,1);

    const uint64_t targets[]={veneers,apply,spread,
        veneers+VENEER_SIZE,veneers+2*VENEER_SIZE,veneers+3*VENEER_SIZE,cache,cache,
        cache+VENEER_SIZE,cache+2*VENEER_SIZE};
    _Static_assert(sizeof targets/sizeof *targets==SITE_COUNT,"bow stubs");
    for(unsigned i=0;i<SITE_COUNT;i++){
        uint32_t jump=branch(bowSites[i],targets[i]);
        if(i!=INDEX&&i!=APPLY)jump|=0x80000000u;
        memcpy(m->base+bowSites[i],&jump,sizeof jump);
    }
    inventory_bow_supported=1;
    return 1;
}
