/* Exercise live and map ESP with the ActorMgr layout and checked placement reads. */
#include <assert.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {uint8_t *base;size_t size;} Module;
enum {GAME_ACTOR_NAME=0x218,GAME_ACTOR_POS=0x2b4,GAME_ACTOR_ROT=0x2c0};
static void *g_vr_headlook;
static uintptr_t pickup_ptr(const void *p,size_t off) {
    uintptr_t value;memcpy(&value,(const uint8_t *)p+off,sizeof value);return value;
}
static uint32_t pickup_word(const void *p,size_t off) {
    uint32_t value;memcpy(&value,(const uint8_t *)p+off,sizeof value);return value;
}
static int runtime_pickup_available(void) {return 1;}
static int cheat_hook_call(Module *m,uint64_t p,uint32_t from,void *to,void *scratch,unsigned count) {
    (void)m;(void)p;(void)from;(void)to;(void)scratch;(void)count;return 1;
}
#include "v143/entity_esp_v143.h"

static const uint64_t chest=1;
static const char name[]="TBox_Field_Iron";
static uint8_t opened;
static uint32_t shrineProgress=0x04a35d72;
static int lock_available=1;
static unsigned progress_reads;
static int fake_lock(void *manager) {(void)manager;return lock_available;}
static void fake_unlock(void *manager) {(void)manager;}
static int read_guid(void *data,uint8_t *flag,uint64_t id) {
    (void)data;
    progress_reads++;
    *flag=opened;
    return id==chest;
}
static const uint8_t *fake_blackboard(const uint8_t *actor) {
    return (const void *)pickup_ptr(actor,0x228);
}
static int fake_bool_index(const uint8_t *board,const char *const *key,int a,int b) {
    assert(!strcmp(*key,"IsOpened")&&!a&&!b);
    return board[0];
}
static int read_title(EspSceneName *scene) {
    assert(scene->capacity>=(int)sizeof "TitleScene");
    memcpy(scene->text,"TitleScene",sizeof "TitleScene");
    return 1;
}
static int read_enum(void *data,uint32_t *value,uint32_t hash) {
    (void)data;
    *value=hash==1?shrineProgress:0x8a88c430;
    return hash==1||hash==2;
}
static void put_ptr(void *obj,size_t offset,const void *p) {
    memcpy((uint8_t *)obj+offset,&p,sizeof p);
}
static void fake_actor(uint8_t *record,uint8_t *actor,uint8_t *link,uint8_t *placement,uint64_t id,float x) {
    uint32_t generation=2,state=4;
    float position[]={x,0,0},rotation[]={1,0,0,0,1,0,0,0,1},scale[]={1,1,1};
    put_ptr(record,0x28,actor);
    put_ptr(actor,GAME_ACTOR_NAME,name);
    put_ptr(actor,0x1a8,link);
    put_ptr(actor,0x370,placement);
    put_ptr(link,0x40,actor);
    memcpy(actor+0x10,&generation,sizeof generation);
    memcpy(actor+0x24,&state,sizeof state);
    memcpy(link+0x48,&generation,sizeof generation);
    memcpy(placement+0x88,&id,sizeof id);
    memcpy(actor+GAME_ACTOR_POS,position,sizeof position);
    memcpy(actor+GAME_ACTOR_ROT,rotation,sizeof rotation);
    memcpy(actor+0x2e4,scale,sizeof scale);
}
static void sample(uint8_t *player) {espLastSample=0;esp_tick(player);}
static void update_pose(uint8_t *player) {espLastSample=esp_clock();esp_tick(player);}

static const EspTarget *target(uint64_t id) {
    for (size_t i=0;i<espFrame.count;i++) {
        if (espFrame.targets[i].instance==id) return &espFrame.targets[i];
    }
    return NULL;
}

int main(void) {
    espImage=calloc(1,0x3add240);
    assert(espImage);
    uint8_t manager[0x48]={0},player[0x30]={0},playerActor[0x430]={0};
    uint8_t records[4][0x48]={0},actors[4][0x430]={0},links[4][0x60]={0};
    _Alignas(8) uint8_t placements[4][0x90]={0};
    void *data=&opened;
    espGameData=&data;espReadGuid=read_guid;
    liveActorImage=espImage;liveActorTryLock=fake_lock;liveActorUnlock=fake_unlock;
    atomic_store(&espAvailable,1);
    put_ptr(espImage,0x3ad6d80,manager);
    put_ptr(player,0x18,playerActor);

    const uint64_t resource=123,korok=456,trigger=789,virtualPoint=987;
    EspPlacement defs[]={
        {.actor=3,.instance=chest,.liveInstance=chest,.map=ESP_FIELD,.kind=ESP_CHEST,.progress=ESP_PROGRESS_GUID,.position={5,0,0},.scale={1,1,1}},
        {.actor=4,.instance=resource,.liveInstance=resource,.map=ESP_FIELD,.kind=ESP_RESOURCE,.position={6,0,0},.scale={1,1,1}},
        {.actor=5,.instance=korok,.liveInstance=trigger,.map=ESP_FIELD,.kind=ESP_KOROK,.position={7,0,0},.scale={1,1,1}},
        {.actor=5,.instance=virtualPoint,.map=ESP_FIELD,.kind=ESP_KOROK,.position={8,0,0},.scale={1,1,1}}};
    EspWatchedActor watched={.name="TBox_Field_Iron",.actor=3,.kind=ESP_CHEST};
    runtime_esp_configure(defs,4,&watched,1,25,1);
    sample(player);
    assert(espFrame.count==2&&!target(chest)&&!target(resource)&&target(korok)->fromMap&&target(virtualPoint)->fromMap);

    fake_actor(records[0],actors[0],links[0],placements[0],chest,9);
    fake_actor(records[1],actors[1],links[1],placements[1],resource,10);
    fake_actor(records[2],actors[2],links[2],placements[2],trigger,11);
    fake_actor(records[3],actors[3],links[3],placements[3],0,12);
    put_ptr(actors[3],GAME_ACTOR_NAME,"TitleObject");
    put_ptr(actors[3],0x370,(void *)(uintptr_t)0x30000);
    put_ptr(actors[2],GAME_ACTOR_NAME,"FldObj_KorokStartingBlock_A_01");
    put_ptr(manager,0x38,records[0]+8);
    put_ptr(records[0],0x38,records[1]);
    put_ptr(records[1],0x38,records[2]);
    put_ptr(records[2],0x38,records[3]);
    sample(player);
    assert(espFrame.count==4&&target(chest)->distance==9&&target(chest)->state==1);
    assert(target(resource)->distance==10&&!target(resource)->fromMap);
    assert(target(korok)->distance==11&&!target(korok)->fromMap&&target(virtualPoint)->fromMap);
    unsigned slowReads=progress_reads;
    float moved=13;
    memcpy(actors[0]+GAME_ACTOR_POS,&moved,sizeof moved);
    update_pose(player);
    assert(target(chest)->distance==13&&target(chest)->position[0]==13&&progress_reads==slowReads);
    lock_available=0;
    moved=15;
    memcpy(actors[0]+GAME_ACTOR_POS,&moved,sizeof moved);
    update_pose(player);
    assert(target(chest)->distance==13);
    lock_available=1;
    update_pose(player);
    assert(target(chest)->distance==15&&progress_reads==slowReads);
    uint32_t replacementGeneration=3;
    memcpy(actors[0]+0x10,&replacementGeneration,sizeof replacementGeneration);
    memcpy(links[0]+0x48,&replacementGeneration,sizeof replacementGeneration);
    update_pose(player);
    assert(!target(chest)&&progress_reads==slowReads);
    put_ptr(actors[3],0x370,(void *)(uintptr_t)0x700000000000);
    opened=1;
    sample(player);
    assert(espFrame.count==4&&target(chest)->state==2);
    float far=40;
    memcpy(actors[1]+GAME_ACTOR_POS,&far,sizeof far);
    sample(player);
    assert(!target(resource)&&espFrame.count==3);

    /* A loaded landmark outside the requested range suppresses its old map point. */
    memcpy(actors[2]+GAME_ACTOR_POS,&far,sizeof far);
    sample(player);
    assert(!target(korok)&&espFrame.count==2);
    float near=11;
    memcpy(actors[2]+GAME_ACTOR_POS,&near,sizeof near);
    runtime_esp_configure(defs,4,&watched,1,25,1);
    sample(player);
    assert(espFrame.count==3&&!target(resource)&&target(virtualPoint)->fromMap);
    uint32_t staleGeneration=4;
    memcpy(links[0]+0x48,&staleGeneration,sizeof staleGeneration);
    sample(player);
    assert(!target(chest)&&espFrame.count==2&&target(korok));

    /* Loot chests without a map placement report their live IsOpened value. */
    uint8_t board[0x1a8]={0},values[]={0,0};
    uint32_t valueCount=2;
    memcpy(board+0x198,&valueCount,sizeof valueCount);
    put_ptr(board,0x1a0,values);
    board[0]=1;
    espActorBlackboard=fake_blackboard;
    espBlackboardBoolIndex=fake_bool_index;
    put_ptr(actors[3],GAME_ACTOR_NAME,name);
    put_ptr(actors[3],0x228,board);
    unsigned savedProgressReads=progress_reads;
    sample(player);
    assert(espFrame.count==3&&target(0)->placement==UINT32_MAX&&!target(0)->fromMap&&target(0)->state==1);
    assert(progress_reads==savedProgressReads);
    values[1]=1;
    sample(player);
    assert(target(0)->state==2);
    board[0]=2;
    sample(player);
    assert(target(0)->state==0);
    put_ptr(actors[3],0x228,NULL);
    sample(player);
    assert(target(0)->state==0);

    /* Permanently placed landmarks use authored coordinates while their actor is unloaded. */
    const uint64_t shrine=345,shrineActor=678,lightroot=901;
    EspPlacement landmarks[]={
        {.actor=1,.instance=shrine,.liveInstance=shrineActor,.map=ESP_FIELD,.kind=ESP_SHRINE,
         .progress=ESP_PROGRESS_ENUM,.progressHash=1,.position={350,0,0},.scale={1,1,1}},
        {.actor=2,.instance=lightroot,.map=ESP_DEPTHS,.kind=ESP_LIGHTROOT,
         .progress=ESP_PROGRESS_ENUM,.progressHash=2,.position={10,-350,0},.scale={1,1,1}}};
    espReadEnum=read_enum;
    put_ptr(manager,0x38,NULL);
    runtime_esp_configure(landmarks,2,NULL,0,349,1);
    sample(player);
    assert(espFrame.count==0);
    runtime_esp_configure(landmarks,2,NULL,0,350,1);
    sample(player);
    assert(espFrame.count==1&&target(shrine)->fromMap&&target(shrine)->state==1&&target(shrine)->distance==350);
    shrineProgress=0x1818ec02;
    sample(player);
    assert(espFrame.count==1&&target(shrine)->fromMap&&target(shrine)->state==2);
    shrineProgress=0x62965740;
    sample(player);
    assert(espFrame.count==1&&target(shrine)->fromMap&&target(shrine)->state==4);
    fake_actor(records[0],actors[0],links[0],placements[0],shrineActor,105);
    put_ptr(records[0],0x38,NULL);
    put_ptr(manager,0x38,records[0]+8);
    sample(player);
    assert(espFrame.count==1&&!target(shrine)->fromMap&&target(shrine)->state==4&&target(shrine)->distance==105);
    put_ptr(manager,0x38,NULL);
    sample(player);
    assert(espFrame.count==1&&target(shrine)->fromMap);
    float depths=-350;
    memcpy(playerActor+GAME_ACTOR_POS+4,&depths,sizeof depths);
    sample(player);
    assert(espFrame.count==1&&target(lightroot)->fromMap&&target(lightroot)->state==1);

    float surface=0;
    memcpy(playerActor+GAME_ACTOR_POS+4,&surface,sizeof surface);
    const uint64_t dispenser=135;
    EspPlacement device={.actor=6,.instance=dispenser,.liveInstance=dispenser,.map=ESP_FIELD,.kind=ESP_DISPENSER,
        .position={20,0,0},.scale={1,1,1}};
    runtime_esp_configure(&device,1,NULL,0,25,1);
    sample(player);
    assert(espFrame.count==1&&target(dispenser)->fromMap&&target(dispenser)->distance==20);
    fake_actor(records[0],actors[0],links[0],placements[0],dispenser,9);
    put_ptr(manager,0x38,records[0]+8);
    sample(player);
    assert(espFrame.count==1&&!target(dispenser)->fromMap&&target(dispenser)->distance==9);
    memcpy(actors[0]+GAME_ACTOR_POS,&far,sizeof far);
    sample(player);
    assert(espFrame.count==0);
    put_ptr(manager,0x38,NULL);
    sample(player);
    assert(espFrame.count==1&&target(dispenser)->fromMap);

    /* Independent ranges govern fixed landmarks, live poses and global-distance inheritance. */
    const uint64_t farShrine=246;
    EspPlacement custom[]={
        {.actor=1,.instance=farShrine,.liveInstance=farShrine,.map=ESP_FIELD,.kind=ESP_SHRINE,
         .position={5000,0,0},.scale={1,1,1},.distance=5000},
        {.actor=6,.instance=dispenser,.map=ESP_FIELD,.kind=ESP_DISPENSER,
         .position={21,0,0},.scale={1,1,1},.distance=20}};
    runtime_esp_configure(custom,2,NULL,0,1000,1);
    sample(player);
    assert(espFrame.count==1&&target(farShrine)->fromMap&&target(farShrine)->distance==5000);
    float retreat=-1;
    memcpy(playerActor+GAME_ACTOR_POS,&retreat,sizeof retreat);
    update_pose(player);
    assert(espFrame.count==0);
    float origin=0;
    memcpy(playerActor+GAME_ACTOR_POS,&origin,sizeof origin);
    update_pose(player);
    assert(espFrame.count==1&&target(farShrine)->distance==5000);
    fake_actor(records[0],actors[0],links[0],placements[0],farShrine,4000);
    put_ptr(manager,0x38,records[0]+8);
    sample(player);
    assert(espFrame.count==1&&!target(farShrine)->fromMap&&target(farShrine)->distance==4000);
    float beyond=5001;
    memcpy(actors[0]+GAME_ACTOR_POS,&beyond,sizeof beyond);
    update_pose(player);
    assert(espFrame.count==0);
    sample(player);
    assert(espFrame.count==0);

    EspWatchedActor independent[]={
        {.name="Enemy_Dragon_Fire",.actor=42,.kind=ESP_ENEMY,.distance=5000},
        {.name="Item_Fruit_A",.actor=43,.kind=ESP_RESOURCE,.distance=100}};
    fake_actor(records[0],actors[0],links[0],placements[0],0,4000);
    fake_actor(records[1],actors[1],links[1],placements[1],0,1500);
    put_ptr(actors[0],GAME_ACTOR_NAME,"Enemy_Dragon_Fire");
    put_ptr(actors[1],GAME_ACTOR_NAME,"Item_Fruit_A");
    put_ptr(records[0],0x38,records[1]);
    put_ptr(records[1],0x38,NULL);
    runtime_esp_configure(NULL,0,independent,2,1000,1);
    sample(player);
    assert(espFrame.count==1&&espFrame.targets[0].actor==42&&espFrame.targets[0].distance==4000);
    memcpy(actors[0]+GAME_ACTOR_POS,&beyond,sizeof beyond);
    update_pose(player);
    assert(espFrame.count==0);
    independent[0].distance=9000;
    runtime_esp_configure(NULL,0,independent,2,5000,1);
    sample(player);
    assert(espFrame.count==0);
    float boundary=5000;
    memcpy(actors[0]+GAME_ACTOR_POS,&boundary,sizeof boundary);
    sample(player);
    assert(espFrame.count==1&&espFrame.targets[0].actor==42);
    independent[0].distance=0;
    runtime_esp_configure(NULL,0,independent,2,1000,1);
    sample(player);
    assert(espFrame.count==0);
    runtime_esp_configure(NULL,0,independent,2,5000,1);
    sample(player);
    assert(espFrame.count==1&&espFrame.targets[0].distance==5000);

    espReadScene=read_title;
    put_ptr(espImage,0x3ad76f0,manager);
    sample(player);
    assert(espFrame.count==0);
    runtime_esp_configure(NULL,0,NULL,0,0,0);
    Module unloaded={.base=espImage,.size=0};
    esp_install(&unloaded);
    free(espImage);
    puts("PASS: ESP live chest states, automatic landmarks, independent ranges through 5000 m, global inheritance and map separation.");
}
