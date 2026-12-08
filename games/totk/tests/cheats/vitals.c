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
#include "v143/cheats_vitals_v143.h"
typedef struct{uint64_t x16,x17,nzcv,x8,x19;} State;
extern float vitals_call(void*,void*,void*,int,State*,float,float,float);
static unsigned tests;
#define CHECK(x) do{tests++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void write_word(Module*m,uint64_t at,uint32_t v){memcpy(m->base+at,&v,4);}
static void seal(Module*m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
static void unseal(void){pthread_jit_write_protect_np(0);}
static void state_ok(State*s,int eq,void*context){CHECK(s->x16==0x1234);CHECK(s->x17==0x5678);CHECK(s->nzcv==(eq?0x60000000:0x20000000));CHECK(s->x19==(uintptr_t)context);}
int main(int argc,char**argv){
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void*input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
 Module m={.name="offline-vital-fixtures",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);unseal();memcpy(m.base,input,size);
 cheats_vitals_install(&m);CHECK(runtime_cheat_available(CHEAT_HEALTH));CHECK(runtime_cheat_available(CHEAT_STAMINA));CHECK(!runtime_cheat_enabled(CHEAT_HEALTH));CHECK(!runtime_cheat_enabled(CHEAT_STAMINA));
 write_word(&m,0x4407d4,0xd65f03c0);write_word(&m,0x31d39c,0xd65f03c0);seal(&m);
 unsigned char actor[0x230]={0},components[0x3b0]={0},component[0x1410]={0},value[0x20]={0};
 void *ap=actor,*cp=components,*player=(void*)0x1234;memcpy(actor+0x228,&cp,8);void*state=component+0x1390;
 uint64_t marker=0xfedcba9876543210ULL;memcpy(value,&marker,8);
 // Off/on/off; valid player, NPC, absent owner/components; original flags and scratch/context registers survive.
 for(int pass=0;pass<3;pass++)for(int owner=0;owner<4;owner++)for(int eq=0;eq<2;eq++){
  int on=pass==1;void*ownerp=owner==2?NULL:ap;void*table=owner==3?NULL:cp;void*playerp=owner==0?player:NULL;
  memcpy(component+0x18,&ownerp,8);memcpy(actor+0x228,&table,8);memcpy(components+0x3a8,&playerp,8);
  runtime_cheat_set(CHEAT_HEALTH,on);runtime_cheat_set(CHEAT_STAMINA,on);
  uint32_t current=12,capacity=80;memcpy(value+8,&current,4);memcpy(value+0x18,&capacity,4);State s;
  (void)vitals_call(m.base+0x4407d0,value,component,eq?0:1,&s,3,-4,50);memcpy(&current,value+8,4);
  CHECK(current==(on&&owner==0?80u:12u));CHECK(s.x8==marker);state_ok(&s,eq,component);
  float result=vitals_call(m.base+0x31d398,value,state,eq?0:1,&s,3,-4,50);
  CHECK(result==(on&&owner==0?50.f:38.f));state_ok(&s,eq,state);
 }
 // A zero-capacity HP property is never written even when enabled.
 memcpy(component+0x18,&ap,8);memcpy(actor+0x228,&cp,8);memcpy(components+0x3a8,&player,8);runtime_cheat_set(CHEAT_HEALTH,1);
 uint32_t current=9,zero=0;memcpy(value+8,&current,4);memcpy(value+0x18,&zero,4);State s;
 (void)vitals_call(m.base+0x4407d0,value,component,0,&s,3,-4,50);memcpy(&current,value+8,4);CHECK(current==9);state_ok(&s,1,component);
 // Independent switches: enabling health must not freeze stamina, and enabling stamina must not refill HP.
 for(int health=0;health<2;health++)for(int stamina=0;stamina<2;stamina++){
  runtime_cheat_set(CHEAT_HEALTH,health);runtime_cheat_set(CHEAT_STAMINA,stamina);
  uint32_t hp=12,capacity=80;memcpy(value+8,&hp,4);memcpy(value+0x18,&capacity,4);
  (void)vitals_call(m.base+0x4407d0,value,component,0,&s,3,-4,50);memcpy(&hp,value+8,4);CHECK(hp==(health?80u:12u));
  CHECK(vitals_call(m.base+0x31d398,value,state,0,&s,3,-4,50)==(stamina?50.f:38.f));
 }
 // Native recovery remains active, including when the cheat is enabled with an empty stamina circle.
 for(int on=0;on<2;on++)for(int isplayer=0;isplayer<2;isplayer++)for(int empty=0;empty<2;empty++){
  runtime_cheat_set(CHEAT_STAMINA,on);void*pc=isplayer?player:NULL;memcpy(components+0x3a8,&pc,8);
  float initial=empty?0.f:25.f;CHECK(vitals_call(m.base+0x31d398,value,state,0,&s,3,4,initial)==initial+12.f);state_ok(&s,1,state);
 }
 // A mismatched instruction or context disables only the affected cheat, without touching its site.
 unseal();for(int bad=0;bad<4;bad++){
  memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;
  for(int k=0;k<CHEAT_COUNT;k++){runtime_cheat_available_set(k,0);runtime_cheat_set(k,1);}
  uint64_t site=bad<2?0x4407d0:0x31d398;uint64_t corrupt=bad==0?site:bad==1?site-8:bad==2?site:0x89f380;
  write_word(&m,corrupt,0xd503201f);cheats_vitals_install(&m);
  int affected=bad<2?CHEAT_HEALTH:CHEAT_STAMINA,other=bad<2?CHEAT_STAMINA:CHEAT_HEALTH;
  CHECK(!runtime_cheat_available(affected));CHECK(!runtime_cheat_enabled(affected));CHECK(runtime_cheat_available(other));
  CHECK(*(uint32_t*)(m.base+site)==(corrupt==site?0xd503201fu:bad<2?0xf9400008u:0x1f080800u));CHECK(*(uint32_t*)(m.base+corrupt)==0xd503201fu);
 }
 // Stub exhaustion rejects cleanly with both original instructions retained.
 memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;
 runtime_cheat_available_set(CHEAT_HEALTH,0);runtime_cheat_available_set(CHEAT_STAMINA,0);cheats_vitals_install(&m);
 CHECK(!runtime_cheat_available(CHEAT_HEALTH));CHECK(!runtime_cheat_available(CHEAT_STAMINA));CHECK(*(uint32_t*)(m.base+0x4407d0)==0xf9400008);CHECK(*(uint32_t*)(m.base+0x31d398)==0x1f080800);
 CHECK(!cheat_hook_call(&m,0,0xd503201f,NULL,NULL,0));
 free(input);munmap(m.base,m.size);printf("PASS: %u native ARM64 vital assertions (defaultoff, live toggles, player ownership, original FMADD, zero capacity, NZCV/x16/x17/x19, signature/layout/allocator rejection). No gameplay.\n",tests);return 0;
}
