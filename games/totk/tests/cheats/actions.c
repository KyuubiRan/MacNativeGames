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
#include "v143/cheats_actions_v143.h"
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
 Module m={.name="offline-bow-fixtures",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);unseal();memcpy(m.base,input,size);
 cheats_actions_install(&m);CHECK(runtime_cheat_available(CHEAT_FAST_BOW));CHECK(!runtime_cheat_enabled(CHEAT_FAST_BOW));
 write_word(&m,0x23bbe04,0xd65f03c0);seal(&m);
 unsigned char actor[0x230]={0},components[0x3b0]={0};void*cp=components,*player=(void*)0x1234;
 for(int pass=0;pass<3;pass++)for(int owner=0;owner<3;owner++)for(int eq=0;eq<2;eq++){
  void*table=owner==2?NULL:cp;void*playerp=owner==0?player:NULL;memcpy(actor+0x228,&table,8);memcpy(components+0x3a8,&playerp,8);
  runtime_cheat_set(CHEAT_FAST_BOW,pass==1);State s;float result=vitals_call(m.base+0x23bbe00,NULL,actor,eq?0:1,&s,0,1.5f,0);
  CHECK(result==(pass==1&&owner==0?2.5f:1.5f));state_ok(&s,eq,actor);
 }
 unseal();for(int bad=0;bad<2;bad++){
  memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;runtime_cheat_available_set(CHEAT_FAST_BOW,0);runtime_cheat_set(CHEAT_FAST_BOW,1);
  uint64_t corrupt=bad?0x23bbdfc:0x23bbe00;write_word(&m,corrupt,0xd503201f);cheats_actions_install(&m);
  CHECK(!runtime_cheat_available(CHEAT_FAST_BOW));CHECK(!runtime_cheat_enabled(CHEAT_FAST_BOW));CHECK(*(uint32_t*)(m.base+0x23bbe00)==(bad?0x1e204100u:0xd503201fu));
 }
 memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;cheats_actions_install(&m);CHECK(!runtime_cheat_available(CHEAT_FAST_BOW));CHECK(*(uint32_t*)(m.base+0x23bbe00)==0x1e204100);
 CHECK(!cheat_hook_call(&m,0,0xd503201f,NULL,NULL,0));free(input);munmap(m.base,m.size);
 printf("PASS: %u native ARM64 bow assertions (defaultoff, live toggles, original charge scalar, Player/NPC ownership, NZCV/x16/x17/x19, context/signature/allocator rejection). No gameplay.\n",tests);return 0;
}
