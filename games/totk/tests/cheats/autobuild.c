/* Native Autobuild UI, affordability branch, and AutoBuilder debit call-site fixtures. No game entry runs. */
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
void *runtime_hle_wrap_named(void*f,const char*n){(void)n;return f;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_autobuild_v143.h"
typedef struct{uint64_t x16,x17,nzcv;uint32_t cost;int32_t total;} State;
extern unsigned autobuild_ui(void*,void*,unsigned,int,State*);
extern int autobuild_budget(void*,void*,int,State*);
extern void autobuild_debit(void*,void*,const void*,void*);
static unsigned checks,debits;
static void *expectedManager;
static const void *expectedName;
static unsigned expectedCost;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void original_debit(void*manager,const void*name,int count,int flags,uint64_t reason,int update){
 CHECK(manager==expectedManager);CHECK(name==expectedName);CHECK(count==(int)expectedCost);
 CHECK(flags==1);CHECK(reason==12);CHECK(update==0);debits++;
}
static void word(Module*m,uint64_t at,uint32_t v){memcpy(m->base+at,&v,4);}
static void pointer(Module*m,uint64_t at,const void*v){memcpy(m->base+at,&v,8);}
static void seal(Module*m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
static uint64_t subtract_flags(unsigned stock,unsigned cost){
 int32_t remaining=(int32_t)(stock-cost);
 return (remaining<0?0x80000000ULL:0)|(remaining==0?0x40000000ULL:0)|(stock>=cost?0x20000000ULL:0);
}
int main(int argc,char**argv){
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void*input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
 Module m={.name="offline-autobuild",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);pthread_jit_write_protect_np(0);memcpy(m.base,input,size);
 static const uint64_t sites[]={0x81ad78,0x81ae20,0x1d40bf4,0x1d3c52c};
 static const uint32_t originals[]={0xb9404808,0xb9404808,0xb9404808,0x940d7c8a};
 cheats_autobuild_install(&m);CHECK(runtime_cheat_available(CHEAT_AUTOBUILD));CHECK(!runtime_cheat_enabled(CHEAT_AUTOBUILD));
 /* Execute each real patched LDR and its native ADD/SUBS. The original affordability B.GE selects distinct
    success/failure stop points, and the debit retains every original argument-preparation instruction. */
 word(&m,0x81ad80,0xd65f03c0);word(&m,0x81ae28,0xd65f03c0);
 word(&m,0x1d40c00,0x52800000);word(&m,0x1d40c04,0xd65f03c0);
 word(&m,0x1d40c10,0x52800020);word(&m,0x1d40c14,0xd65f03c0);
 word(&m,0x1d3c530,0xf94007fe);word(&m,0x1d3c534,0xd65f03c0);
 word(&m,0x209b754,0x58000050);word(&m,0x209b758,0xd61f0200);pointer(&m,0x209b75c,(void*)original_debit);seal(&m);
 unsigned char row[0x50]={0},copy[0x50],manager[16]={0};
 const char *name="Item_Ore_L";expectedManager=manager;expectedName=&name;
 const unsigned costs[]={0,1,3,9,24,100,999};
 for(unsigned pass=0;pass<3;pass++)for(unsigned c=0;c<sizeof costs/sizeof*costs;c++){
  runtime_cheat_set(CHEAT_AUTOBUILD,pass==1);expectedCost=costs[c];memcpy(row+0x48,&expectedCost,4);memcpy(copy,row,sizeof row);
  unsigned effectiveCost=pass==1?0:expectedCost;
  for(unsigned path=0;path<2;path++)for(int seed=0;seed<2;seed++){
   State state;unsigned initial=37;
   CHECK(autobuild_ui(m.base+sites[path],row,initial,seed,&state)==initial+effectiveCost);
   CHECK(state.total==(int32_t)(initial+effectiveCost));CHECK(state.cost==effectiveCost);
   CHECK(state.x16==0x1234&&state.x17==0x5678);CHECK(state.nzcv==(seed?0x20000000u:0x60000000u));
  }
  const unsigned stocks[]={0,1,costs[c]?costs[c]-1:0,costs[c],costs[c]+1,2000};
  for(unsigned s=0;s<sizeof stocks/sizeof*stocks;s++){
   State state;int remaining=(int)stocks[s]-(int)effectiveCost;
   CHECK(autobuild_budget(m.base+sites[2],row,(int)stocks[s],&state)==(remaining>=0));
   CHECK(state.total==remaining);CHECK(state.cost==effectiveCost);
   CHECK(state.x16==0x1234&&state.x17==0x5678);CHECK(state.nzcv==subtract_flags(stocks[s],effectiveCost));
   /* Budget check covers zero and insufficient stock. Independently verify that the final debit stub skips the
      real call when enabled, or forwards the original RSDB count and AutoBuilder reason exactly when disabled. */
   unsigned before=debits;autobuild_debit(m.base+0x1d3c514,row,expectedName,manager);CHECK(debits==before+(pass!=1));
  }
  CHECK(!memcmp(row,copy,sizeof row)); /* cost rows are never rewritten to zero */
 }
 /* Multiple missing parts consume a running native budget. Both UI totals follow the same zero-cost switch;
    already-provided physical parts are represented by zero cost and keep their ordinary behavior. */
 const unsigned missing[]={3,0,6,24,0,3};
 for(unsigned pass=0;pass<3;pass++)for(unsigned stock=0;stock<=40;stock+=10){
  runtime_cheat_set(CHEAT_AUTOBUILD,pass==1);unsigned totals[2]={0,0};int remaining=(int)stock;unsigned admitted=0;
  for(unsigned i=0;i<sizeof missing/sizeof*missing;i++){
   memcpy(row+0x48,&missing[i],4);State state;
   for(unsigned path=0;path<2;path++)totals[path]=autobuild_ui(m.base+sites[path],row,totals[path],0,&state);
   int before=remaining;int canBuild=autobuild_budget(m.base+sites[2],row,remaining,&state);
   CHECK(state.total==before-(pass==1?0:(int)missing[i]));CHECK(canBuild==(state.total>=0));
   remaining=state.total; /* Native SUBS updates the running budget even when this part is unaffordable. */
   if(canBuild)admitted++;
  }
  CHECK(totals[0]==totals[1]);CHECK(totals[0]==(pass==1?0:36));
  if(pass==1){CHECK(remaining==(int)stock);CHECK(admitted==sizeof missing/sizeof*missing);}
 }
 pthread_jit_write_protect_np(0);
 /* A mismatch at any coupled UI/budget/debit site or defining context rejects the entire group before mutation. */
 const uint64_t corrupts[]={0x81ad78,0x81ae20,0x1d40bf4,0x1d3c52c,0x81ad7c,0x1d40bfc,0x1d3c51c};
 for(unsigned bad=0;bad<sizeof corrupts/sizeof*corrupts;bad++){
  memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;runtime_cheat_available_set(CHEAT_AUTOBUILD,0);runtime_cheat_set(CHEAT_AUTOBUILD,1);word(&m,corrupts[bad],0xd503201f);
  cheats_autobuild_install(&m);CHECK(!runtime_cheat_available(CHEAT_AUTOBUILD));CHECK(!runtime_cheat_enabled(CHEAT_AUTOBUILD));
  for(unsigned i=0;i<4;i++)CHECK(*(uint32_t*)(m.base+sites[i])==(corrupts[bad]==sites[i]?0xd503201fu:originals[i]));
 }
 memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;cheats_autobuild_install(&m);CHECK(!runtime_cheat_available(CHEAT_AUTOBUILD));
 for(unsigned i=0;i<4;i++)CHECK(*(uint32_t*)(m.base+sites[i])==originals[i]);
 CHECK(!cheat_hook_call(&m,0,0xd503201f,NULL,NULL,0));free(input);munmap(m.base,m.size);
 printf("PASS: %u native ARM64 Autobuild assertions (both UI totals,zero/exact/insufficient budgets,multiple missing parts,off/on/off,isolated reason12 debit,immutable costs,NZCV/x16/x17,whole-group guards). No gameplay.\n",checks);return 0;
}
