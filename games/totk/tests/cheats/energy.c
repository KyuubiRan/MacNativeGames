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
_Noreturn void runtime_fail(const char*m){fprintf(stderr,"%s\n",m);abort();}
void *runtime_hle_wrap_named(void*f,const char*n){(void)n;return f;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_energy_v143.h"
typedef struct{uint64_t x16,x17,nzcv,x19;float s1,s2;} State;
extern float energy_call(void*,void*,State*,int,float,float,float);
static unsigned tests;
#define CHECK(x) do{tests++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void write_word(Module*m,uint64_t at,uint32_t v){memcpy(m->base+at,&v,4);}
static void seal(Module*m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
static void unseal(void){pthread_jit_write_protect_np(0);}
int main(int argc,char**argv){
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void*input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
 Module m={.name="offline-energy-fixtures",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);unseal();memcpy(m.base,input,size);
 static const uint64_t sites[]={0x782518,0x782560};static const uint32_t originals[]={0x1e202828,0x1f080408};
 cheats_energy_install(&m);CHECK(runtime_cheat_available(CHEAT_ENERGY));CHECK(!runtime_cheat_enabled(CHEAT_ENERGY));
 // Keep the original LDR previous-value prefix, resulting STR, and (second path) FCMP. Return the computed S8.
 write_word(&m,0x782520,0x1e204100);write_word(&m,0x782524,0xd65f03c0);
 write_word(&m,0x78256c,0x1e204100);write_word(&m,0x782570,0xd65f03c0);seal(&m);
 unsigned char owner[0xa0]={0};void*state=owner+0x18;
 static const struct{float current,rate,delta;} cases[]={
  {100,-3,1},{100,5,1},{0,5,1},{0,-3,1},{20,3,-100},{20,3,2},
  {1,-1,1},{0,0,0},{20,0,1},{150,0.5f,-0.25f},{150,0.5f,0.25f}
 };
 for(unsigned pass=0;pass<3;pass++)for(unsigned path=0;path<2;path++)for(int correct=0;correct<2;correct++)for(unsigned c=0;c<sizeof cases/sizeof cases[0];c++)for(int eq=0;eq<2;eq++){
  runtime_cheat_set(CHEAT_ENERGY,pass==1);uint64_t vt=(uintptr_t)(m.base+(correct?0x36d6f58:0x36d6f50));memcpy(owner,&vt,8);
  memcpy((unsigned char*)state+0x44,&cases[c].current,4);State s;
  float native=path?fmaf(cases[c].rate,cases[c].delta,cases[c].current):cases[c].current+cases[c].rate;
  float want=pass==1&&correct?fmaxf(native,cases[c].current):native;
  float got=energy_call(m.base+sites[path]-4,state,&s,eq?0:1,cases[c].rate,-999,cases[c].delta),stored;
  memcpy(&stored,(unsigned char*)state+0x44,4);
  CHECK(got==want);CHECK(stored==want);CHECK(s.x16==0x1234);CHECK(s.x17==0x5678);CHECK(s.x19==(uintptr_t)state);
  CHECK(s.s1==cases[c].current);CHECK(s.s2==cases[c].delta);
  CHECK(s.nzcv==(path?(want>0?0x20000000u:want<0?0x80000000u:0x60000000u):(eq?0x60000000u:0x20000000u)));
 }
 // Reject whole group before any site mutation if either instruction, source store, ownership/layout, or vtable
 // identity-defining code differs. A requested-on unavailable group remains effectively off.
 unseal();static const uint64_t corrupts[]={0x782518,0x782560,0x782568,0x781590,0x1fa5438};
 for(unsigned bad=0;bad<sizeof corrupts/sizeof corrupts[0];bad++){
  memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;runtime_cheat_available_set(CHEAT_ENERGY,0);runtime_cheat_set(CHEAT_ENERGY,1);
  write_word(&m,corrupts[bad],0xd503201f);cheats_energy_install(&m);CHECK(!runtime_cheat_available(CHEAT_ENERGY));CHECK(!runtime_cheat_enabled(CHEAT_ENERGY));
  for(unsigned i=0;i<2;i++)CHECK(*(uint32_t*)(m.base+sites[i])==(corrupts[bad]==sites[i]?0xd503201fu:originals[i]));
 }
 memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;cheats_energy_install(&m);CHECK(!runtime_cheat_available(CHEAT_ENERGY));for(unsigned i=0;i<2;i++)CHECK(*(uint32_t*)(m.base+sites[i])==originals[i]);
 CHECK(!cheat_hook_call(&m,0,0xd503201f,NULL,NULL,0));free(input);munmap(m.base,m.size);
 printf("PASS: %u native ARM64 energy assertions (both paths,off/on/off,only EnergyGaugeMgr,consumption blocked,charging retained,empty/refill/underflow,original stores/FCMP,NZCV/x16/x17/x19/S1/S2,whole-group guards). No gameplay.\n",tests);return 0;
}
