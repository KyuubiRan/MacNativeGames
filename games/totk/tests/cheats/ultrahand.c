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
#include "v143/cheats_ultrahand_v143.h"
typedef struct{uint64_t x16,x17,nzcv,x21;} State;
extern void ultrahand_call(void*,uint32_t,int,State*,uint64_t);
static unsigned tests;
#define CHECK(x) do{tests++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void write_word(Module*m,uint64_t at,uint32_t v){memcpy(m->base+at,&v,4);}
static void seal(Module*m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
static void unseal(void){pthread_jit_write_protect_np(0);}
static uint32_t cmp_flags(uint32_t a,uint32_t b){uint32_t r=a-b;return (r&0x80000000u)|(!r?0x40000000u:0)|(a>=b?0x20000000u:0)|(((a^b)&(a^r)&0x80000000u)?0x10000000u:0);}
int main(int argc,char**argv){
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void*input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
 Module m={.name="offline-ultrahand-fixtures",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);unseal();memcpy(m.base,input,size);
 static const uint64_t sites[]={0x1c09fbc,0x1d6712c,0x272584,0x1915668,0x1915d90};
 static const uint32_t original[]={0x7100591f,0x7100591f,0x7100591f,0x7100591f,0x51005515};
 cheats_ultrahand_install(&m);CHECK(runtime_cheat_available(CHEAT_ULTRAHAND));CHECK(!runtime_cheat_enabled(CHEAT_ULTRAHAND));CHECK(!atomic_load(&cheats_ultrahand_retain));
 for(unsigned i=0;i<5;i++)write_word(&m,sites[i]+4,0xd65f03c0);seal(&m);
 static const uint32_t counts[]={0,1,20,21,22,23,24,25,40,41,42,43,63,64,65,100,0x7fffffffu,0xffffffffu};
 for(unsigned pass=0;pass<3;pass++){
  runtime_cheat_set(CHEAT_ULTRAHAND,pass==1);
  for(unsigned i=0;i<5;i++)for(unsigned c=0;c<sizeof counts/sizeof counts[0];c++)for(int eq=0;eq<2;eq++){
   int raised=pass==1||(pass==2&&i>=2);State s;ultrahand_call(m.base+sites[i],counts[c],eq?0:1,&s,i==4?(raised?42:21):0x7777);
   CHECK(s.x16==0x1234);CHECK(s.x17==0x5678);
   if(i==4){CHECK(s.x21==(uint32_t)(counts[c]-(raised?42u:21u)));CHECK(s.nzcv==(eq?0x60000000u:0x20000000u));}
   else{CHECK(s.x21==(i==3?(raised?42u:21u):0x7777u));CHECK(s.nzcv==cmp_flags(counts[c],raised?43:22));}
  }
  CHECK(atomic_load(&cheats_ultrahand_retain)==(pass>0));
 }
 // Newly disabled admission refuses a43rd/22nd member as appropriate, while receiver/global cleanup still
 // retains an existing42-member build (42<43) and does not report an excess (42-42=0).
 State s;ultrahand_call(m.base+sites[0],22,0,&s,0x7777);CHECK(!(s.nzcv&0x80000000u));
 ultrahand_call(m.base+sites[2],42,0,&s,0x7777);CHECK(s.nzcv&0x80000000u);
 ultrahand_call(m.base+sites[3],42,0,&s,0x7777);CHECK(s.nzcv&0x80000000u);
 ultrahand_call(m.base+sites[4],42,0,&s,42);CHECK(s.x21==0);
 // A concurrent first enable between threshold and excess cannot change the chosen base to produce a negative
 // excess. Retained-off and on->off likewise use the base selected by that invocation's actual CMP veneer.
 for(int retained=0;retained<2;retained++)for(int first=0;first<2;first++)for(int second=0;second<2;second++){
  atomic_store(&cheats_ultrahand_retain,retained);runtime_cheat_set(CHEAT_ULTRAHAND,first);
  ultrahand_call(m.base+sites[3],43,0,&s,0x7777);uint32_t chosen=(uint32_t)s.x21;CHECK(chosen==(retained||first?42u:21u));
  runtime_cheat_set(CHEAT_ULTRAHAND,second);ultrahand_call(m.base+sites[4],43,0,&s,chosen);CHECK(s.x21==43-chosen);CHECK((int32_t)s.x21>=0);
  // The same CMP on a small count must not request cleanup; its chosen temporary base is dead at native restore.
  ultrahand_call(m.base+sites[3],10,0,&s,0x7777);CHECK(s.nzcv&0x80000000u);
 }
 // The21 snapshot cap and original serialized-record caller stay byte-for-byte unchanged.
 CHECK(*(uint32_t*)(m.base+0x1913740)==0x7100541f);CHECK(*(uint32_t*)(m.base+0x9a36c8)==0x36003fc0);
 // Fail the entire group before patching any site when a site, context, capacity or capture guard differs.
 unseal();static const uint64_t corrupts[]={0x272584,0x1c09fb8,0xa2dde0,0x1913740,0x9a36c8};
 for(unsigned bad=0;bad<sizeof corrupts/sizeof corrupts[0];bad++){
  memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;atomic_store(&cheats_ultrahand_retain,0);runtime_cheat_available_set(CHEAT_ULTRAHAND,0);runtime_cheat_set(CHEAT_ULTRAHAND,1);
  write_word(&m,corrupts[bad],0xd503201f);cheats_ultrahand_install(&m);CHECK(!runtime_cheat_available(CHEAT_ULTRAHAND));CHECK(!runtime_cheat_enabled(CHEAT_ULTRAHAND));
  for(unsigned i=0;i<5;i++)CHECK(*(uint32_t*)(m.base+sites[i])==(corrupts[bad]==sites[i]?0xd503201fu:original[i]));
 }
 memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;cheats_ultrahand_install(&m);CHECK(!runtime_cheat_available(CHEAT_ULTRAHAND));for(unsigned i=0;i<5;i++)CHECK(*(uint32_t*)(m.base+sites[i])==original[i]);
 CHECK(!cheat_hook_call(&m,0,0xd503201f,NULL,NULL,0));free(input);munmap(m.base,m.size);
 printf("PASS: %u native ARM64 Ultrahand assertions (five exact sites,21/42/64 boundaries, live admission/retention rollback, NZCV/x16/x17, original snapshot guard, atomic group failure). No gameplay.\n",tests);return 0;
}
