/* Actual1.4.3 call sites and branch consumers; no game services or gameplay. */
#include <TargetConditionals.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdatomic.h>
#include <sys/mman.h>
#include <libkern/OSCacheControl.h>
#include "runtime.h"
#include "common/cheats.h"
static _Atomic int requested[CHEAT_COUNT],available[CHEAT_COUNT];
int runtime_cheat_enabled(int k){return atomic_load(&available[k])&&atomic_load(&requested[k]);}
void runtime_cheat_available_set(int k,int v){atomic_store(&available[k],v);}
void runtime_cheat_set(int k,int v){atomic_store(&requested[k],v);}
void *runtime_hle_wrap_named(void *f,const char *n){(void)n;return f;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_shrine_v143.h"
extern int shrine_call(void*,void*,uint8_t*,uint32_t);
extern int shrine_capsule_category(void*,void*,void*);
extern int shrine_capsule_menu(void*,void*);
static unsigned checks,sceneCalls,readCalls,stateCalls,ownershipCalls,categoryCalls;
static int inside,capsuleEnabled,readSuccess,stateAllowed,owned,ownershipSuccess,categoryBlocked,categorySuccess;
static int actionAllowed;
static unsigned char manager[32],pouch[32],profile[16];
static unsigned char menu[0x200],menuButton[32];
static uint32_t expectedHash=0x1c96382f;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static int native_scene(void){sceneCalls++;return inside;}
static int native_read(void *m,uint8_t *out,uint32_t hash){
    CHECK(m==manager);CHECK(hash==expectedHash);readCalls++;
    if(readSuccess)*out=(uint8_t)capsuleEnabled;
    return readSuccess;
}
static int native_state(void *actor){CHECK(actor==pouch);stateCalls++;return stateAllowed;}
static int native_struct(void *m,void *out,uint32_t hash){
    CHECK(m==manager);CHECK(hash==0x060890b0);memset(out,0,16);return ownershipSuccess;
}
static int native_struct_bool(void *m,uint8_t *out,void *handle,uint32_t hash){
    CHECK(m==manager);CHECK(handle);
    if(hash==0x04233713){ownershipCalls++;*out=(uint8_t)owned;return ownershipSuccess;}
    CHECK(hash==0xe1754905);CHECK(handle==profile);categoryCalls++;*out=(uint8_t)categoryBlocked;return categorySuccess;
}
static void *native_profile(void *m,unsigned category){CHECK(m==pouch);CHECK(category==7);return profile;}
static int native_action(void *m){CHECK(m==pouch);return actionAllowed;}
static int native_button(void *m,unsigned index,unsigned enabled){CHECK(m==menuButton);CHECK(index==0);CHECK(enabled<=1);return (int)enabled;}
static void word(Module *m,uint64_t at,uint32_t v){memcpy(m->base+at,&v,4);}
static void pointer(Module *m,uint64_t at,const void *v){memcpy(m->base+at,&v,8);}
static void native_stub(Module *m,uint64_t at,void *f){word(m,at,0x58000050);word(m,at+4,0xd61f0200);pointer(m,at+8,f);}
static void resume(Module *m,uint64_t at){word(m,at,0xf94023fe);word(m,at+4,0xd65f03c0);}
static void outcome(Module *m,uint64_t at,unsigned value){word(m,at,0x52800000|(value<<5));resume(m,at+4);}
static void seal(Module *m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
int main(int argc,char **argv){
    CHECK(argc==2);FILE *f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);
    void *input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
    Module m={.name="offline-shrine",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
    m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);
    pthread_jit_write_protect_np(0);memcpy(m.base,input,size);cheats_shrine_install(&m);
    CHECK(atomic_load(&available[CHEAT_SHRINE_UNLOCK]));CHECK(!runtime_cheat_enabled(CHEAT_SHRINE_UNLOCK));
    /* No patch to global scene classification, Amiibo, ownership, item capacity/debit or Autobuild costs. */
    const uint64_t unchanged[]={0x4cb1a0,0x1f87c98,0x1d0af20,0x20ac080,0x209b754,0x1d40bf4,0x1d3c52c};
    for(unsigned i=0;i<sizeof unchanged/sizeof*unchanged;i++)CHECK(!memcmp(m.base+unchanged[i],(uint8_t*)input+unchanged[i],64));
    native_stub(&m,0x4cb1a0,native_scene);native_stub(&m,0x4561c,native_read);
    /* Every actual installed capsule BL forwards the original manager/hash/output and read status.
       Off/on/off and overworld false flags exercise the scoped override instead of a global bool setter. */
    for(unsigned i=0;i<sizeof cheat_shrine_sites/sizeof*cheat_shrine_sites;i++)if(cheat_shrine_sites[i].capsule)resume(&m,cheat_shrine_sites[i].site+4);
    seal(&m);
    for(unsigned pass=0;pass<3;pass++)for(inside=0;inside<2;inside++)for(capsuleEnabled=0;capsuleEnabled<2;capsuleEnabled++)for(readSuccess=0;readSuccess<2;readSuccess++){
        runtime_cheat_set(CHEAT_SHRINE_UNLOCK,pass==1);
        for(unsigned i=0;i<sizeof cheat_shrine_sites/sizeof*cheat_shrine_sites;i++)if(cheat_shrine_sites[i].capsule){
            uint8_t out=0x55;unsigned beforeRead=readCalls,beforeScene=sceneCalls;
            CHECK(shrine_call(m.base+cheat_shrine_sites[i].site,manager,&out,expectedHash)==readSuccess);
            int overrides=readSuccess&&!capsuleEnabled&&pass==1;
            CHECK(out==(readSuccess?(capsuleEnabled||(overrides&&inside)):0x55));
            CHECK(readCalls==beforeRead+1);CHECK(sceneCalls==beforeScene+(unsigned)overrides);
        }
    }
    /* A wrong field hash remains native even at one of these sites. */
    runtime_cheat_set(CHEAT_SHRINE_UNLOCK,1);inside=1;capsuleEnabled=0;readSuccess=1;expectedHash=0x12345678;
    uint8_t out=0;CHECK(shrine_call(m.base+0x2178c04,manager,&out,expectedHash)==1);CHECK(out==0);expectedHash=0x1c96382f;
    pthread_jit_write_protect_np(0);
    /* Restore actual quick-select branch code after the raw call ABI checks above. */
    memcpy(m.base+0x2125b7c,(uint8_t*)input+0x2125b7c,0x54);
    word(&m,0x2125bd0,0x2a1c03e0);resume(&m,0x2125bd4);
    native_stub(&m,0xd61a80,native_profile);native_stub(&m,0x1b02f8,native_struct_bool);
    /* Autobuild admission runs its original full prologue, shrine branch, state branch and OWNERSHIP
       function1d0af20, including that function's original failure/false branches. Only service boundaries
       read synthetic GameData; unowned or restricted players are never admitted by the shrine toggle. */
    native_stub(&m,0x1d0ad90,native_state);native_stub(&m,0x3cffe8,native_struct);
    pointer(&m,0x395dff0,m.base+0x4700000);pointer(&m,0x4700000,manager);
    memcpy(m.base+0x2178c08,(uint8_t*)input+0x2178c08,8);
    native_stub(&m,0x20aff18,native_action);native_stub(&m,0x2113874,native_button);resume(&m,0x2178c34);
    pointer(&m,0x39601e8,m.base+0x4700010);pointer(&m,0x4700010,pouch);
    void *menuButtonPointer=menuButton;memcpy(menu+0x1f0,&menuButtonPointer,8);
    outcome(&m,0x2181660,1);outcome(&m,0x2181718,0);
    outcome(&m,0x7113dc,1);outcome(&m,0x7113f4,0);seal(&m);
    void *managerPointer=manager,*pouchPointer=pouch;
    int(*admission)(void*,int,uint8_t*)=(void*)(m.base+0x1d015e0);
    for(unsigned pass=0;pass<3;pass++)for(inside=0;inside<2;inside++){
        runtime_cheat_set(CHEAT_SHRINE_UNLOCK,pass==1);
        int shrineAllowed=!inside||pass==1;
        CHECK(shrine_call(m.base+0x2181600,NULL,NULL,0)==shrineAllowed);
        CHECK(shrine_call(m.base+0x7113d4,NULL,NULL,0)==shrineAllowed);
        for(stateAllowed=0;stateAllowed<2;stateAllowed++)for(owned=0;owned<2;owned++)for(ownershipSuccess=0;ownershipSuccess<2;ownershipSuccess++){
            out=0;unsigned beforeState=stateCalls,beforeOwned=ownershipCalls;
            CHECK(admission(pouch,0,&out)==(shrineAllowed&&stateAllowed&&owned&&ownershipSuccess));
            CHECK(stateCalls==beforeState+(unsigned)shrineAllowed);
            CHECK(ownershipCalls==beforeOwned+(unsigned)(shrineAllowed&&stateAllowed&&ownershipSuccess));
            CHECK(out==(shrineAllowed&&stateAllowed&&(!owned||!ownershipSuccess)));
        }
        for(capsuleEnabled=0;capsuleEnabled<2;capsuleEnabled++)for(readSuccess=0;readSuccess<2;readSuccess++)for(categoryBlocked=0;categoryBlocked<2;categoryBlocked++)for(categorySuccess=0;categorySuccess<2;categorySuccess++){
            int enabled=capsuleEnabled||(inside&&pass==1),expected=!readSuccess?0:(!enabled?6:(categoryBlocked&&categorySuccess?9:6));
            unsigned before=categoryCalls;
            CHECK(shrine_capsule_category(m.base+0x2125b68,&managerPointer,&pouchPointer)==expected);
            CHECK(categoryCalls==before+(unsigned)(readSuccess&&enabled));
        }
        for(capsuleEnabled=0;capsuleEnabled<2;capsuleEnabled++)for(readSuccess=0;readSuccess<2;readSuccess++)for(actionAllowed=0;actionAllowed<2;actionAllowed++){
            int enabled=readSuccess&&(capsuleEnabled||(inside&&pass==1));
            CHECK(shrine_capsule_menu(m.base+0x2178be8,menu)==(enabled&&actionAllowed));
        }
    }
    pthread_jit_write_protect_np(0);
    /* Every instruction guard rejects the coupled feature before changing any of its eight call sites. */
    unsigned n=sizeof cheat_shrine_sites/sizeof*cheat_shrine_sites,g=sizeof cheat_shrine_guards/sizeof*cheat_shrine_guards;
    for(unsigned corrupt=0;corrupt<n+g;corrupt++){
        memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;
        uint64_t at=corrupt<n?cheat_shrine_sites[corrupt].site:cheat_shrine_guards[corrupt-n].site;
        word(&m,at,0xd503201f);runtime_cheat_available_set(CHEAT_SHRINE_UNLOCK,0);runtime_cheat_set(CHEAT_SHRINE_UNLOCK,1);cheats_shrine_install(&m);
        CHECK(!atomic_load(&available[CHEAT_SHRINE_UNLOCK]));CHECK(!runtime_cheat_enabled(CHEAT_SHRINE_UNLOCK));
        for(unsigned i=0;i<n;i++)CHECK(*(uint32_t*)(m.base+cheat_shrine_sites[i].site)==(at==cheat_shrine_sites[i].site?0xd503201fu:cheat_shrine_sites[i].expected));
    }
    memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;cheats_shrine_install(&m);CHECK(!atomic_load(&available[CHEAT_SHRINE_UNLOCK]));
    for(unsigned i=0;i<n;i++)CHECK(*(uint32_t*)(m.base+cheat_shrine_sites[i].site)==cheat_shrine_sites[i].expected);
    CHECK(!cheat_hook_call(&m,0,0,NULL,NULL,0));free(input);munmap(m.base,m.size);
    printf("PASS: %u native ARM64 shrine assertions (5 capsule reads,actual quick-select/context-menu gates,Autobuild admission/wheel/hint,native ownership failure,other player/category restrictions,overworld,off/on/off,44 guards,allocation failure). No gameplay.\n",checks);
    return 0;
}
