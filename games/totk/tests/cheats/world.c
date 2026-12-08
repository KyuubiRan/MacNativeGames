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
static _Atomic int requested[CHEAT_COUNT],available[CHEAT_COUNT],effective[CHEAT_COUNT];
static void refresh(int k){atomic_store(&effective[k],atomic_load(&requested[k])&&atomic_load(&available[k]));}
int runtime_cheat_available(int k){return atomic_load(&available[k]);}
void runtime_cheat_available_set(int k,int v){atomic_store(&available[k],v);refresh(k);}
int runtime_cheat_enabled(int k){return atomic_load(&effective[k]);}
void runtime_cheat_set(int k,int v){atomic_store(&requested[k],v);refresh(k);}
const _Atomic int *runtime_cheat_switch(int k){return &effective[k];}
_Noreturn void runtime_fail(const char*m){fprintf(stderr,"%s\n",m);abort();}
void *runtime_hle_wrap_named(void*f,const char*n){(void)n;return f;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_world_v143.h"
typedef struct{uint64_t x16,x17,nzcv;} State;
extern float world_call_float(void*,int,void*,State*);
extern unsigned world_call_int(void*,int,void*,State*);
extern char world_epilogue_start[],world_epilogue_cut[],world_epilogue_end[];
static unsigned tests;
static unsigned hook_fixture(void *p,int value){return *(unsigned *)p+(unsigned)value+10;}
#define CHECK(x) do{tests++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void write_word(Module*m,uint64_t at,uint32_t v){memcpy(m->base+at,&v,4);}
static void seal(Module*m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
static void unseal(void){pthread_jit_write_protect_np(0);}
static void state_ok(State*s,int eq){CHECK(s->x16==0x1234);CHECK(s->x17==0x5678);CHECK(s->nzcv==(eq?0x60000000:0x20000000));}
int main(int argc,char**argv){
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t original=ftell(f);rewind(f);
 Module m={.name="offline-fixtures",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);
 void *input=malloc(original);CHECK(input);CHECK(fread(input,1,original,f)==original);fclose(f);unseal();memcpy(m.base,input,original);free(input);
 cheats_world_install(&m);CHECK(runtime_cheat_available(CHEAT_DURABILITY));CHECK(runtime_cheat_available(CHEAT_STEALTH));CHECK(runtime_cheat_available(CHEAT_TEMPERATURE));
 CHECK(!runtime_cheat_enabled(CHEAT_DURABILITY));CHECK(!runtime_cheat_enabled(CHEAT_STEALTH));CHECK(!runtime_cheat_enabled(CHEAT_TEMPERATURE));
 // Isolated one-instruction equipment reads; only native stub and its replayed instructions execute.
 for(int j=0;j<2;j++){
  uint64_t site=j?0x2829f4:0x282e58;write_word(&m,site-4,0xaa0003e8);write_word(&m,site+4,0x2a0103e0);write_word(&m,site+8,0xd65f03c0);seal(&m);
  uint32_t item[7]={0};item[2]=7;item[6]=25;State s;
  runtime_cheat_set(CHEAT_DURABILITY,0);CHECK(world_call_int(item,0,m.base+site-4,&s)==7);CHECK(item[2]==7);state_ok(&s,1);
  runtime_cheat_set(CHEAT_DURABILITY,1);CHECK(world_call_int(item,1,m.base+site-4,&s)==25);CHECK(item[2]==25);state_ok(&s,0);
  item[2]=7;runtime_cheat_set(CHEAT_DURABILITY,0);CHECK(world_call_int(item,0,m.base+site-4,&s)==7);CHECK(item[2]==7);state_ok(&s,1);unseal();
 }
 uint64_t wear=0x21eca9c;write_word(&m,wear-12,0xb9400008);write_word(&m,wear-8,0xb9400409);write_word(&m,wear-4,0xb940080a);write_word(&m,wear+4,0x2a0803e0);write_word(&m,wear+8,0xd65f03c0);seal(&m);
 uint32_t counter[]={50,3,4};State s;
 runtime_cheat_set(CHEAT_DURABILITY,0);CHECK(world_call_int(counter,0,m.base+wear-12,&s)==38);state_ok(&s,1);
 runtime_cheat_set(CHEAT_DURABILITY,1);CHECK(world_call_int(counter,1,m.base+wear-12,&s)==50);state_ok(&s,0);unseal();
 // Actor/component fixtures, with no game objects or game functions called.
 unsigned char actor[0x230]={0},components[0x3b0]={0},context[8]={0},world[0x160]={0};
 void *ap=actor,*cp=components,*player=(void*)0x1234;memcpy(actor+0x228,&cp,8);memcpy(context,&ap,8);memcpy(world+0x18,&ap,8);
 write_word(&m,0x4c4d18,0xd65f03c0);seal(&m);
 for(int on=0;on<2;on++)for(int isplayer=0;isplayer<2;isplayer++)for(int eq=0;eq<2;eq++){
  memcpy(components+0x3a8,isplayer?&player:&(void*){NULL},8);runtime_cheat_set(CHEAT_STEALTH,on);
  CHECK(world_call_float(actor,eq?0:1,m.base+0x4c4d14,&s)==(on&&isplayer?0.f:2.f));state_ok(&s,eq);
 }
 unseal();size_t cut=world_epilogue_cut-world_epilogue_start,total=world_epilogue_end-world_epilogue_start;
 // Preserve the B installed at the epilogue cut; replace only fixture prologue and continuation.
 memcpy(m.base+0x4cb9b4-cut,world_epilogue_start,cut);memcpy(m.base+0x4cb9c0,world_epilogue_cut+12,total-cut-12);seal(&m);
 for(int on=0;on<2;on++)for(int isplayer=0;isplayer<2;isplayer++)for(int eq=0;eq<2;eq++){
  memcpy(components+0x3a8,isplayer?&player:&(void*){NULL},8);runtime_cheat_set(CHEAT_STEALTH,on);
  CHECK(world_call_float(context,eq?0:1,m.base+0x4cb9b4-cut,&s)==(on&&isplayer?0.f:eq?2.f:6.f));state_ok(&s,eq);
 }
 unseal();
 // The native temperature branch is tested with two synthetic returns, leaving original branch decision intact.
 write_word(&m,0x1000,0xa9bf7bf3);write_word(&m,0x1004,0xaa0003f3);write_word(&m,0x1008,0xb9403008);write_word(&m,0x100c,branch(0x100c,0x1dade0));
 write_word(&m,0x1dade4,0x52800000);write_word(&m,0x1dade8,0xa8c17bf3);write_word(&m,0x1dadec,0xd65f03c0);
 write_word(&m,0x1daffc,0x52800020);write_word(&m,0x1db000,0xa8c17bf3);write_word(&m,0x1db004,0xd65f03c0);seal(&m);
 for(int on=0;on<2;on++)for(int isplayer=0;isplayer<2;isplayer++)for(int native=0;native<2;native++)for(int eq=0;eq<2;eq++){
  uint32_t flag=native?1u<<21:0;memcpy(world+0x30,&flag,4);memcpy(components+0x3a8,isplayer?&player:&(void*){NULL},8);runtime_cheat_set(CHEAT_TEMPERATURE,on);
  CHECK(world_call_int(world,eq?0:1,m.base+0x1000,&s)==(native||(on&&isplayer)));state_ok(&s,eq);uint32_t after;memcpy(&after,world+0x30,4);CHECK(after==flag);
 }
 // Exercise the shared B/BL helper itself, including a live argument-prefix instruction, without game calls.
 unseal();
 uint32_t prefix[]={0x528000e1}; /* mov w1,#7 */
 write_word(&m,0x3000,0xa9bf7bfd);write_word(&m,0x3004,branch(0x3004,0x4000)|0x80000000u);
 write_word(&m,0x3008,0xa8c17bfd);write_word(&m,0x300c,0xd65f03c0);
 CHECK(cheat_hook_call(&m,0x3004,branch(0x3004,0x4000)|0x80000000u,(void*)hook_fixture,prefix,1));
 write_word(&m,0x3020,branch(0x3020,0x4000));
 CHECK(cheat_hook_call(&m,0x3020,branch(0x3020,0x4000),(void*)hook_fixture,NULL,0));seal(&m);
 unsigned argument=40;
 CHECK(world_call_int(&argument,0,m.base+0x3000,&s)==57);
 CHECK(world_call_int(&argument,1,m.base+0x3020,&s)==51);
 unseal();CHECK(!cheat_hook_call(&m,0x3020,0xd503201f,(void*)hook_fixture,NULL,0));
 // Guard rejection and insufficient space disable safely and never overwrite the rejected instruction.
 unseal();write_word(&m,0x2000,0xd503201f);uint32_t expected=0x1e204100,onword=0x1e2703e0;
 CHECK(!cheats_world_words(&m,0x2000,&expected,1,&onword,1,CHEAT_STEALTH,0));CHECK(*(uint32_t*)(m.base+0x2000)==0xd503201f);
 write_word(&m,0x2000,expected);uint64_t savedtop=cheatStubTop;cheatStubTop=m.patch_off;CHECK(!cheats_world_words(&m,0x2000,&expected,1,&onword,1,CHEAT_STEALTH,0));CHECK(*(uint32_t*)(m.base+0x2000)==expected);cheatStubTop=savedtop;
 // Entire groups stay untouched and effectively disabled when any literal guard fails.
 f=fopen(argv[1],"rb");CHECK(f);input=malloc(original);CHECK(input);CHECK(fread(input,1,original,f)==original);fclose(f);memset(m.base,0,m.size);memcpy(m.base,input,original);free(input);cheatStubTop=0;
 for(int k=0;k<CHEAT_COUNT;k++){runtime_cheat_available_set(k,0);runtime_cheat_set(k,1);}
 write_word(&m,0x2829f4,0xd503201f);
 write_word(&m,0x4cb9b8,0xd503201f);cheats_world_install(&m);
 CHECK(!runtime_cheat_available(CHEAT_DURABILITY));CHECK(!runtime_cheat_enabled(CHEAT_DURABILITY));CHECK(runtime_cheat_available(CHEAT_TEMPERATURE));
 CHECK(*(uint32_t*)(m.base+0x21eca9c)==0x1b09a148);CHECK(*(uint32_t*)(m.base+0x282e58)==0xb9400901);
 CHECK(!runtime_cheat_available(CHEAT_STEALTH));CHECK(!runtime_cheat_enabled(CHEAT_STEALTH));
 CHECK(*(uint32_t*)(m.base+0x4c4d14)==0x1e204100);CHECK(*(uint32_t*)(m.base+0x4cb9b4)==0xa9424ff4);CHECK(*(uint32_t*)(m.base+0x4cb9b8)==0xd503201f);
 munmap(m.base,m.size);printf("PASS: %u native ARM64 fixture assertions (toggles, NPC isolation, NZCV, x16/x17, epilogue, guard/allocation rejection). No gameplay.\n",tests);return 0;
}
