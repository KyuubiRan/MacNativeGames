/* Player attribute editor for the original TOTK 1.4.3 build. These routines
   run only in the verified PlayerComponent update. AppKit owns copies. */
#pragma once
#include "../common/game_editors.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

enum {
    PEDIT_PLAYER_STATUS=0x060890b0u,
    PEDIT_MAX_STAMINA=0xf9212c74u, PEDIT_MAX_ENERGY=0xafd01d68u,
    PEDIT_UNLOCKED_ENERGY=0xbf30c4e2u, /* IsGet.Obj_Battery_Get */
    PEDIT_TEMPORARY_LIFE=0x77dc8ff9u, /* PlayerStatus.IsUseTemporaryLife */
    PEDIT_STABLE_POINTS=0x15ec5858u, PEDIT_RUPEES=0xc995bbb8u,
    PEDIT_SLOT_COUNT=0xb58ae121u, PEDIT_SLOT_CONTENT=0x4290322eu, PEDIT_ACTOR_NAME=0x25efa387u,
    PEDIT_SPECIAL_WEAPONS=0xbea644e9u, /* Native additions outside regular weapon expansion. */
    PEDIT_COOK_BUFF=0x9a88e165u, PEDIT_COOK_BUFF_LEVEL=0xbd8f37d1u, PEDIT_COOK_BUFF_TIME=0xc5fd29b8u,
};
enum {
    PEDIT_MAX_HP=160, PEDIT_MAX_RUPEES=999999, PEDIT_MAX_BUFF_SECONDS=1800, PEDIT_MAX_EXTRA_STAMINA=2000,
    PEDIT_STAMINA_STATE=0x1390, PEDIT_STAMINA_CURRENT=0x74, PEDIT_STAMINA_EXTRA=0x78,
    PEDIT_SET_EXTRA_STAMINA=0x4b240002,
};

/* Opaque GameData typed lookup result. Native root and array lookup return
   owned, inline 16-byte handles; none is retained past this update. */
typedef struct { uint64_t table; uint32_t hash, tag; } PlayerEditorHandle;
typedef struct { int32_t current, maximum, extra, broken; uint16_t flags; } PlayerEditorLife;
typedef struct {
    int32_t sender;
    uint32_t type;
    int32_t source, reserved;
    const void *payload;
} PlayerEditorMessage;
_Static_assert(sizeof(PlayerEditorHandle)==16,"1.4.3 GameData lookup");
_Static_assert(offsetof(PlayerEditorLife,flags)==16 && offsetof(PlayerEditorMessage,payload)==16 &&
               sizeof(PlayerEditorMessage)==24,
               "1.4.3 Life/Effect command ABI");

static struct {
    uint32_t supported;
    void **data, **pouch;
    uintptr_t lifeVtable, effectVtable;
    unsigned (*setLife)(void *,const PlayerEditorMessage *);
    unsigned (*setStaminaExtra)(void *,const PlayerEditorMessage *);
    unsigned (*applyBuff)(void *,const PlayerEditorMessage *);
    void (*tickBuff)(void *,const void *,unsigned);
    unsigned (*getBool)(void *,uint8_t *,uint32_t);
    unsigned (*getInt)(void *,int32_t *,uint32_t);
    unsigned (*getFloat)(void *,float *,uint32_t);
    void (*setInt)(void *,int32_t,uint32_t);
    void (*setFloat)(void *,float,uint32_t);
    unsigned (*root)(void *,PlayerEditorHandle *,uint32_t);
    unsigned (*getMemberInt)(void *,int32_t *,const PlayerEditorHandle *,uint32_t);
    unsigned (*getSpecialWeapons)(void *,int32_t *,const PlayerEditorHandle *,uint32_t);
    void (*setMemberInt)(void *,int32_t,const PlayerEditorHandle *,uint32_t);
    unsigned (*slot)(void *,PlayerEditorHandle *,const PlayerEditorHandle *,uint32_t,int32_t);
    unsigned (*getName)(void *,const char **,const PlayerEditorHandle *,uint32_t);
    const PlayerEditorHandle *(*pouchList)(void *,uint64_t);
    int32_t (*pouchSize)(void *,uint64_t);
    int32_t (*pouchMax)(void *,uint64_t);
} playerEditor;

static uintptr_t player_editor_pointer(const void *base,size_t offset) {
    uintptr_t value;
    memcpy(&value,(const uint8_t *)base+offset,sizeof value);
    return value;
}
static int32_t player_editor_int(const void *base,size_t offset) {
    int32_t value;
    memcpy(&value,(const uint8_t *)base+offset,sizeof value);
    return value;
}
static float player_editor_float(const void *base,size_t offset) {
    float value;
    memcpy(&value,(const uint8_t *)base+offset,sizeof value);
    return value;
}
static void *player_editor_owned(void *player,size_t offset,uintptr_t vtable) {
    uintptr_t actor=player_editor_pointer(player,0x18);
    uintptr_t components=actor?player_editor_pointer((void *)actor,0x228):0;
    if(!components||player_editor_pointer((void *)components,0x3a8)!=(uintptr_t)player)return NULL;
    uintptr_t component=player_editor_pointer((void *)components,offset);
    if(!component||player_editor_pointer((void *)component,0)!=vtable||
       player_editor_pointer((void *)component,0x18)!=actor)return NULL;
    return (void *)component;
}

static int player_editor_max_buff_level(int type) {
    /* Effect IDs and positive duration entries from the original CookingTable
       and GameData enum. The two unfinished (未定) entries have no ingredients. */
    switch(type){
        case 1:case 2:case 3:return 2;
        case 4:case 8:case 14:case 15:case 16:case 17:case 20:
        case 26:case 27:case 28:case 41:case 43:return 3;
        default:return 0;
    }
}
static int player_editor_buff_ready(const void *effect) {
    return player_editor_int(effect,0x178)==0x65f40000 &&
        (uint32_t)player_editor_int(effect,0x1ac)==PEDIT_COOK_BUFF &&
        (uint32_t)player_editor_int(effect,0x1b0)==PEDIT_COOK_BUFF_LEVEL &&
        (uint32_t)player_editor_int(effect,0x1b4)==PEDIT_COOK_BUFF_TIME;
}
static int player_editor_read_life(const void *life,GameEditorPlayer *out) {
    static const size_t sources[]={0x1830,0x1838,0x1840,0x1848};
    int32_t values[4];
    for(unsigned i=0;i<4;i++){
        uintptr_t property=player_editor_pointer(life,sources[i]);
        if(!property)return 0;
        values[i]=player_editor_int((void *)property,8);
    }
    out->life=values[0];
    out->maxLife=values[1];
    out->extraLife=values[2];
    out->brokenLife=values[3];
    return values[1]>0;
}

static const unsigned playerEditorCategories[]={0,1,3}; /* Weapon, Bow, Shield */
static const int32_t playerEditorStartingSlots[]={8,5,4};
static int player_editor_special_slots(void *data,int32_t *count) {
    PlayerEditorHandle status={0};
    return (playerEditor.root(data,&status,PEDIT_PLAYER_STATUS)&1) &&
        (playerEditor.getSpecialWeapons(data,count,&status,PEDIT_SPECIAL_WEAPONS)&1) &&
        *count>=0 && *count<=2;
}
static int player_editor_read_slots(void *data,void *pouch,GameEditorPlayer *out) {
    if(!pouch||player_editor_int(pouch,0x188)<0||player_editor_int(pouch,0x188)>1)return 0;
    int32_t special=0;
    if(!player_editor_special_slots(data,&special))return 0;
    for(unsigned i=0;i<3;i++){
        uint64_t category=playerEditorCategories[i];
        const PlayerEditorHandle *list=playerEditor.pouchList(pouch,category);
        int32_t current=playerEditor.pouchSize(pouch,category);
        int32_t maximum=playerEditor.pouchMax(pouch,category);
        int32_t extras=category==GE_WEAPON?special:0;
        if(!list||current<extras||maximum<current||maximum>64)return 0;
        /* Hestu and the special-weapon acquisition path share ValidNum.
           The ordinary weapon capacity reserves two backing slots. */
        if(category==GE_WEAPON)maximum-=2;
        int32_t minimum=playerEditorStartingSlots[i];
        /* Validate placement, including holes in the autosorted inventory.
           There is no resize or move of the fixed native backing array. */
        for(int32_t slot=minimum+extras;slot<current;slot++){
            PlayerEditorHandle entry={0};
            const char *name=NULL;
            if(!(playerEditor.slot(data,&entry,list,PEDIT_SLOT_CONTENT,slot)&1)||
               !(playerEditor.getName(data,&name,&entry,PEDIT_ACTOR_NAME)&1)||!name)return 0;
            if(*name)minimum=slot+1-extras;
        }
        out->slots[i]=current-extras;
        out->slotMin[i]=minimum;
        out->slotMax[i]=maximum;
    }
    return 1;
}

static void player_editor_read(void *player,GameEditorPlayer *out) {
    memset(out,0,sizeof *out);
    if(!playerEditor.supported||!player||!*playerEditor.data)return;
    void *data=*playerEditor.data;
    uint32_t supported=playerEditor.supported;
    if(supported&(1u<<GE_LIFE)){
        void *life=player_editor_owned(player,0x2f8,playerEditor.lifeVtable);
        if(life&&player_editor_read_life(life,out)){
            out->readable|=1u<<GE_LIFE;
            uint8_t temporary=0;
            if(out->life>0&&!((const uint8_t *)life)[0x2c]&&
               (playerEditor.getBool(data,&temporary,PEDIT_TEMPORARY_LIFE)&1)&&!temporary)
                out->writable|=1u<<GE_LIFE;
        }
    }
    if(supported&(1u<<GE_STAMINA)){
        const uint8_t *state=(const uint8_t *)player+PEDIT_STAMINA_STATE;
        out->stamina=player_editor_float(state,PEDIT_STAMINA_CURRENT);
        float extra=player_editor_float(state,PEDIT_STAMINA_EXTRA);
        if(isfinite(out->stamina)&&out->stamina>=0&&isfinite(extra)&&
           (playerEditor.getFloat(data,&out->maxStamina,PEDIT_MAX_STAMINA)&1)&&
           isfinite(out->maxStamina)&&out->maxStamina>0){
            out->extraStamina=fmaxf(extra,0);
            out->readable|=1u<<GE_STAMINA;
            out->writable|=1u<<GE_STAMINA;
        }
    }
    if(supported&(1u<<GE_ENERGY)){
        float energy=0;
        if((playerEditor.getFloat(data,&energy,PEDIT_MAX_ENERGY)&1)&&isfinite(energy)&&energy>=0&&energy<=100000){
            out->batteryCells=(int32_t)lroundf(energy/1000.0f);
            out->readable|=1u<<GE_ENERGY;
            uint8_t unlocked=0;
            if((playerEditor.getBool(data,&unlocked,PEDIT_UNLOCKED_ENERGY)&1)&&unlocked)out->writable|=1u<<GE_ENERGY;
        }
    }
    if(supported&(1u<<GE_BUFF)){
        void *effect=player_editor_owned(player,0x160,playerEditor.effectVtable);
        if(effect){
            int32_t type=player_editor_int(effect,0x154), level=player_editor_int(effect,0x158);
            float remaining=player_editor_float(effect,0x15c);
            if(type>=0&&type<72&&level>=0&&isfinite(remaining)){
                if(type>0&&remaining>0){
                    out->buffType=type;
                    out->buffLevel=level;
                    out->buffSeconds=remaining/30.0f;
                }
                out->readable|=1u<<GE_BUFF;
                if(player_editor_buff_ready(effect))out->writable|=1u<<GE_BUFF;
            }
        }
    }
    if((supported&(1u<<GE_SLOTS))&&player_editor_read_slots(data,*playerEditor.pouch,out)){
        out->readable|=1u<<GE_SLOTS;
        out->writable|=1u<<GE_SLOTS;
    }
    if((supported&(1u<<GE_STABLE))&&(playerEditor.getInt(data,&out->stablePoints,PEDIT_STABLE_POINTS)&1)){
        out->readable|=1u<<GE_STABLE;
        out->writable|=1u<<GE_STABLE;
    }
    if(supported&(1u<<GE_RUPEES)){
        PlayerEditorHandle status={0};
        if((playerEditor.root(data,&status,PEDIT_PLAYER_STATUS)&1)&&
           (playerEditor.getMemberInt(data,&out->rupees,&status,PEDIT_RUPEES)&1)){
            out->readable|=1u<<GE_RUPEES;
            out->writable|=1u<<GE_RUPEES;
        }
    }
}

static GameEditorStatus player_editor_life_apply(void *player,const GameEditorCommand *cmd,const GameEditorPlayer *live) {
    uint32_t change=cmd->changed;
    const GameEditorPlayer *wanted=&cmd->player;
    PlayerEditorLife set={
        change&1?wanted->life:live->life, change&2?wanted->maxLife:live->maxLife,
        change&4?wanted->extraLife:live->extraLife, change&8?wanted->brokenLife:live->brokenLife,0x291,
    };
    if(change&~15u||set.maximum<12||set.maximum>PEDIT_MAX_HP||set.maximum%4||
       set.extra<0||set.broken<0)return GE_INVALID;
    if(set.broken>=set.maximum){
        if(change&8)return GE_INVALID;
        set.broken=set.maximum-4;
    }
    if(set.extra>PEDIT_MAX_HP-set.maximum){
        if(change&4)return GE_INVALID;
        set.extra=PEDIT_MAX_HP-set.maximum;
    }
    if(set.current>set.maximum-set.broken){
        if(change&1)return GE_INVALID;
        set.current=set.maximum-set.broken;
    }
    if(set.current<1)return GE_INVALID;
    void *life=player_editor_owned(player,0x2f8,playerEditor.lifeVtable);
    if(!life||((const uint8_t *)life)[0x2c])return GE_BUSY;
    /* Same copied message that OneShotSetLifeAndMaxLife dispatches. Native
       Life calc applies all four fields and updates GameData and the HUD. */
    const PlayerEditorMessage message={-1,0x46030000u,-1,0,&set};
    return playerEditor.setLife(life,&message)&1?GE_PENDING:GE_FAILED;
}

static GameEditorStatus player_editor_stamina_apply(void *player,void *data,const GameEditorCommand *cmd,
                                                     const GameEditorPlayer *live) {
    uint32_t change=cmd->changed;
    if(change&~7u)return GE_INVALID;
    float maximum=change&2?cmd->player.maxStamina:live->maxStamina;
    float current=cmd->player.stamina;
    if(!isfinite(maximum)||maximum<=0)return GE_INVALID;
    if(change&2){
        float vesselCapacity=1000+roundf((maximum-1000)/200)*200;
        if(vesselCapacity<1000||vesselCapacity>3000||fabsf(maximum-vesselCapacity)>0.05f)return GE_INVALID;
        maximum=vesselCapacity;
    }
    if((change&1)&&(!isfinite(current)||current<0||current>maximum))return GE_INVALID;
    uint8_t *state=(uint8_t *)player+PEDIT_STAMINA_STATE;
    if(change&4){
        float extra=cmd->player.extraStamina;
        if(!isfinite(extra)||extra<0||extra>PEDIT_MAX_EXTRA_STAMINA)return GE_INVALID;
        /* The native stamina queue has one pending message, shared with meal recovery.
           The exact-set variant consumes the second float and updates the yellow HUD and save value. */
        if(state[0x2c])return GE_BUSY;
        const float recovery[2]={0,extra};
        const PlayerEditorMessage message={-1,PEDIT_SET_EXTRA_STAMINA,-1,0,recovery};
        if(!(playerEditor.setStaminaExtra(state,&message)&1))return GE_FAILED;
    }
    /* The native stamina calc also checks pending F32 writes. Submit the
       limit first so that it can clamp the new current amount in one tick. */
    if(change&2)playerEditor.setFloat(data,maximum,PEDIT_MAX_STAMINA);
    if(change&1){
        /* The next native update clamps and publishes the green amount. */
        memcpy(state+PEDIT_STAMINA_CURRENT,&current,sizeof current);
    }
    return change&6?GE_PENDING:GE_OK;
}

static GameEditorStatus player_editor_buff_apply(void *player,const GameEditorCommand *cmd,const GameEditorPlayer *live) {
    uint32_t change=cmd->changed;
    if(change&~7u)return GE_INVALID;
    int type=change&1?cmd->player.buffType:live->buffType;
    int level=change&2?cmd->player.buffLevel:live->buffLevel;
    float seconds=change&4?cmd->player.buffSeconds:live->buffSeconds;
    if(!type){
        if(((change&2)&&level!=0)||((change&4)&&seconds!=0))return GE_INVALID;
        level=0;
        seconds=0;
    }else if(level<1||level>player_editor_max_buff_level(type)||
             !isfinite(seconds)||seconds<=0||seconds>PEDIT_MAX_BUFF_SECONDS)return GE_INVALID;
    uint8_t *effect=player_editor_owned(player,0x160,playerEditor.effectVtable);
    if(!effect||!player_editor_buff_ready(effect))return GE_UNAVAILABLE;
    float frames=30.0f*seconds;
    /* The Effect receiver already supports reapplying its pending food
       values when the item payload is null. Preserve its existing ActorLink. */
    memcpy(effect+0x198,&type,sizeof type);
    memcpy(effect+0x19c,&level,sizeof level);
    memcpy(effect+0x1a0,&frames,sizeof frames);
    const PlayerEditorMessage message={-1,(uint32_t)player_editor_int(effect,0x178),-1,0,NULL};
    if(!(playerEditor.applyBuff(effect,&message)&1))return GE_FAILED;
    if(!type&&player_editor_int(effect,0x154)){
        /* Zero remaining time and invoke the native expiration branch. It
           clears only the cook-buff slot and queues its three save writes. */
        memcpy(effect+0x15c,&frames,sizeof frames);
        playerEditor.tickBuff(effect,NULL,0);
    }
    return GE_OK;
}

static GameEditorStatus player_editor_slots_apply(void *data,const GameEditorCommand *cmd,const GameEditorPlayer *live) {
    uint32_t change=cmd->changed;
    if(change&~7u)return GE_INVALID;
    void *pouch=*playerEditor.pouch;
    if(!pouch)return GE_UNAVAILABLE;
    int32_t special=0;
    if(!player_editor_special_slots(data,&special))return GE_UNAVAILABLE;
    const PlayerEditorHandle *lists[3]={0};
    for(unsigned i=0;i<3;i++){
        if(!(change&(1u<<i)))continue;
        int32_t count=cmd->player.slots[i];
        if(count<playerEditorStartingSlots[i]||count>live->slotMax[i])return GE_INVALID;
        if(count<live->slotMin[i])return GE_FULL;
        lists[i]=playerEditor.pouchList(pouch,playerEditorCategories[i]);
        if(!lists[i])return GE_UNAVAILABLE;
        int32_t raw=live->slots[i]+(i==0?special:0);
        if(playerEditor.pouchSize(pouch,playerEditorCategories[i])!=raw)return GE_STALE;
    }
    for(unsigned i=0;i<3;i++){
        if(lists[i]){
            int32_t raw=cmd->player.slots[i]+(i==0?special:0);
            playerEditor.setMemberInt(data,raw,lists[i],PEDIT_SLOT_COUNT);
        }
    }
    return GE_PENDING;
}

static GameEditorStatus player_editor_apply(void *player,const GameEditorCommand *cmd) {
    if(!player||!cmd||cmd->kind!=GE_PLAYER_APPLY||(unsigned)cmd->group>=GE_GROUP_COUNT||!cmd->changed)return GE_INVALID;
    GameEditorPlayer live;
    player_editor_read(player,&live);
    uint32_t group=1u<<(unsigned)cmd->group;
    if(!(live.readable&group))return GE_UNAVAILABLE;
    if(!(live.writable&group))return cmd->group==GE_ENERGY?GE_PROTECTED:GE_BUSY;
    void *data=*playerEditor.data;
    if(!data)return GE_UNAVAILABLE;
    switch(cmd->group){
        case GE_LIFE:return player_editor_life_apply(player,cmd,&live);
        case GE_STAMINA:return player_editor_stamina_apply(player,data,cmd,&live);
        case GE_ENERGY:
            if(cmd->changed!=1||cmd->player.batteryCells<3||cmd->player.batteryCells>48)return GE_INVALID;
            playerEditor.setFloat(data,1000.0f*cmd->player.batteryCells,PEDIT_MAX_ENERGY);
            return GE_PENDING;
        case GE_BUFF:return player_editor_buff_apply(player,cmd,&live);
        case GE_SLOTS:return player_editor_slots_apply(data,cmd,&live);
        case GE_STABLE:
            /* The gift flow performs S32 arithmetic on the unspent amount. */
            if(cmd->changed!=1||cmd->player.stablePoints<0||cmd->player.stablePoints>999999)return GE_INVALID;
            playerEditor.setInt(data,cmd->player.stablePoints,PEDIT_STABLE_POINTS);
            return GE_PENDING;
        case GE_RUPEES: {
            int32_t amount=cmd->player.rupees;
            if(cmd->changed!=1||amount<0||amount>PEDIT_MAX_RUPEES)return GE_INVALID;
            PlayerEditorHandle status={0};
            if(!(playerEditor.root(data,&status,PEDIT_PLAYER_STATUS)&1))return GE_UNAVAILABLE;
            playerEditor.setMemberInt(data,amount,&status,PEDIT_RUPEES);
            return GE_PENDING;
        }
        default:return GE_INVALID;
    }
}

static int player_editor_install(Module *m) {
    memset(&playerEditor,0,sizeof playerEditor);
    if(!m||!m->base||m->size<0x3ad66b8)return 0;
    static const struct {uint64_t address;uint32_t word,groups;} guards[]={
        {0x4561c,0x340007a2,(1u<<GE_LIFE)|(1u<<GE_ENERGY)},
        {0x4f8d80,0xf9417d00,1u<<GE_LIFE},
        {0x1ba0d98,0xb940042a,1u<<GE_LIFE},
        {0x1ba0dc8,0x7940214a,1u<<GE_LIFE},
        {0x440a6c,0xb9000909,1u<<GE_LIFE},
        {0x4417b4,0xb900092a,1u<<GE_LIFE},
        {0x440aa8,0xb9000909,1u<<GE_LIFE},
        {0x44166c,0xf94c1e69,1u<<GE_LIFE},
        {0x31d394,0xbd407662,1u<<GE_STAMINA},
        {0x31d3a0,0xbd007660,1u<<GE_STAMINA},
        {0x31d320,0xbd407a60,1u<<GE_STAMINA},
        {0x31d484,0xbd403a60,1u<<GE_STAMINA},
        {0x31d49c,0xbd007a60,1u<<GE_STAMINA},
        {0x1cd9afc,0xb9400429,1u<<GE_STAMINA},
        {0x31d2a0,0x940000a1,1u<<GE_STAMINA},
        {0x31d588,0x54000900,1u<<GE_STAMINA},
        {0x1bd1068,0x8b080260,1u<<GE_STAMINA},
        {0x5b92cc,0x340007c2,(1u<<GE_STAMINA)|(1u<<GE_ENERGY)},
        {0x31d824,0xd100c3ff,(1u<<GE_STAMINA)|(1u<<GE_ENERGY)|(1u<<GE_BUFF)},
        {0x1cce980,0x97993ae9,1u<<GE_ENERGY},
        {0x1952770,0xf940b100,1u<<GE_BUFF},
        {0xdce4b8,0xb9017a69,1u<<GE_BUFF},
        {0x439fe0,0xa9bd7bfd,1u<<GE_BUFF},
        {0x43a0a8,0xa9007ebf,1u<<GE_BUFF},
        {0x43a064,0xa9007ebf,1u<<GE_BUFF},
        {0x1b2e3ac,0xb9400428,1u<<GE_BUFF},
        {0x1b2e454,0xb901594b,1u<<GE_BUFF},
        {0x1b2e460,0xbd015d40,1u<<GE_BUFF},
        {0x16ee70,0xd10103ff,(1u<<GE_BUFF)|(1u<<GE_STABLE)},
        {0x61fdd0,0x34000b22,1u<<GE_STABLE},
        {0x1cad1e4,0x97a5cafb,1u<<GE_STABLE},
        {0x3cffe8,0x34000262,(1u<<GE_SLOTS)|(1u<<GE_RUPEES)},
        {0x710a20,0xd10103ff,1u<<GE_RUPEES},
        {0x2099868,0x9799dc6e,1u<<GE_RUPEES},
        {0x20998a0,0x9783594b,1u<<GE_RUPEES},
        {0x16fdcc,0xd10103ff,(1u<<GE_SLOTS)|(1u<<GE_RUPEES)},
        {0x19f9d4,0xd10103ff,1u<<GE_SLOTS},
        {0x2687358,0x4b080015,1u<<GE_SLOTS},
        {0x209f650,0x978341df,1u<<GE_SLOTS},
        {0x282ed8,0x34000563,1u<<GE_SLOTS},
        {0x6e76d0,0xd10143ff,1u<<GE_SLOTS},
        {0xca557c,0x51002428,1u<<GE_SLOTS},
        {0xd61d6c,0xd10103ff,1u<<GE_SLOTS},
        {0xd61a80,0x51002028,1u<<GE_SLOTS},
    };
    uint32_t mask=(1u<<GE_GROUP_COUNT)-1;
    for(unsigned i=0;i<sizeof guards/sizeof *guards;i++){
        uint32_t word=0;
        if(guards[i].address+sizeof word<=m->text_end)
            memcpy(&word,m->base+guards[i].address,sizeof word);
        if(word!=guards[i].word)mask&=~guards[i].groups;
    }
    playerEditor.data=(void **)(m->base+0x3ad66b0);
    playerEditor.pouch=(void **)(m->base+0x3a81678);
    playerEditor.lifeVtable=(uintptr_t)(m->base+0x36756a0);
    playerEditor.effectVtable=(uintptr_t)(m->base+0x366e0d8);
    playerEditor.setLife=(void *)(m->base+0x1ba0d98);
    playerEditor.setStaminaExtra=(void *)(m->base+0x1cd9afc);
    playerEditor.applyBuff=(void *)(m->base+0x1b2e3ac);
    playerEditor.tickBuff=(void *)(m->base+0x439fe0);
    playerEditor.getBool=(void *)(m->base+0x4561c);
    playerEditor.getInt=(void *)(m->base+0x61fdd0);
    playerEditor.getFloat=(void *)(m->base+0x5b92cc);
    playerEditor.setInt=(void *)(m->base+0x16ee70);
    playerEditor.setFloat=(void *)(m->base+0x31d824);
    playerEditor.root=(void *)(m->base+0x3cffe8);
    playerEditor.getMemberInt=(void *)(m->base+0x710a20);
    playerEditor.getSpecialWeapons=(void *)(m->base+0x19f9d4);
    playerEditor.setMemberInt=(void *)(m->base+0x16fdcc);
    playerEditor.slot=(void *)(m->base+0x282ed8);
    playerEditor.getName=(void *)(m->base+0x6e76d0);
    playerEditor.pouchList=(void *)(m->base+0xd61a80);
    playerEditor.pouchSize=(void *)(m->base+0xd61d6c);
    playerEditor.pouchMax=(void *)(m->base+0xca557c);
    playerEditor.supported=mask;
    fprintf(stderr,"[editors] 1.4.3 supported player groups %#x\n",mask);
    return mask!=0;
}
