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
static void refresh(int k){atomic_store(&effective[k],atomic_load(&available[k])&&atomic_load(&requested[k]));}
int runtime_cheat_available(int k){return atomic_load(&available[k]);}
void runtime_cheat_available_set(int k,int v){atomic_store(&available[k],v);refresh(k);}
int runtime_cheat_enabled(int k){return atomic_load(&effective[k]);}
int runtime_cheat_value(int k){return atomic_load(&effective[k]);}
void runtime_cheat_set(int k,int v){atomic_store(&requested[k],v);refresh(k);}
const _Atomic int *runtime_cheat_switch(int k){return &effective[k];}
_Noreturn void runtime_fail(const char*m){fprintf(stderr,"%s\n",m);abort();}
void *runtime_hle_wrap_named(void*f,const char*n){(void)n;return f;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_world_v143.h"
#include "v143/cheats_critical_v143.h"
typedef struct{uint64_t x16,x17,nzcv,callee[10],sp_after,sp_before;double d8,d9;} State;
extern int critical_call(void*,void*,uint64_t*,State*);
extern int critical_wear_call(void*,int,int,int);
static unsigned tests,owner_calls;static void *fixture_owner,*fixture_component;
static void *resolve_fixture_owner(void*c){assert(c==fixture_component);owner_calls++;return fixture_owner;}
#define CHECK(x) do{tests++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void put32(void*p,unsigned at,uint32_t v){memcpy((uint8_t*)p+at,&v,4);}
static void putptr(void*p,unsigned at,void*v){memcpy((uint8_t*)p+at,&v,8);}
static void unseal(void){pthread_jit_write_protect_np(0);}
static void seal(Module*m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
int main(int argc,char**argv){
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void*input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
 Module m={.name="offline-critical-fixtures",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);unseal();memcpy(m.base,input,size);
 cheats_critical_install(&m);CHECK(runtime_cheat_available(CHEAT_CRITICAL));CHECK(!runtime_cheat_enabled(CHEAT_CRITICAL));
 cheats_world_install(&m);CHECK(runtime_cheat_available(CHEAT_DURABILITY));
 // Keep the actual BL predicate, TBZ, load/OR/store attribute window. Give its isolated frame a native return.
 put32(m.base,0x1000,0xa9bf7bfd);put32(m.base,0x1004,0x910003fd);put32(m.base,0x1008,branch(0x1008,0x1b691dc));
 put32(m.base,0x1b691f4,0xa8c17bfd);put32(m.base,0x1b691f8,0xd65f03c0);
 put32(m.base,0x21ecaa0,0x2a0803e0);put32(m.base,0x21ecaa4,0xd65f03c0); /* isolated native wear result ->w0 */
 // Actual native life predicate executes. Only the native owner-link resolver's game-world dependency is mocked.
 cheats_critical_owner_native=resolve_fixture_owner;seal(&m);
 uint8_t component[0x90],weapon[0x240],components[0x430],equipment[0x1860],base[32],fused[32],owner[0x240],owner_components[0x430];
 uint8_t before_component[sizeof component],before_weapon[sizeof weapon],before_equipment[sizeof equipment],before_base[sizeof base],before_fused[sizeof fused];
 static const char *names[]={"Weapon_Sword_001","Weapon_Lsword_001","Weapon_Spear_001","Weapon_Sword_070","Weapon_Sword_051","Weapon_Bow_001","Weapon_Shield_001","Player","Unknown_CustomWeapon"};
 static const int life[]={0,1,2,3,50,999};static const uint64_t attack_modes[]={0,1ULL<<45,1ULL<<57,1ULL<<55,1ULL<<50};
 for(int pass=0;pass<3;pass++)for(unsigned name=0;name<sizeof names/sizeof *names;name++)for(unsigned mode=0;mode<sizeof attack_modes/sizeof *attack_modes;mode++)for(unsigned b=0;b<sizeof life/sizeof *life;b++)for(unsigned fu=0;fu<3;fu++)for(int kind=0;kind<4;kind++)for(int type=0;type<3;type++){
  memset(component,0,sizeof component);memset(weapon,0,sizeof weapon);memset(components,0,sizeof components);memset(equipment,0,sizeof equipment);memset(base,0xa5,sizeof base);memset(fused,0x5a,sizeof fused);memset(owner,0,sizeof owner);memset(owner_components,0,sizeof owner_components);
  putptr(component,0x18,weapon);put32(component,0x38,type);putptr(weapon,0x18,(void*)names[name]);putptr(weapon,0x228,components);putptr(components,0x2f8,kind==3?NULL:equipment);
  putptr(equipment,0x1830,base);putptr(equipment,0x1840,fused);put32(base,8,life[b]);put32(fused,8,fu);
  putptr(owner,0x228,owner_components);putptr(owner_components,0x3a8,kind==1?NULL:owner);fixture_owner=kind==2?NULL:owner;fixture_component=component;
  memcpy(before_component,component,sizeof component);memcpy(before_weapon,weapon,sizeof weapon);memcpy(before_equipment,equipment,sizeof equipment);memcpy(before_base,base,sizeof base);memcpy(before_fused,fused,sizeof fused);
  uint64_t original=attack_modes[mode]|(1ULL<<39)|(1ULL<<31)|1,attributes=original;
  int native=type==1&&kind!=3&&life[b]+(int)fu<2;
  int forced=pass==1&&type==1&&kind==0&&name<5&&mode<3;int expected=native||forced;
  runtime_cheat_set(CHEAT_CRITICAL,pass==1);unsigned calls=owner_calls;State s;int result=critical_call(m.base+0x1000,component,&attributes,&s);
  CHECK(result==expected);CHECK(attributes==(original|(expected?1ULL<<12:0)));CHECK(!memcmp(component,before_component,sizeof component));CHECK(!memcmp(weapon,before_weapon,sizeof weapon));CHECK(!memcmp(equipment,before_equipment,sizeof equipment));CHECK(!memcmp(base,before_base,sizeof base));CHECK(!memcmp(fused,before_fused,sizeof fused));
  CHECK(s.callee[0]==0x1919&&s.callee[1]==0x2020);CHECK(s.callee[2]==(uintptr_t)component&&s.callee[3]==(uintptr_t)&attributes);
  for(unsigned reg=4;reg<10;reg++)CHECK(s.callee[reg]==0x2323u+(reg-4)*0x101u);
  CHECK(s.sp_after==s.sp_before);CHECK(s.d8==1.0&&s.d9==2.0);
  if(pass!=1){CHECK(owner_calls==calls);CHECK(s.x16==0x1234&&s.x17==0x5678);uint64_t flags=type==1&&kind!=3?(life[b]+fu<2?0x80000000u:life[b]+fu==2?0x60000000u:0x20000000u):type==1?0x60000000u:type==0?0x80000000u:0x20000000u;CHECK(s.nzcv==flags);}
 }
 // The real predicate and the two unrelated callers have never been replaced.
 CHECK(!memcmp(m.base+0x1b69270,(uint8_t*)input+0x1b69270,0x50));CHECK(!memcmp(m.base+0x1bd9f98,(uint8_t*)input+0x1bd9f98,4));CHECK(!memcmp(m.base+0x1cc4aac,(uint8_t*)input+0x1cc4aac,4));
 // Execute the existing native wear veneer in the same module/arena, then the actual last-hit critical branch.
 // Infinite durability must keep high real life while critical still works; the critical operation never writes life.
 for(int unlimited=0;unlimited<2;unlimited++)for(int enabled=0;enabled<2;enabled++)for(unsigned b=1;b<sizeof life/sizeof *life;b++){
  runtime_cheat_set(CHEAT_DURABILITY,unlimited);runtime_cheat_set(CHEAT_CRITICAL,enabled);
  int remaining=critical_wear_call(m.base+0x21eca9c,life[b],1,1);CHECK(remaining==(unlimited?life[b]:life[b]-1));
  memset(component,0,sizeof component);memset(weapon,0,sizeof weapon);memset(components,0,sizeof components);memset(equipment,0,sizeof equipment);memset(owner,0,sizeof owner);memset(owner_components,0,sizeof owner_components);
  putptr(component,0x18,weapon);put32(component,0x38,1);putptr(weapon,0x18,(void*)names[0]);putptr(weapon,0x228,components);putptr(components,0x2f8,equipment);putptr(equipment,0x1830,base);put32(base,8,remaining);
  putptr(owner,0x228,owner_components);putptr(owner_components,0x3a8,owner);fixture_owner=owner;fixture_component=component;memcpy(before_base,base,sizeof base);memcpy(before_equipment,equipment,sizeof equipment);
  uint64_t attributes=0;State s;int result=critical_call(m.base+0x1000,component,&attributes,&s);CHECK(result==(enabled||remaining<2));CHECK(attributes==(result?1ULL<<12:0));CHECK(!memcmp(base,before_base,sizeof base));CHECK(!memcmp(equipment,before_equipment,sizeof equipment));
 }
 unseal();static const unsigned corrupts[]={0x1b691e0,0x1b691e4,0x1b691ec,0x1b69270,0x1b69298,0x1b692ac,0x1b690d4,0x2fb488,0x3665e01};
 for(unsigned bad=0;bad<sizeof corrupts/sizeof *corrupts;bad++){
  memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;runtime_cheat_available_set(CHEAT_CRITICAL,0);runtime_cheat_set(CHEAT_CRITICAL,1);put32(m.base,corrupts[bad],0xd503201f);cheats_critical_install(&m);
  CHECK(!runtime_cheat_available(CHEAT_CRITICAL));CHECK(!runtime_cheat_enabled(CHEAT_CRITICAL));CHECK(*(uint32_t*)(m.base+0x1b691e0)==(corrupts[bad]==0x1b691e0?0xd503201fu:0x94000024u));
 }
 memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;cheats_critical_install(&m);CHECK(!runtime_cheat_available(CHEAT_CRITICAL));CHECK(*(uint32_t*)(m.base+0x1b691e0)==0x94000024u);
 CHECK(!cheat_hook_call(&m,0,0xd503201f,NULL,NULL,0));free(input);munmap(m.base,m.size);
 printf("PASS: %u native ARM64 critical assertions (actual life predicate and critical branch,off/on/off,Player/NPC/missing owner,one/two/full base+fused durability unchanged,sword/greatsword/spear/charge/spin,throw/bow/shield exclusions,attribute isolation,callee GPR/D8/D9/SP,off NZCV/x16/x17,combined existing unlimited-durability wear veneer,guards and bounded allocation). Native world owner resolution not executed. No gameplay.\n",tests);return 0;
}
