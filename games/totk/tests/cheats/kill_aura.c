/* Run the 1.4.3 Life call veneer with fixtures for native actor links and damage dispatch. */
#include <TargetConditionals.h>
#include <assert.h>
#include <libkern/OSCacheControl.h>
#include <math.h>
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "common/cheats.h"
typedef struct { uint64_t file_size,size,patch_off,text_end,runtime_code_off; uint8_t *base; } Module;
typedef struct {void *actor; uint8_t owns,padding[7];} CheatOneHitActor;
static _Atomic int values[CHEAT_COUNT]={
    [CHEAT_KILL_AURA_RANGE]=25,[CHEAT_KILL_AURA_DAMAGE]=100,[CHEAT_KILL_AURA_INTERVAL]=10,
    [CHEAT_KILL_AURA_ENEMIES]=1,
};
static int available[CHEAT_COUNT];
static unsigned checks,prepares,commits,trace,release,destruction,killed,updates,pendingBreakDamage;
static uint64_t now=UINT64_C(1000000000);
static int gameInput=1;
static unsigned expectedDamageType=9;
#define CHECK(expression) do { ++checks; if (!(expression)) {fprintf(stderr,"failed line %d: %s\n",__LINE__,#expression);abort();} } while (0)
uint64_t runtime_now_ns(void){return now;}
int runtime_gamepad_game_input(void){return gameInput;}
int runtime_cheat_value(int i){return atomic_load(&values[i]);}
int runtime_cheat_enabled(int i){return runtime_cheat_value(i)>0;}
const _Atomic int *runtime_cheat_switch(int i){return &values[i];}
void runtime_cheat_available_set(int i,int value){available[i]=value;}
void *runtime_hle_wrap_named(void *f,const char *name){(void)name;return f;}
static void write32(void*b,size_t off,uint32_t value){memcpy((uint8_t *)b+off,&value,4);}
static void writePtr(void*b,size_t off,uintptr_t value){memcpy((uint8_t *)b+off,&value,sizeof value);}
#define PTR(object,off,value) writePtr(object,off,(uintptr_t)(value))
static uint32_t pickup_word(const void*b,size_t off){uint32_t n;memcpy(&n,(const uint8_t *)b+off,4);return n;}
static uintptr_t pickup_ptr(const void*b,size_t off){uintptr_t n;memcpy(&n,(const uint8_t *)b+off,sizeof n);return n;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);CHECK(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
enum { GAME_ACTOR_NAME=0x218,GAME_ACTOR_POS=0x2b4 };
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_kill_aura_v143.h"
#include "v143/cheats_auto_break_v143.h"

static uint8_t player[0x40], hero[0x600], heroParts[0x400], heroHolder[0x50], sceneManager[0x1f0];
static uint8_t enemy[0x600], parts[0x500], enemyHolder[0x50], affiliation[0x30], life[0x19b0], health[0x10], extension[8], vtable[0x78];
static uint8_t brain[0x68],targetInfo[0x1078],physics[0x94];
static uint8_t boneEntry[8], boneVtable[0xb0], boneComponent[8], headHolder[0x50];
static uint8_t wallExtension[0x15d4],wallCompound[0x190],wallMap[0x14];
static uint16_t wallIndices[]={0,1,UINT16_MAX,3};
static uintptr_t wallShape[1],wallShapeType[1],wallShapeVtable[1];
static unsigned wallDamageCalls,wallWakes;
static AuraActorLink emptyLink, updateArgs;
static const float actorArgs[]={0.5f,0.25f};
static unsigned actorUpdates;
static void native_prepare(void *contacts,void *context) {
    CHECK(contacts==life+0x90&&context==life+0x18d0);
    ++prepares;trace=1;
}
static int native_link(AuraActorLink *link,void *actor,unsigned mode){
    CHECK(mode==0 && actor==hero && link->generation==UINT32_MAX);
    link->holder=(uintptr_t)heroHolder;
    link->generation=pickup_word(hero,0x10);
    return 1;
}
static void native_resolve(const AuraActorLink *link,CheatOneHitActor *resolved){
    CHECK(link->holder==(uintptr_t)heroHolder);
    if (link->generation==pickup_word(hero,0x10)) {
        resolved->actor=hero;
        resolved->owns=1;
    }
}
static void native_release(CheatOneHitActor *resolved){
    CHECK(!resolved->actor || (resolved->actor==hero && resolved->owns));
    ++release;
}
static void native_cap(void *calculator,AuraDamage *result,void *component){
    CHECK(calculator==life+0x190&&component==life&&trace==(expectedDamageType==AUTO_BREAK_BOMB?0:1));
    result->cap=(int32_t)pickup_word(health,8);
    result->hasCap=1;
    trace=2;
}
static void native_source(AuraDamage *result,const AuraActorLink *source,const AuraActorLink *unused){
    CHECK(trace==2&&unused==&emptyLink&&result->affiliation[0]==12 && result->source.generation==UINT32_MAX);
    CHECK(isnan(result->sourcePosition[0])&&isnan(result->sourcePreviousPosition[0]));
    result->affiliation[0]=6;
    result->source=*source;
    trace=3;
}
static void native_extension_prepare(const void *ext,AuraDamage *result){
    CHECK(ext==extension&&result->attackClass==12&&trace==3);
    trace=4;
}
static void native_extension_finalize(const void *ext,AuraDamage *result){
    CHECK(ext==extension&&result->damageType==expectedDamageType&&trace==4);
    trace=5;
}
static void native_accept(void *calc,void *context,AuraDamage *result){
    CHECK(calc==life+0x190&&context==life+0x18d0&&trace==5);
    CHECK(result->damage==(expectedDamageType==AUTO_BREAK_BOMB?AUTO_BREAK_DAMAGE:(int)values[CHEAT_KILL_AURA_DAMAGE]*10));
    CHECK(result->damageTypes==(1u<<expectedDamageType));
    CHECK(cheat_kill_aura_result(result)&&!cheat_kill_aura_result(context));
    CHECK(result->affiliation[0]==6&&result->hasCap&&result->source.holder==(uintptr_t)heroHolder);
    CHECK(result->cap==(int)pickup_word(health,8)); /* HP has not been touched; this is only the native dispatch */
    unsigned applied=result->damage<result->cap?result->damage:result->cap;
    if (expectedDamageType==AUTO_BREAK_BOMB) {
        pendingBreakDamage=applied;
        write32(life,0x1a8,applied);
    } else {
        write32(health,8,result->cap-applied);
        if (!pickup_word(health,8)) ++killed;
    }
    ++commits;
}
static void native_update_life(void *component,void *args) {
    CHECK(component==life&&pickup_word(life,0x118)==1);
    if (args!=&updateArgs) CHECK(((float *)args)[0]==actorArgs[1]&&((float *)args)[1]==actorArgs[0]);
    ++updates;
    if (pendingBreakDamage) {
        write32(health,8,pickup_word(health,8)-pendingBreakDamage);
        pendingBreakDamage=0;
        write32(life,0x1a8,0);
        if (!pickup_word(health,8)) ++killed;
    }
}
static void native_update_actor(const uint8_t *actor,const float *args) {
    CHECK(actor==enemy&&args==actorArgs);
    ++actorUpdates;
}
static void native_destroy(AuraActorLink *link){
    CHECK(link->vtable==0x2010&&!cheat_kill_aura_result(link));
    ++destruction;
}
static const AuraActorLink *native_target_link(const uint8_t *info){
    CHECK(info[0xe2]==2);
    return (const void *)(info+8);
}
static const void *native_find_held_actor(const void *component,const char **key,int index) {
    CHECK(component==boneComponent&&!strcmp(*key,"BoneHead")&&index==0);
    return boneEntry;
}
static void native_copy_head(const void *entry,AuraActorLink *link) {
    CHECK(entry==boneEntry&&link->generation==UINT32_MAX);
    link->holder=(uintptr_t)headHolder;
    link->generation=56;
}
static void target(unsigned slot,const uint8_t *holder,uint32_t generation,uint8_t kind){
    uint8_t *info=targetInfo+0x28+slot*0xe8;
    AuraActorLink link={.holder=(uintptr_t)holder,.generation=generation};
    memcpy(info+8,&link,sizeof link);
    info[0xe2]=kind;
}
static void position(uint8_t *actor,float x,float y,float z){
    float pos[]={x,y,z};
    memcpy(actor+GAME_ACTOR_POS,pos,sizeof pos);
}
static void *wall_physics_model(const void *actor){
    CHECK(actor==enemy);
    return physics;
}
static void *wall_primary_body(void *model,int index){
    CHECK(model==physics&&index==0);
    return physics;
}
static void *wall_body_shape(void *body){
    CHECK(body==physics);
    return wallShape;
}
static void *wall_compound_type(void){return wallShapeType;}
static void *wall_cast(void *shape,void *type){
    CHECK(shape==wallShape&&type==wallShapeType);
    return wallCompound;
}
static void wall_transform(const void *compound,unsigned index,float *transform){
    CHECK(compound==wallCompound&&(index==0||index==1));
    transform[3]=index==0?-2.0f:8.0f;
}
static int wall_damage(void *state,unsigned index,int damage,int flags){
    CHECK(state==wallExtension&&index==0&&damage==AUTO_BREAK_DAMAGE&&flags==0);
    write32(state,0x14+index*4,0);
    ++wallDamageCalls;
    return 1;
}
static void wall_wake(void *body){
    CHECK(body==physics);
    ++wallWakes;
}
static void wall_test_stub(uint8_t *image,size_t offset,void *handler){
    write32(image,offset,0x58000050);
    write32(image,offset+4,0xd61f0200);
    PTR(image,offset+8,handler);
    sys_icache_invalidate(image+offset,16);
}
int main(int argc,char **argv){
    CHECK(argc==2);
    FILE *f=fopen(argv[1],"rb");
    CHECK(f);
    CHECK(!fseek(f,0,SEEK_END));
    size_t size=ftell(f);
    CHECK(!fseek(f,0,SEEK_SET));
    Module m={.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};
    m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);
    CHECK(m.base!=MAP_FAILED);
    pthread_jit_write_protect_np(0);
    void *original=malloc(size);
    CHECK(original&&fread(original,1,size,f)==size);
    memcpy(m.base,original,size);
    free(original);
    fclose(f);
    uint64_t site=0x4401d0;
    write32(m.base,site,0xd503201f);
    CHECK(!cheat_hook_call(&m,site,0xd503201f,NULL,NULL,0));
    cheats_kill_aura_install(&m);
    CHECK(!available[CHEAT_KILL_AURA]&&pickup_word(m.base,site)==0xd503201f);
    write32(m.base,site,0x940090c9);
    cheats_kill_aura_install(&m);
    CHECK(available[CHEAT_KILL_AURA]&&available[CHEAT_KILL_AURA_RANGE]&&available[CHEAT_KILL_AURA_DAMAGE]&&available[CHEAT_KILL_AURA_INTERVAL]);
    CHECK(auraFindHeldActor==(void *)(m.base+0x4fc4d8));
    CHECK(available[CHEAT_KILL_AURA_ENEMIES]&&available[CHEAT_KILL_AURA_ANIMALS]&&available[CHEAT_KILL_AURA_AGGRO]);
    CHECK(pickup_word(m.base,site)!=0x940090c9);
    uint64_t updateSite=0x41cd8c,updateBody=0x4400b0,actorUpdateBody=0x41bb20;
    write32(m.base,updateSite,0xd503201f);
    cheats_auto_break_install(&m);
    CHECK(!available[CHEAT_AUTO_BREAK]&&pickup_word(m.base,updateSite)==0xd503201f);
    write32(m.base,updateSite,0x94008cc9);
    cheats_auto_break_install(&m);
    for (int id=CHEAT_AUTO_BREAK;id<=CHEAT_AUTO_BREAK_CONTAINERS;id++) CHECK(available[id]);
    CHECK(autoBreakDestructibleWalls);
    CHECK(pickup_word(m.base,updateSite)!=0x94008cc9&&pickup_word(m.base,0x4401c0)==0x370000a8);
    CHECK(pickup_word(m.base,actorUpdateBody)!=0x6db63bef);
    write32(m.base,updateSite-4,0xa9bf7bfd);
    write32(m.base,updateSite+4,0xa8c17bfd);
    write32(m.base,updateSite+8,0xd65f03c0);
    write32(m.base,updateBody,0x58000050);
    write32(m.base,updateBody+4,0xd61f0200);
    PTR(m.base,updateBody+8,native_update_life);
    write32(m.base,actorUpdateBody+4,0x6cca3bef); /* balance the original Actor prologue */
    write32(m.base,actorUpdateBody+8,0x58000050);
    write32(m.base,actorUpdateBody+12,0xd61f0200);
    PTR(m.base,actorUpdateBody+16,native_update_actor);
    write32(m.base,0x4644f4,0x58000050);
    write32(m.base,0x4644f8,0xd61f0200);
    PTR(m.base,0x4644fc,native_prepare);
    write32(m.base,site-4,0xa9bf7bfd);
    write32(m.base,site+4,0xa8c17bfd);
    write32(m.base,site+8,0xd65f03c0);
    wall_test_stub(m.base,0x1b12dd4,native_copy_head);
    PTR(m.base,0x395d8c8,0x1000);PTR(m.base,0x395d8d0,0x2000);PTR(m.base,0x395f798,&emptyLink);
    PTR(m.base,0x3add238,sceneManager);PTR(sceneManager,0x1e8,100);
    sys_icache_invalidate(m.base,m.size);
    pthread_jit_write_protect_np(1);
    auraPrepareLife=native_prepare;auraLinkActor=native_link;auraResolveActor=native_resolve;auraReleaseActor=native_release;
    auraPrepareCap=native_cap;auraSetSource=native_source;auraAcceptDamage=native_accept;auraDestroyLink=native_destroy;
    auraTargetLink=native_target_link;
    auraFindHeldActor=native_find_held_actor;
    void (*calc)(void *,void *)=(void *)(m.base+site-4);
    void (*updateLife)(void *,void *)=(void *)(m.base+updateSite-4);
    void (*updateActor)(const uint8_t *,const float *)=(void *)(m.base+actorUpdateBody);
    #define CALC() (calc(life+0x90,life+0x18d0))
    #define UPDATE_LIFE() do {trace=0;updateLife(life,&updateArgs);} while (0)
    PTR(player,0x18,hero);PTR(hero,0x228,heroParts);PTR(heroParts,0x3a8,player);PTR(hero,0x1a8,heroHolder);
    write32(hero,0x24,4);write32(hero,0x10,123);
    PTR(life,0x18,enemy);PTR(enemy,0x228,parts);PTR(parts,0x2f8,life);PTR(parts,0xf0,affiliation);
    PTR(enemy,GAME_ACTOR_NAME,"Enemy_Test");PTR(enemy,0x1a8,enemyHolder);
    PTR(life,0x1830,health);PTR(life,0x1b0,extension);
    PTR(extension,0,vtable);PTR(vtable,0x68,native_extension_prepare);PTR(vtable,0x70,native_extension_finalize);
    write32(enemy,0x24,4);write32(enemy,0x10,55);write32(affiliation,0x28,1);write32(health,8,2400);
    cheat_kill_aura_tick(player);CALC();CHECK(commits==0&&prepares==1);
    values[CHEAT_KILL_AURA]=1;cheat_kill_aura_tick(player);
    position(enemy,0,25.1f,0);CALC();CHECK(commits==0);
    position(enemy,0,25,0);
    write32(affiliation,0x28,8);CALC();CHECK(commits==0);
    write32(affiliation,0x28,11);
    gameInput=0;CALC();CHECK(commits==0);gameInput=1;
    write32(enemy,0x5ac,0x40);CALC();CHECK(commits==0);write32(enemy,0x5ac,0);
    CALC();CHECK(commits==1&&pickup_word(health,8)==1400&&release==1&&destruction==1);
    CALC();CHECK(commits==1);
    now+=999999999;cheat_kill_aura_tick(player);CALC();CHECK(commits==1);
    now++;cheat_kill_aura_tick(player);CALC();CHECK(commits==2&&pickup_word(health,8)==400);
    values[CHEAT_KILL_AURA_INTERVAL]=1;
    now+=99999999;cheat_kill_aura_tick(player);CALC();CHECK(commits==2);
    now++;cheat_kill_aura_tick(player);CALC();CHECK(commits==3&&pickup_word(health,8)==0&&killed==1);
    now+=100000000;cheat_kill_aura_tick(player);CALC();CHECK(commits==3);
    write32(health,8,500);write32(hero,0x10,124);CALC();CHECK(commits==3&&release==4&&destruction==3);
    now+=100000000;cheat_kill_aura_tick(player);
    PTR(sceneManager,0x1e8,101);CALC();CHECK(commits==3);
    cheat_kill_aura_tick(player);CALC();CHECK(commits==4&&killed==2);

    /* The enemy and animal switches work independently, including ordinary animals without Affiliation. */
    #define PULSE() do {now+=100000000;cheat_kill_aura_tick(player);} while (0)
    values[CHEAT_KILL_AURA_ENEMIES]=0;
    values[CHEAT_KILL_AURA_AGGRO]=1;
    write32(health,8,3000);PULSE();CALC();CHECK(commits==4);
    PTR(enemy,GAME_ACTOR_NAME,"Animal_Boar_A");PTR(parts,0xf0,NULL);
    PULSE();CALC();CHECK(commits==4);
    values[CHEAT_KILL_AURA_ANIMALS]=1;
    PULSE();CALC();CHECK(commits==5);
    PTR(enemy,GAME_ACTOR_NAME,"GameRomHorse01");PULSE();CALC();CHECK(commits==6);
    PTR(enemy,GAME_ACTOR_NAME,"Npc_Test");PULSE();CALC();CHECK(commits==6);
    PTR(enemy,GAME_ACTOR_NAME,"Obj_Mineral_A_01");PULSE();CALC();CHECK(commits==6);

    /* The native TargetInfo slot getter runs from the real image. Suspicion, a position-only
       slot and hostility against a different actor never satisfy the aggro restriction. */
    PTR(enemy,GAME_ACTOR_NAME,"Enemy_Test");PTR(parts,0xf0,affiliation);
    PTR(parts,0x158,brain);PTR(parts,0x4b0,targetInfo);
    values[CHEAT_KILL_AURA_ENEMIES]=1;values[CHEAT_KILL_AURA_ANIMALS]=0;
    target(0,heroHolder,124,2);
    write32(brain,0x58,5);PULSE();CALC();CHECK(commits==6);
    write32(brain,0x58,12);target(0,enemyHolder,124,2);PULSE();CALC();CHECK(commits==6);
    target(0,heroHolder,123,2);PULSE();CALC();CHECK(commits==6);
    target(0,heroHolder,124,1);PULSE();CALC();CHECK(commits==6);
    target(13,heroHolder,124,2);PULSE();CALC();CHECK(commits==7);
    CHECK(killed==3);
    CHECK(!cheat_kill_aura_result(&life));

    /* Head callbacks can precede the body. Only the exact native BoneHead link
       of a body targeting Link qualifies, and only for the current pulse. */
    const char *headName="Enemy_Bokoblin_Bone_Junior_Head_AllDay";
    PTR(boneEntry,0,boneVtable);PTR(boneVtable,0xa8,m.base+0x1b12dd4);
    PTR(parts,0xc8,boneComponent);
    unsigned beforeBone=commits;
    PTR(enemy,GAME_ACTOR_NAME,headName);PTR(enemy,0x1a8,headHolder);
    write32(enemy,0x10,56);write32(brain,0x58,1);write32(health,8,1);
    PULSE();CALC();CHECK(commits==beforeBone);
    PTR(enemy,GAME_ACTOR_NAME,"Enemy_Bokoblin_Bone_Junior_AllDay");PTR(enemy,0x1a8,enemyHolder);
    write32(enemy,0x10,55);write32(brain,0x58,12);write32(health,8,3000);
    CALC();CHECK(commits==beforeBone+1);
    PTR(enemy,GAME_ACTOR_NAME,headName);PTR(enemy,0x1a8,headHolder);
    write32(enemy,0x10,57);write32(brain,0x58,1);write32(health,8,1);
    CALC();CHECK(commits==beforeBone+1);
    write32(enemy,0x10,56);position(enemy,0,26,0);
    CALC();CHECK(commits==beforeBone+1);
    position(enemy,0,25,0);CALC();CHECK(commits==beforeBone+2&&pickup_word(health,8)==0);
    write32(health,8,1);PULSE();CALC();CHECK(commits==beforeBone+2);
    PTR(enemy,0x1a8,enemyHolder);write32(enemy,0x10,55);

    /* Static resources skip contacts (+0x118 bit 0), then still run their native Life update. */
    values[CHEAT_KILL_AURA]=0;
    values[CHEAT_AUTO_BREAK]=1;
    values[CHEAT_AUTO_BREAK_RANGE]=25;
    values[CHEAT_AUTO_BREAK_INTERVAL]=10;
    values[CHEAT_AUTO_BREAK_MINERALS]=1;
    values[CHEAT_AUTO_BREAK_TREES]=1;
    values[CHEAT_AUTO_BREAK_WALLS]=1;
    expectedDamageType=AUTO_BREAK_BOMB;
    unsigned beforeBreak=commits;
    unsigned beforeContacts=prepares;
    write32(life,0x118,1);
    write32(health,8,40);
    PTR(enemy,GAME_ACTOR_NAME,"Obj_Mineral_D_01");
    position(enemy,0,25.1f,0);
    cheat_auto_break_tick(player);UPDATE_LIFE();CHECK(commits==beforeBreak);
    position(enemy,0,25,0);
    values[CHEAT_AUTO_BREAK_MINERALS]=0;
    UPDATE_LIFE();CHECK(commits==beforeBreak);
    values[CHEAT_AUTO_BREAK_MINERALS]=1;
    UPDATE_LIFE();beforeBreak++;CHECK(commits==beforeBreak&&pickup_word(health,8)==0&&updates==3);
    write32(health,8,40);
    UPDATE_LIFE();CHECK(commits==beforeBreak);
    now+=999999999;
    cheat_auto_break_tick(player);UPDATE_LIFE();CHECK(commits==beforeBreak);
    now++;
    PTR(enemy,GAME_ACTOR_NAME,"Obj_TreeBroadleaf_A_L");
    values[CHEAT_AUTO_BREAK_TREES]=0;
    cheat_auto_break_tick(player);UPDATE_LIFE();CHECK(commits==beforeBreak);
    values[CHEAT_AUTO_BREAK_TREES]=1;
    UPDATE_LIFE();beforeBreak++;CHECK(commits==beforeBreak&&pickup_word(health,8)==0);
    write32(health,8,6);
    now+=1000000000;
    cheat_auto_break_tick(player);
    PTR(enemy,GAME_ACTOR_NAME,"Obj_RockBroken_Miasma_A_01");
    UPDATE_LIFE();CHECK(commits==beforeBreak);
    PTR(enemy,GAME_ACTOR_NAME,"FldObj_CliffRedRock_Cave_A");
    UPDATE_LIFE();CHECK(commits==beforeBreak);
    PTR(enemy,GAME_ACTOR_NAME,"Obj_TreeBroadleaf_A_L_Trunk");
    UPDATE_LIFE();CHECK(commits==beforeBreak);
    PTR(enemy,GAME_ACTOR_NAME,"Obj_RockBroken_A_02");
    values[CHEAT_AUTO_BREAK_WALLS]=0;
    UPDATE_LIFE();CHECK(commits==beforeBreak);
    values[CHEAT_AUTO_BREAK_WALLS]=1;
    UPDATE_LIFE();beforeBreak++;CHECK(commits==beforeBreak&&pickup_word(health,8)==0);

    now+=1000000000;
    cheat_auto_break_tick(player);
    write32(health,8,40);
    PTR(enemy,GAME_ACTOR_NAME,"Kibako_Contain_01");
    UPDATE_LIFE();CHECK(commits==beforeBreak);
    values[CHEAT_AUTO_BREAK_CONTAINERS]=1;
    const char *staticContainers[]={"Obj_BoxIron_A_M_01","DgnObj_MetalBarrel_A","DgnObj_StoneBarrel_A",
        "TwnObj_BaseCampShelterBarrelSet_A_01","TwnObj_City_GerudoWoodBox_A_01","TBox_Field_Iron","BarrelBomb","Obj_KorokPot_A_01"};
    for (size_t i=0;i<sizeof staticContainers/sizeof *staticContainers;i++) {
        PTR(enemy,GAME_ACTOR_NAME,staticContainers[i]);
        UPDATE_LIFE();CHECK(commits==beforeBreak);
    }
    const char *breakableContainers[]={"Kibako_Contain_01","Barrel","Pot","Obj_BreakBoxIron"};
    for (size_t i=0;i<sizeof breakableContainers/sizeof *breakableContainers;i++) {
        now+=1000000000;
        cheat_auto_break_tick(player);
        write32(health,8,40);
        PTR(enemy,GAME_ACTOR_NAME,breakableContainers[i]);
        UPDATE_LIFE();beforeBreak++;CHECK(commits==beforeBreak&&pickup_word(health,8)==0);
    }
    values[CHEAT_AUTO_BREAK]=0;
    write32(health,8,6);
    now+=1000000000;
    unsigned beforeUpdates=updates;
    cheat_auto_break_tick(player);UPDATE_LIFE();CHECK(commits==beforeBreak&&prepares==beforeContacts&&updates==beforeUpdates+1);

    /* The lightweight Actor branch skips its Life call. Entering it still allows a
       native break on the very first callback, then only once per configured interval. */
    PTR(enemy,GAME_ACTOR_NAME,"Obj_TreeBroadleaf_A_L");
    PTR(parts,0xb0,physics);
    write32(physics,0x90,0x82);
    write32(enemy,0x3fc,1);
    write32(health,8,40);
    trace=0;updateActor(enemy,actorArgs);CHECK(commits==beforeBreak&&actorUpdates==1);
    values[CHEAT_AUTO_BREAK]=1;
    cheat_auto_break_tick(player);
    CHECK(atomic_load(&autoBreakPulseOpen));
    trace=0;updateActor(enemy,actorArgs);
    CHECK(commits==++beforeBreak&&actorUpdates==2&&pickup_word(health,8)==0);
    CHECK(pickup_word(physics,0x90)==0x84);
    write32(health,8,40);
    now+=100000000;
    cheat_auto_break_tick(player);
    CHECK(!atomic_load(&autoBreakPulseOpen));
    trace=0;updateActor(enemy,actorArgs);
    CHECK(commits==beforeBreak&&actorUpdates==3&&pickup_word(health,8)==40);
    now+=900000000;
    cheat_auto_break_tick(player);
    trace=0;updateActor(enemy,actorArgs);
    CHECK(commits==++beforeBreak&&actorUpdates==4&&pickup_word(health,8)==0);

    pthread_jit_write_protect_np(0);
    wall_test_stub(m.base,0x2af548c,(void *)wall_physics_model);
    wall_test_stub(m.base,0x456d70,(void *)wall_primary_body);
    wall_test_stub(m.base,0x298c908,(void *)wall_body_shape);
    wall_test_stub(m.base,0x190a344,(void *)wall_compound_type);
    wall_test_stub(m.base,0x2981844,(void *)wall_transform);
    wall_test_stub(m.base,0x1cc1648,(void *)wall_damage);
    wall_test_stub(m.base,0x2b8464,(void *)wall_wake);
    pthread_jit_write_protect_np(1);
    wallShape[0]=(uintptr_t)wallShapeVtable;
    wallShapeVtable[0]=(uintptr_t)wall_cast;
    PTR(wallCompound,0x188,wallMap);
    PTR(wallMap,8,wallIndices);
    write32(wallMap,0x10,4);
    PTR(life,0x1b0,wallExtension);
    PTR(wallExtension,8,enemy);
    write32(health,8,48);
    write32(wallExtension,0x15c8,0x7fc00000);
    for(unsigned i=0;i<3;i++) write32(wallExtension,0x14+i*4,48);
    position(enemy,6,0,0);
    values[CHEAT_AUTO_BREAK_RANGE]=5;
    now+=1000000000;
    cheat_auto_break_tick(player);
    PTR(enemy,GAME_ACTOR_NAME,"AutoGenerateDestructibleActorZonanium_1");
    UPDATE_LIFE();
    CHECK(!wallDamageCalls&&!wallWakes&&commits==beforeBreak);
    PTR(wallExtension,0,m.base+AUTO_BREAK_WALL_EXTENSION);
    now+=1000000000;
    cheat_auto_break_tick(player);
    PTR(enemy,GAME_ACTOR_NAME,"AutoGenerateDestructibleActorScenery_1");
    UPDATE_LIFE();
    CHECK(!wallDamageCalls&&!wallWakes&&commits==beforeBreak);
    PTR(enemy,GAME_ACTOR_NAME,"AutoGenerateDestructibleActorZonanium_1");
    UPDATE_LIFE();
    CHECK(wallDamageCalls==1&&wallWakes==1&&commits==beforeBreak);
    CHECK(pickup_word(wallExtension,0x15c8)==0);
    CHECK(pickup_word(wallExtension,0x18)==48&&pickup_word(wallExtension,0x1c)==48);
    now+=1000000000;
    cheat_auto_break_tick(player);
    UPDATE_LIFE();
    CHECK(wallDamageCalls==1&&wallWakes==1&&commits==beforeBreak);
    munmap(m.base,m.size);
    printf("PASS: %u Kill Aura and Auto Break assertions; guarded native BL, input, criteria, precision, interval, generation, scene, caps, and death pipeline hand-off. No gameplay.\n",checks);
}
