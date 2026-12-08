/* Exercise the guarded 1.4.3 targeting patches with synthetic actors and native-call fixtures. */
#include <TargetConditionals.h>
#include <assert.h>
#include <libkern/OSCacheControl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "common/cheats.h"
typedef struct { uint64_t file_size,size,patch_off,text_end,runtime_code_off; uint8_t *base; } Module;
typedef struct { void *actor; uint8_t owns,padding[7]; } CheatOneHitActor;

static _Atomic int enabled;
static int available;
const _Atomic int *runtime_cheat_switch(int index) { assert(index==CHEAT_NO_AGGRO); return &enabled; }
void runtime_cheat_available_set(int index,int value) { assert(index==CHEAT_NO_AGGRO); available=value; }
void *runtime_hle_wrap_named(void *f,const char *name) { (void)name; return f; }
static void write32(void *b,size_t off,uint32_t n) { memcpy((uint8_t *)b+off,&n,4); }
static void write_ptr(void *b,size_t off,uintptr_t n) { memcpy((uint8_t *)b+off,&n,sizeof n); }
#define PTR(object,offset,value) write_ptr(object,offset,(uintptr_t)(value))
static uint32_t pickup_word(const void *b,size_t off) { uint32_t n; memcpy(&n,(const uint8_t *)b+off,4); return n; }
static uintptr_t pickup_ptr(const void *b,size_t off) { uintptr_t n; memcpy(&n,(const uint8_t *)b+off,sizeof n); return n; }
static uint32_t branch(uint64_t pc,uint64_t to) {
    int64_t delta=(int64_t)(to-pc);
    assert(!(delta&3) && delta>=-0x8000000 && delta<0x8000000);
    return 0x14000000|((delta>>2)&0x3ffffff);
}

enum { GAME_ACTOR_NAME=0x218 };
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_no_aggro_v143.h"

static uint8_t hero[0x230], heroParts[0x400], player[0x20];
static uint8_t enemy[0x230], parts[0x4b8], affiliation[0x30], target[0x28+18*0xe8], receiver[0x20], events[0xb0];
static uint8_t otherActor[0x230];
static int updates, copies, discoveries, clears, releases;
static uint8_t *target_info(const void *component,unsigned slot) {
    assert(component==target && slot<18);
    return (uint8_t *)component+0x28+slot*0xe8;
}
static void set_target(unsigned slot,unsigned type,const void *actor) {
    uint8_t *info=target_info(target,slot);
    info[0xe2]=type;
    PTR(info,8,actor);
}
static const void *target_link(const uint8_t *info) { assert(info[0xe2]==2); return info+8; }
static void resolve_link(const void *link,CheatOneHitActor *resolved) {
    resolved->actor=(void *)pickup_ptr(link,0);
    resolved->owns=resolved->actor!=NULL;
}
static void release_link(CheatOneHitActor *resolved) { assert(resolved->owns==!!resolved->actor); ++releases; }
static void clear_target(uint8_t *info,unsigned a,unsigned b) { assert(!a && !b); info[0xe2]=0; ++clears; }
static void native_update(void *component,const void *frame) { assert(component==target && frame==events); ++updates; }
static void native_copy(uint8_t *dest,const uint8_t *source) { assert(dest && source); ++copies; }
static int native_discover(const void *perception,const void *position) {
    assert(perception==receiver && position==events);
    ++discoveries;
    return 1;
}
static const void *owner(const void *node) { assert(node==events); return enemy; }

static void stock_fixture(Module *m,uint64_t address,void *callback) {
    write32(m->base,address,0x58000050); /* ldr x16, +8 */
    write32(m->base,address+4,0xd61f0200);
    PTR(m->base,address+8,callback);
}

int main(int argc,char **argv) {
    (void)cheat_hook_call;
    assert(argc==2);
    FILE *input=fopen(argv[1],"rb");
    assert(input && !fseek(input,0,SEEK_END));
    Module m={.file_size=(uint64_t)ftell(input),.text_end=0x2bb9c00,.runtime_code_off=0x3c00000};
    m.size=m.runtime_code_off+0x10000;
    uint8_t *image=malloc(m.file_size);
    assert(image && !fseek(input,0,SEEK_SET) && fread(image,1,m.file_size,input)==m.file_size);
    fclose(input);
    m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);
    assert(m.base!=MAP_FAILED);
    pthread_jit_write_protect_np(0);
    memcpy(m.base,image,m.file_size);
    free(image);

    uint32_t stockSite=pickup_word(m.base,0x25a2170);
    write32(m.base,0x25a2170,0xd503201f);
    install_no_aggro(&m);
    assert(!available && pickup_word(m.base,0x421004)==0x94004193);
    write32(m.base,0x25a2170,stockSite);
    install_no_aggro(&m);
    assert(available && pickup_word(m.base,0x421004)!=0x94004193 && pickup_word(m.base,0x25a2170)!=stockSite);

    uint64_t gate=cheatStubTop+16;
    void (*tick)(void *,const void *)=(void *)(m.base+gate);
    int (*discover)(const void *,const void *)=(void *)(m.base+gate+2*48);
    stock_fixture(&m,0x431650,(void *)native_update);
    stock_fixture(&m,0x1bc7508,(void *)native_discover);
    PTR(m.base,0x3ada558,events);
    sys_icache_invalidate(m.base,m.size);
    pthread_jit_write_protect_np(1);
    noAggroTargetInfo=target_info;
    noAggroTargetLink=target_link;
    noAggroResolveLink=resolve_link;
    noAggroReleaseLink=release_link;
    noAggroClearTarget=clear_target;
    noAggroNativeUpdate=native_update;
    noAggroNativeCopy=native_copy;
    noAggroNativeDiscover=native_discover;
    noAggroAINBOwner=owner;
    PTR(hero,0x228,heroParts);
    PTR(heroParts,0x3a8,player);
    PTR(player,0x18,hero);
    PTR(enemy,0x228,parts);
    PTR(enemy,GAME_ACTOR_NAME,"Enemy_Bokoblin_Junior");
    PTR(parts,0x158,parts);
    PTR(parts,0xf0,affiliation);
    PTR(parts,0x4b0,target);
    PTR(receiver,0x18,enemy);
    PTR(target,0x18,enemy);
    write32(affiliation,0x28,1);
    set_target(NO_AGGRO_MAIN,2,hero);
    set_target(NO_AGGRO_BATTLE_0,2,hero);
    set_target(NO_AGGRO_BATTLE_1,2,NULL); /* Expired link. */
    set_target(NO_AGGRO_NEXT_ATTACK,2,otherActor);
    set_target(12,2,hero); /* A scheduled NPC slot. */

    tick(target,events);
    assert(discover(receiver,events)==1 && updates==1 && discoveries==1 && !clears && !releases);
    atomic_store(&enabled,1);
    tick(target,events);
    assert(discover(receiver,events)==0 && updates==2 && discoveries==1 && clears==2 && releases==4);
    assert(target_info(target,NO_AGGRO_NEXT_ATTACK)[0xe2]==2 && target_info(target,12)[0xe2]==2);

    no_aggro_copy_target(target_info(target,NO_AGGRO_MAIN),target_info(target,12),events);
    assert(copies==0);
    no_aggro_copy_target(target_info(target,12),target_info(target,12),events);
    no_aggro_copy_target(target_info(target,NO_AGGRO_MAIN),target_info(target,NO_AGGRO_NEXT_ATTACK),events);
    assert(copies==2);

    set_target(NO_AGGRO_MAIN,2,hero);
    write32(affiliation,0x28,5);
    tick(target,events);
    assert(discover(receiver,events)==1 && clears==2);
    write32(affiliation,0x28,1);
    PTR(events,0x58,events);
    tick(target,events);
    assert(discover(receiver,events)==1 && clears==2);
    PTR(events,0x58,NULL);
    atomic_store(&enabled,0);
    tick(target,events);
    assert(discover(receiver,events)==1 && clears==2);
    puts("1.4.3 No Aggro guards, off/on veneers, scoped target removal, and event fallback passed");
    return 0;
}
