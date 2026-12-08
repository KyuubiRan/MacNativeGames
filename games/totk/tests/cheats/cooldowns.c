/* Execute the original timer update and its patched decrement on ARM64. */
#include <TargetConditionals.h>
#include <assert.h>
#include <libkern/OSCacheControl.h>
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "runtime.h"
#include "common/cheats.h"

static _Atomic int requested[CHEAT_COUNT],available[CHEAT_COUNT];
const _Atomic int *runtime_cheat_switch(int index) {return &requested[index];}
void runtime_cheat_available_set(int index,int value) {atomic_store(&available[index],value);}
int runtime_cheat_enabled(int index) {return atomic_load(&available[index])&&atomic_load(&requested[index]);}
void *runtime_hle_wrap_named(void *fn,const char *name) {(void)name;return fn;}
static uint32_t branch(uint64_t pc,uint64_t target) {
    int64_t offset=(int64_t)target-(int64_t)pc;
    assert(!(offset&3)&&offset>=-0x8000000&&offset<0x8000000);
    return 0x14000000u|((offset>>2)&0x3ffffffu);
}
#define TOTK_GAME_V143 1
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_cooldowns_v143.h"

static unsigned checks,recovered,notifications,writes;
static float swordTime,otherTime;
static uint8_t data[0x200];
#define CHECK(test) do {checks++;if(!(test)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#test);abort();}} while(0)
static int read_float(void *root,float *value,uint32_t hash) {
    CHECK(root==data);
    if(hash==0x02eaa29d){*value=swordTime;return 1;}
    if(hash==0x98192dc5){*value=otherTime;return 1;}
    return 0;
}
static int write_float(void *root,uint32_t hash,float value) {
    CHECK(root==data);
    if(hash==0x02eaa29d){swordTime=value;writes++;return 1;}
    CHECK(hash==0x98192dc5);
    otherTime=value;
    return 1;
}
static int read_bool(void *root,uint8_t *value,uint32_t hash) {
    (void)value;(void)hash;
    CHECK(root==data);
    return 0;
}
static int saved_value(void *table,float *value,uint32_t hash,unsigned layer) {
    (void)table;(void)hash;(void)layer;
    *value=0;
    return 0;
}
static void recover(int notify) {recovered++;notifications+=(unsigned)notify;}
static void pointer(void *base,size_t offset,const void *value) {memcpy((uint8_t *)base+offset,&value,sizeof value);}
static void word(void *base,size_t offset,uint32_t value) {memcpy((uint8_t *)base+offset,&value,sizeof value);}
static void bind(Module *m,size_t at,void *fn) {
    word(m->base,at,0x58000050);
    word(m->base,at+4,0xd61f0200);
    pointer(m->base,at+8,fn);
}
int main(int argc,char **argv) {
    CHECK(argc==2);
    FILE *file=fopen(argv[1],"rb");CHECK(file);
    fseek(file,0,SEEK_END);size_t size=(size_t)ftell(file);rewind(file);
    uint8_t *original=malloc(size);CHECK(original);
    CHECK(fread(original,1,size,file)==size);fclose(file);
    Module m={.name="offline-cooldowns",.file_size=0x5000000,.size=0x5004000,
        .text_end=0x2bb9c00,.patch_off=0x4800000};
    CHECK(size<m.patch_off);
    m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);
    CHECK(m.base!=MAP_FAILED);
    pthread_jit_write_protect_np(0);memcpy(m.base,original,size);
    cheats_master_sword_recharge_install(&m);
    cheats_dragon_cooldown_install(&m);
    CHECK(atomic_load(&available[CHEAT_DRAGON_COOLDOWN]));
    CHECK(atomic_load(&available[CHEAT_MASTER_SWORD_RECHARGE]));
    CHECK(!atomic_load(&requested[CHEAT_MASTER_SWORD_RECHARGE]));

    uint8_t clock[0x138]={0},owner[0x28]={0},pause[0x18]={0};
    void *root=data;
    uintptr_t table[5]={0};
    table[4]=(uintptr_t)saved_value;
    pointer(data,0x188,table);pointer(data,0x1e8,table);
    pointer(m.base,0x395dff0,&root);
    pointer(m.base,0x3ada848,clock);
    bind(&m,0x5b92cc,read_float);
    bind(&m,0x31d824,write_float);
    bind(&m,0x4561c,read_bool);
    bind(&m,0x1fd0a44,recover);
    sys_icache_invalidate(m.base,m.size);pthread_jit_write_protect_np(1);
    void (*tick)(void *,void *)=(void *)(m.base+0x5b8e68);
    const float times[]={0,0.1f,1,30,9000,18000};
    const float deltas[]={0,0.5f,1,2,60};
    for(unsigned mode=0;mode<3;mode++)for(unsigned paused=0;paused<2;paused++)
        for(unsigned t=0;t<sizeof times/sizeof *times;t++)for(unsigned d=0;d<sizeof deltas/sizeof *deltas;d++){
            int enabled=mode==1;
            atomic_store(&requested[CHEAT_MASTER_SWORD_RECHARGE],enabled);
            owner[0x20]=(uint8_t)paused;
            swordTime=times[t];otherTime=300;
            memcpy(clock,&deltas[d],sizeof(float));
            recovered=notifications=writes=0;
            tick(owner,pause);
            float expected=paused?times[t]:enabled?0:fmaxf(0,times[t]-deltas[d]);
            CHECK(fabsf(swordTime-expected)<0.0001f);
            CHECK(otherTime==(paused?300:300-deltas[d]));
            CHECK(recovered==(!paused&&times[t]>0&&expected==0));
            CHECK(notifications==recovered);
            CHECK(writes==(!paused&&times[t]>0));
        }
    CHECK(!memcmp(m.base+0x5b924c,original+0x5b924c,0x24));
    pthread_jit_write_protect_np(0);
    const size_t invalid[]={0x5b9220,0x5b8f18,0x5b9238,0x5b9274,0x1fd0ddc};
    for(unsigned i=0;i<sizeof invalid/sizeof *invalid;i++){
        memset(m.base,0,m.size);memcpy(m.base,original,size);cheatStubTop=0;
        word(m.base,invalid[i],0xd503201f);
        cheats_master_sword_recharge_install(&m);
        CHECK(!atomic_load(&available[CHEAT_MASTER_SWORD_RECHARGE]));
        uint32_t instruction;memcpy(&instruction,m.base+0x5b9220,sizeof instruction);
        CHECK(instruction==(invalid[i]==0x5b9220?0xd503201fu:0x1e283800u));
    }
    CHECK(!cheat_hook_call(&m,0,0,NULL,NULL,0));
    free(original);munmap(m.base,m.size);
    printf("PASS: %u cooldown checks, original Master Sword timer update, native expiry handoff, pause, off/on/off and unrelated timer isolation.\n",checks);
}
