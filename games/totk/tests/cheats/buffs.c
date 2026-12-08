/* Full native EffectComponent simulation, including the installed countdown hook and expiry paths.
   No game entry, profile, food consumption, or gameplay executes. */
#include <TargetConditionals.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdatomic.h>
#include <math.h>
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
void *runtime_hle_wrap_named(void*f,const char*n){(void)n;return f;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_buffs_v143.h"
extern void buff_step(void*,void*,const float*);
static void *nativeStep;
static float delta;
static unsigned forwards,tests;
static void original_timer(void*p){forwards++;buff_step(nativeStep,p,&delta);}
#define CHECK(x) do{tests++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void word(Module*m,uint64_t at,uint32_t v){memcpy(m->base+at,&v,4);}
static void ptr(void*p,size_t at,void*v){memcpy((char*)p+at,&v,8);}
static void integer(void*p,size_t at,unsigned v){memcpy((char*)p+at,&v,4);}
static unsigned getint(void*p,size_t at){unsigned v;memcpy(&v,(char*)p+at,4);return v;}
static void real(void*p,size_t at,float v){memcpy((char*)p+at,&v,4);}
static float getreal(void*p,size_t at){float v;memcpy(&v,(char*)p+at,4);return v;}
static void effect(void*p,unsigned kind,float remaining,float rate){
 integer(p,0x154,kind);integer(p,0x158,3);real(p,0x15c,remaining);real(p,0x160,-99);real(p,0x164,rate);
}
static void seal(Module*m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
int main(int argc,char**argv){
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void*input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
 Module m={.name="offline-buff-timer",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);pthread_jit_write_protect_np(0);memcpy(m.base,input,size);
 cheats_buffs_install(&m);CHECK(runtime_cheat_available(CHEAT_BUFF_TIME));CHECK(!runtime_cheat_enabled(CHEAT_BUFF_TIME));
 /* Keep the original simulation entry and both expiry clears. Stub the unrelated pause-query import and skip
    save-data publication only after the native state transitions, so no external game service executes. */
 word(&m,0xd779e4,0x52800000);word(&m,0xd779e8,0xd65f03c0);
 word(&m,0x43a068,branch(0x43a068,0x439ff8));word(&m,0x43a0ac,branch(0x43a0ac,0x439ff8));
 nativeStep=m.base+0x1b090c;buffTimerUpdate=original_timer;seal(&m);
 void(*frame)(void*,void*,unsigned)=(void*)(m.base+0x439fe0);
 unsigned char component[0x1b8]={0},actor[0x230]={0},components[0x3b0]={0},player[8]={0};
 ptr(component,0x18,actor);ptr(actor,0x228,components);ptr(components,0x160,component);ptr(components,0x3a8,player);
 const float durations[]={0.01f,0.5f,1,30,1800},deltas[]={0,0.25f,1,2},rates[]={-0.5f,-1,-2};
 for(int pass=0;pass<3;pass++)for(unsigned d=0;d<sizeof durations/sizeof*durations;d++)for(unsigned t=0;t<sizeof deltas/sizeof*deltas;t++)for(unsigned r=0;r<sizeof rates/sizeof*rates;r++){
  runtime_cheat_set(CHEAT_BUFF_TIME,pass==1);effect(component,7,durations[d],rates[r]);delta=deltas[t];unsigned before=forwards;
  frame(component,NULL,0);CHECK(forwards==before+(pass!=1));
  float expected=pass==1?durations[d]:durations[d]+deltas[t]*rates[r];
  if(expected>0.00000011920928955078125f){
   CHECK(getint(component,0x154)==7);CHECK(getint(component,0x158)==3);
   CHECK(fabsf(getreal(component,0x15c)-expected)<0.00001f);CHECK(getreal(component,0x160)==durations[d]);CHECK(getreal(component,0x164)==rates[r]);
  }else{
   CHECK(getint(component,0x154)==0);CHECK(getint(component,0x158)==0);CHECK(getreal(component,0x15c)==0);CHECK(getreal(component,0x160)==0);CHECK(getreal(component,0x164)==0);
  }
 }
 /* 120 real native simulation calls without reinitialisation: hold the active timer, then resume from that value. */
 runtime_cheat_set(CHEAT_BUFF_TIME,1);effect(component,12,0.01f,-1);delta=2;unsigned before=forwards;
 for(unsigned i=0;i<120;i++){frame(component,NULL,0);CHECK(getreal(component,0x15c)==0.01f);CHECK(getint(component,0x154)==12);}
 CHECK(forwards==before);runtime_cheat_set(CHEAT_BUFF_TIME,0);frame(component,NULL,0);CHECK(forwards==before+1);CHECK(getint(component,0x154)==0);
 /* Replacing an effect remains possible: changing the native type/strength/time is never overwritten by a snapshot. */
 runtime_cheat_set(CHEAT_BUFF_TIME,1);effect(component,3,900,-1);frame(component,NULL,0);effect(component,25,1800,-1);integer(component,0x158,2);frame(component,NULL,0);
 CHECK(getint(component,0x154)==25);CHECK(getint(component,0x158)==2);CHECK(getreal(component,0x15c)==1800);CHECK(getreal(component,0x160)==1800);
 /* Inactive and already-expired effects retain native semantics, including expiration before the timer callback. */
 effect(component,0,600,-1);before=forwards;frame(component,NULL,0);CHECK(forwards==before);CHECK(getint(component,0x154)==0);CHECK(getreal(component,0x15c)==600);
 const float expired[]={0,-1,0.00000001f};
 for(unsigned i=0;i<sizeof expired/sizeof*expired;i++){effect(component,3,expired[i],-1);before=forwards;frame(component,NULL,0);CHECK(forwards==before);CHECK(getint(component,0x154)==0);CHECK(getreal(component,0x15c)==0);}
 /* Native pause input still prevents countdown. Missing Player ownership, stale component links and null owners
    forward the same native arithmetic rather than freezing NPC or unrelated component state. */
 runtime_cheat_set(CHEAT_BUFF_TIME,0);effect(component,3,30,-1);before=forwards;frame(component,NULL,1);CHECK(forwards==before);CHECK(getreal(component,0x15c)==30);
 runtime_cheat_set(CHEAT_BUFF_TIME,1);delta=0.25f;
 for(unsigned mode=0;mode<4;mode++){
  ptr(components,0x3a8,mode==0?NULL:player);ptr(components,0x160,mode==1?NULL:component);ptr(actor,0x228,mode==2?NULL:components);ptr(component,0x18,mode==3?NULL:actor);
  effect(component,3,30,-1);before=forwards;frame(component,NULL,0);CHECK(forwards==before+1);CHECK(getreal(component,0x15c)==29.75f);CHECK(getreal(component,0x160)==30);
 }
 /* The shared timer and native new-food application are byte-identical: only the effect countdown call is patched. */
 pthread_jit_write_protect_np(0);CHECK(!memcmp(m.base+0x1b0834,(char*)input+0x1b0834,0x11c));CHECK(!memcmp(m.base+0x1b2e3ac,(char*)input+0x1b2e3ac,0x13c));
 const uint64_t corrupts[]={0x43a04c,0x439ff0,0x425528,0x43a064,0x1b0924,0x1b2e460,0x1952770};
 for(unsigned i=0;i<sizeof corrupts/sizeof*corrupts;i++){
  memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;runtime_cheat_available_set(CHEAT_BUFF_TIME,0);word(&m,corrupts[i],0xd503201f);cheats_buffs_install(&m);
  CHECK(!runtime_cheat_available(CHEAT_BUFF_TIME));CHECK(!runtime_cheat_enabled(CHEAT_BUFF_TIME));CHECK(*(uint32_t*)(m.base+0x43a04c)==(corrupts[i]==0x43a04c?0xd503201fu:0x97f5d9fau));
 }
 memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;cheats_buffs_install(&m);CHECK(!runtime_cheat_available(CHEAT_BUFF_TIME));CHECK(*(uint32_t*)(m.base+0x43a04c)==0x97f5d9fa);
 CHECK(!cheat_hook_call(&m,0,0xd503201f,NULL,NULL,0));free(input);munmap(m.base,m.size);
 printf("PASS: %u native ARM64 buff assertions (full effect simulation, off/on/off, positive freeze, resume/expiry, replacement, inactive/NPC/pause isolation, real timer arithmetic, whole-site guards). No gameplay.\n",tests);return 0;
}
