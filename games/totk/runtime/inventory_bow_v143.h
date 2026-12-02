/* TOTK 1.4.3 (277178B7DBA1B6D4). Pouch_Bow persists one effect type and an S32 value.
   Use a tagged effect type for each bow's shot settings, leaving the numerical effect intact.
   Decode back to the native enum for all normal modifier consumers. */
#pragma once
#include "game_editors.h"
#include <stdatomic.h>

enum {
    BOW_MODIFIERS = 0x029f, BOW_PAYLOAD_MASK = 0x1ffff, BOW_INIT_OVERRIDE = 0x100000,
    BOW_SCATTER_FLAG = 1, BOW_RAPID_FLAG = 2, BOW_NATIVE_FLAGS = 15,
    BOW_RAPID_MODE = 0x100, BOW_ANGLE_SHIFT = 9,
};
/* The first release used a one-byte payload for a count with a fixed 3° spread. */
static const uint32_t bow_count_tag=0x4d4e4200, bow_settings_tag=0x4d500000;
static const uint32_t bow_legacy_three_way=0x54535b3c; /* ThreeWayZoom from older editor builds. */
static int inventory_bow_supported;
static _Atomic int inventory_bow_schema_ready;
static _Thread_local uint32_t inventory_bow_copy_type;
static int (*inventory_bow_native_index)(uint32_t);
static void (*inventory_bow_native_parameter)(void *,const void *,const int32_t *);
static void (*inventory_bow_native_enum)(void *,uint32_t,const void *,uint32_t);
static void (*inventory_bow_native_read_array)(void *,const void *,void *,const void *);
static void *(*inventory_bow_game_alloc)(void *,size_t,int,int);
static void (*inventory_bow_game_free)(void *,void *);
static int (*inventory_bow_native_rapid_count)(const void *);
static float (*inventory_bow_native_rapid_interval)(const void *);
static float (*inventory_bow_native_shot_interval)(const void *);
static float (*inventory_bow_native_angle)(const void *);

static int inventory_bow_valid(GameEditorBow bow) {
    if(bow.mode==GE_BOW_ORIGINAL)return !bow.count&&!bow.angle;
    if(bow.count<1||bow.count>GE_BOW_MAX_SHOTS)return 0;
    if(bow.mode==GE_BOW_RAPID)return !bow.angle;
    return bow.mode==GE_BOW_SPREAD&&(unsigned)bow.angle<=GE_BOW_MAX_ANGLE;
}

static uint32_t inventory_bow_payload(GameEditorBow bow) {
    return ((uint32_t)bow.count<<4)|((uint32_t)bow.angle<<BOW_ANGLE_SHIFT)|
        (bow.mode==GE_BOW_RAPID?BOW_RAPID_MODE:0);
}

static GameEditorBow inventory_bow_unpack_payload(uint32_t value) {
    GameEditorBow bow={
        .mode=(value&BOW_RAPID_MODE)?GE_BOW_RAPID:GE_BOW_SPREAD,
        .count=(value>>4)&15u, .angle=(value>>BOW_ANGLE_SHIFT)&255u,
    };
    return inventory_bow_valid(bow)?bow:(GameEditorBow){0};
}

static GameEditorBow inventory_bow_unpack(uint32_t type) {
    if(type==bow_legacy_three_way)return (GameEditorBow){GE_BOW_SPREAD,3,GE_BOW_DEFAULT_ANGLE};
    if(!(BOW_MODIFIERS&(1u<<(type&15u))))return (GameEditorBow){0};
    if((type&0xffffff00u)==bow_count_tag)
        return inventory_bow_unpack_payload((type&0xffu)|(GE_BOW_DEFAULT_ANGLE<<BOW_ANGLE_SHIFT));
    if((type&~BOW_PAYLOAD_MASK)==bow_settings_tag)return inventory_bow_unpack_payload(type);
    return (GameEditorBow){0};
}

static uint32_t inventory_bow_pack(int modifier,GameEditorBow bow) {
    if(bow.mode==GE_BOW_SPREAD&&bow.angle==GE_BOW_DEFAULT_ANGLE)
        return bow_count_tag|((uint32_t)bow.count<<4)|(uint32_t)modifier;
    return bow_settings_tag|inventory_bow_payload(bow)|(uint32_t)modifier;
}

static void inventory_bow_read_enum_array(void *row,const void *record,void *heap,const void *resolver,uint32_t field) {
    inventory_bow_native_read_array(row,record,heap,resolver);
    if(field!=0xd59aeed5)return; /* Pouch_Bow.Content.Effect.Type, both save banks. */

    /* GameData queues any enum word, then checks the Values list before committing it.
       Extend this descriptor while the native parser still owns it, before it reads a save. */
    /* The parser's temporary offsets are 8 bytes earlier than the published descriptor. */
    uint32_t old_count=pickup_word(row,0x38);
    uint32_t *old_values=NULL;
    memcpy(&old_values,(const uint8_t *)row+0x40,sizeof old_values);
    const uint32_t extra=GE_BOW_MAX_SHOTS*__builtin_popcount(BOW_MODIFIERS)*(GE_BOW_MAX_ANGLE+2);
    atomic_store_explicit(&inventory_bow_schema_ready,0,memory_order_release);
    if(!old_values||!old_count||old_count>UINT32_MAX-extra)return;

    uint32_t *values=inventory_bow_game_alloc(heap,((size_t)old_count+extra)*sizeof *values,8,0);
    if(!values)return;
    memcpy(values,old_values,old_count*sizeof *values);
    uint32_t count=old_count;
    for(int shots=1;shots<=GE_BOW_MAX_SHOTS;shots++){
        for(int modifier=0;modifier<12;modifier++){
            if(!(BOW_MODIFIERS&(1u<<modifier)))continue;
            values[count++]=inventory_bow_pack(modifier,(GameEditorBow){GE_BOW_RAPID,shots,0});
            for(int angle=0;angle<=GE_BOW_MAX_ANGLE;angle++)
                values[count++]=inventory_bow_pack(modifier,(GameEditorBow){GE_BOW_SPREAD,shots,angle});
        }
    }
    memcpy((uint8_t *)row+0x38,&count,sizeof count);
    memcpy((uint8_t *)row+0x40,&values,sizeof values);
    inventory_bow_game_free(old_values,NULL);
    atomic_store_explicit(&inventory_bow_schema_ready,1,memory_order_release);
}

static int inventory_bow_modifier(uint32_t type) {
    if(inventory_bow_unpack(type).count)return type==bow_legacy_three_way?0:(int)(type&15u);
    return inventory_bow_native_index(type);
}

static int inventory_bow_spawn_modifier(uint32_t type) {
    GameEditorBow bow=inventory_bow_unpack(type);
    if(bow.count)return (int)(BOW_INIT_OVERRIDE|inventory_bow_payload(bow)|
        (type==bow_legacy_three_way?0:(type&15u)));
    return inventory_bow_native_index(type);
}

static void inventory_bow_spawn_parameter(void *request,const void *key,const int32_t *native,uint32_t type) {
    if(inventory_bow_unpack(type).count){
        int32_t encoded=inventory_bow_spawn_modifier(type);
        inventory_bow_native_parameter(request,key,&encoded);
    }else{
        inventory_bow_native_parameter(request,key,native);
    }
}

static GameEditorBow inventory_bow_live_settings(const void *bow) {
    return inventory_bow_unpack_payload(pickup_word(bow,0x654));
}

static unsigned inventory_bow_apply(void *component) {
    uint8_t *bow=component;
    uint32_t modifier=pickup_word(bow,0x4f8);
    uint32_t flags=bow[0x654]&BOW_NATIVE_FLAGS;
    GameEditorBow settings={0};
    if((modifier&~BOW_PAYLOAD_MASK)==BOW_INIT_OVERRIDE&&(BOW_MODIFIERS&(1u<<(modifier&15u)))){
        settings=inventory_bow_unpack_payload(modifier);
    }else if(modifier==8){
        settings=inventory_bow_unpack(bow_legacy_three_way);
        modifier=0;
    }
    if(settings.count){
        modifier&=15u;
        memcpy(bow+0x4f8,&modifier,sizeof modifier);
        uint32_t shots=settings.mode==GE_BOW_SPREAD?(uint32_t)settings.count:0;
        memcpy(bow+0x650,&shots,sizeof shots);
        flags&=~(BOW_SCATTER_FLAG|BOW_RAPID_FLAG);
        /* The immediately following native FiveWay case supplies its own count and scatter flag. */
        if(modifier!=GE_BOW_FIVE_WAY&&settings.count>1)
            flags|=settings.mode==GE_BOW_RAPID?BOW_RAPID_FLAG:BOW_SCATTER_FLAG;
        flags|=inventory_bow_payload(settings);
    }
    /* BowComponent is 0x658 bytes. The game uses only the low byte at +0x654. */
    memcpy(bow+0x654,&flags,sizeof flags);
    return modifier;
}

static int inventory_bow_rapid_count(const void *bow) {
    GameEditorBow settings=inventory_bow_live_settings(bow);
    if(settings.mode==GE_BOW_RAPID)return settings.count;
    return inventory_bow_native_rapid_count(bow);
}

static float inventory_bow_rapid_interval(const void *bow) {
    if(inventory_bow_live_settings(bow).mode==GE_BOW_RAPID)return 4.0f;
    return inventory_bow_native_rapid_interval(bow);
}

static int inventory_bow_custom_spread(const void *bow,GameEditorBow settings) {
    return settings.mode==GE_BOW_SPREAD&&pickup_word(bow,0x4f8)!=GE_BOW_FIVE_WAY;
}

static float inventory_bow_shot_interval(const void *bow) {
    if(inventory_bow_custom_spread(bow,inventory_bow_live_settings(bow)))return 2.0f;
    return inventory_bow_native_shot_interval(bow);
}

static float inventory_bow_angle(const void *bow) {
    GameEditorBow settings=inventory_bow_live_settings(bow);
    if(inventory_bow_custom_spread(bow,settings))return (float)settings.angle;
    return inventory_bow_native_angle(bow);
}

static unsigned inventory_bow_effective_shots(const void *bow) {
    unsigned flags=((const uint8_t *)bow)[0x654];
    if(flags&BOW_SCATTER_FLAG)return pickup_word(bow,0x650);
    if(flags&BOW_RAPID_FLAG)return (unsigned)inventory_bow_rapid_count(bow);
    return 1;
}

static void inventory_bow_writeback(void *data,uint32_t type,const void *effect,uint32_t field,const void *bow) {
    GameEditorBow settings=inventory_bow_live_settings(bow);
    uint32_t modifier=pickup_word(bow,0x4f8);
    if(settings.count&&modifier<16&&(BOW_MODIFIERS&(1u<<modifier)))
        type=inventory_bow_pack((int)modifier,settings);
    inventory_bow_native_enum(data,type,effect,field);
}

static void inventory_bow_held_writeback(void *data,uint32_t type,const void *effect,uint32_t field,
                                         const void *equipment,int category) {
    if(category==GE_BOW)inventory_bow_writeback(data,type,effect,field,equipment);
    else inventory_bow_native_enum(data,type,effect,field);
}

static void inventory_bow_copy_effect(void *data,uint32_t type,const void *effect,uint32_t field,int category) {
    if(category==GE_BOW&&inventory_bow_copy_type)type=inventory_bow_copy_type;
    inventory_bow_native_enum(data,type,effect,field);
}

static int inventory_bow_install(Module *m) {
    static const uint64_t bowSites[]={0x20c3b20,0xd4b8c4,0xdcdc30,
        0x1b0808c,0x1b0810c,0x1b07f78,0x1b07ef4,
        0x20a607c,0x20af794,0x20b1924,0x20a8920,0x20ab974,0x209f340,0x209a844,0x78feac,0x282ac0};
    static const uint32_t expected[]={0xa9be7bfd,0xb944fa88,0x3919527f,
        0xa9be7bfd,0xa9be7bfd,0xa9be7bfd,0xa9be7bfd,
        0x97df241b,0x97defe55,0x97def5f1,0x94006c80,0x9400606b,0x978343b4,0x97835673,0x94000055,0x97fbb5d4};
    enum {
        INDEX, APPLY, CONSTRUCTOR, RAPID_COUNT, RAPID_INTERVAL, SHOT_INTERVAL, SHOT_ANGLE,
        SITE_COUNT=sizeof bowSites/sizeof *bowSites,
        NATIVE_COUNT=5, NATIVE_SIZE=16, VENEER_COUNT=14, VENEER_SIZE=32, APPLY_SIZE=32,
    };
    _Static_assert(sizeof expected/sizeof *expected==SITE_COUNT,"bow guards");
    for(unsigned i=0;i<SITE_COUNT;i++){
        if(bowSites[i]+4>m->text_end||pickup_word(m->base,bowSites[i])!=expected[i])return 0;
    }
    uint64_t stub=cheat_reserve_stub(m,NATIVE_COUNT*NATIVE_SIZE+APPLY_SIZE+VENEER_COUNT*VENEER_SIZE);
    if(stub==UINT64_MAX)return 0;
    const unsigned originalSites[]={INDEX,RAPID_COUNT,RAPID_INTERVAL,SHOT_INTERVAL,SHOT_ANGLE};
    for(unsigned i=0;i<NATIVE_COUNT;i++){
        unsigned site=originalSites[i];
        uint64_t original=stub+i*NATIVE_SIZE;
        uint32_t code[]={expected[site],branch(original+4,bowSites[site]+4)};
        memcpy(m->base+original,code,sizeof code);
    }
    inventory_bow_native_index=(void *)(m->base+stub);
    inventory_bow_native_rapid_count=(void *)(m->base+stub+NATIVE_SIZE);
    inventory_bow_native_rapid_interval=(void *)(m->base+stub+2*NATIVE_SIZE);
    inventory_bow_native_shot_interval=(void *)(m->base+stub+3*NATIVE_SIZE);
    inventory_bow_native_angle=(void *)(m->base+stub+4*NATIVE_SIZE);
    inventory_bow_native_parameter=(void *)(m->base+0x186f0e8);
    inventory_bow_native_enum=(void *)(m->base+0x170210);
    inventory_bow_native_read_array=(void *)(m->base+0x790000);
    inventory_bow_game_alloc=(void *)(m->base+0x64db0);
    inventory_bow_game_free=(void *)(m->base+0x23b400);

    uint64_t apply=stub+NATIVE_COUNT*NATIVE_SIZE;
    uint64_t veneers=apply+APPLY_SIZE;
    cheat_write_veneer(m,veneers,(void *)inventory_bow_modifier,NULL,0);
    cheat_write_veneer(m,veneers+VENEER_SIZE,(void *)inventory_bow_apply,NULL,0);
    cheat_write_veneer(m,veneers+2*VENEER_SIZE,(void *)inventory_bow_rapid_count,NULL,0);
    cheat_write_veneer(m,veneers+3*VENEER_SIZE,(void *)inventory_bow_rapid_interval,NULL,0);
    cheat_write_veneer(m,veneers+4*VENEER_SIZE,(void *)inventory_bow_shot_interval,NULL,0);
    cheat_write_veneer(m,veneers+5*VENEER_SIZE,(void *)inventory_bow_angle,NULL,0);
    /* Bow initialization expects the original modifier ordinal in w8 and the charge rate in s0. */
    const uint32_t applyCode[]={
        0xa9be7be0,0xbd0013e0,0xaa1403e0, /* save x0/LR and s0, pass x20 */
        branch(apply+12,veneers+VENEER_SIZE)|0x80000000u,
        0x2a0003e8,0xbd4013e0,0xa8c27be0,branch(apply+28,bowSites[APPLY]+4),
    };
    memcpy(m->base+apply,applyCode,sizeof applyCode);

    uint64_t spawn=veneers+6*VENEER_SIZE;
    static const uint32_t spawnRaw[]={0xb94057e3,0xb9400be3,0xb9424be3}; /* raw enum already on the guest stack */
    for(unsigned i=0;i<sizeof spawnRaw/sizeof *spawnRaw;i++)
        cheat_write_veneer(m,spawn+i*VENEER_SIZE,(void *)inventory_bow_spawn_parameter,&spawnRaw[i],1);
    uint64_t cache=spawn+3*VENEER_SIZE;
    cheat_write_veneer(m,cache,(void *)inventory_bow_spawn_modifier,NULL,0);
    const uint32_t liveBow=0xaa1703e4, category=0x2a1603e4; /* x4=x23, w4=w22 */
    cheat_write_veneer(m,cache+VENEER_SIZE,(void *)inventory_bow_writeback,&liveBow,1);
    cheat_write_veneer(m,cache+2*VENEER_SIZE,(void *)inventory_bow_copy_effect,&category,1);
    const uint32_t schemaHash=0xb85dc3a4; /* ldur w4,[x29,#-0x24]: the parser's current Hash */
    cheat_write_veneer(m,cache+3*VENEER_SIZE,(void *)inventory_bow_read_enum_array,&schemaHash,1);
    /* EquipmentHolder also writes its active equipment back after equip and during normal sync.
       Preserve the shot count at that write, separately from pickup's actor-to-pouch path. */
    const uint32_t heldBow[]={0xaa1603e4,0x2a1703e5}; /* x4=x22 component, w5=w23 Pouch category */
    cheat_write_veneer(m,cache+4*VENEER_SIZE,(void *)inventory_bow_held_writeback,heldBow,2);

    const uint64_t targets[]={veneers,apply,0,
        veneers+2*VENEER_SIZE,veneers+3*VENEER_SIZE,veneers+4*VENEER_SIZE,veneers+5*VENEER_SIZE,
        spawn,spawn+VENEER_SIZE,spawn+2*VENEER_SIZE,cache,cache,
        cache+VENEER_SIZE,cache+2*VENEER_SIZE,cache+3*VENEER_SIZE,cache+4*VENEER_SIZE};
    _Static_assert(sizeof targets/sizeof *targets==SITE_COUNT,"bow stubs");
    for(unsigned i=0;i<SITE_COUNT;i++){
        uint32_t jump=i==CONSTRUCTOR?0xb906567f:branch(bowSites[i],targets[i]); /* zero all four bytes */
        if(i>SHOT_ANGLE)jump|=0x80000000u;
        memcpy(m->base+bowSites[i],&jump,sizeof jump);
    }
    inventory_bow_supported=1;
    return 1;
}
