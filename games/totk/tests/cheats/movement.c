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
#include "cheats.h"
static _Atomic int requested[CHEAT_COUNT],available[CHEAT_COUNT],effective[CHEAT_COUNT];
static void refresh(int k){atomic_store(&effective[k],atomic_load(&available[k])?atomic_load(&requested[k]):0);}
int runtime_cheat_available(int k){return atomic_load(&available[k]);}
void runtime_cheat_available_set(int k,int v){atomic_store(&available[k],v);refresh(k);}
int runtime_cheat_enabled(int k){return atomic_load(&effective[k])!=0;}
int runtime_cheat_value(int k){return atomic_load(&effective[k]);}
void runtime_cheat_set(int k,int v){atomic_store(&requested[k],v);refresh(k);}
const _Atomic int *runtime_cheat_switch(int k){return &effective[k];}
_Noreturn void runtime_fail(const char*m){fprintf(stderr,"%s\n",m);abort();}
static void (*wrapped)(void*,void*);static unsigned callbacks;
static void counted_callback(void*a,void*b){callbacks++;wrapped(a,b);}
void *runtime_hle_wrap_named(void*f,const char*n){(void)n;wrapped=f;return counted_callback;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "cheats_patch_v143.h"
#include "cheats_movement_v143.h"
typedef struct{uint64_t x16,x17,nzcv,callee[10],sp_after,sp_before;double d8,d9;} State;
extern void movement_call(void*,void*,void*,State*,int);
extern int movement_ui_call(void*,void*,uint64_t*,int);
extern void movement_info_consume(void*,const void*,void*);
extern const unsigned char movement_fixture_start[],movement_fixture_cut[],movement_fixture_end[];
static unsigned tests;
#define CHECK(x) do{tests++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void put32(void*p,unsigned at,uint32_t v){memcpy((uint8_t*)p+at,&v,4);}
static void putptr(void*p,unsigned at,void*v){memcpy((uint8_t*)p+at,&v,8);}
static void expect_effect(uint8_t*v,unsigned type,unsigned level){
 unsigned old;memcpy(&old,v+8+type*8,4);if(old<level)put32(v,8+type*8,level);
 v[4+type*8]=1;unsigned mask;memcpy(&mask,v+0x244+(type/32)*4,4);put32(v,0x244+(type/32)*4,mask|(1u<<(type%32)));
}
static const int extra_kinds[]={CHEAT_ENEMY_INFO,CHEAT_FIRE_IMMUNITY,CHEAT_FREEZE_IMMUNITY,CHEAT_ELECTRIC_IMMUNITY};
static const unsigned extra_types[]={47,53,6,5};
static void set_extras(unsigned bits){for(unsigned i=0;i<4;i++)runtime_cheat_set(extra_kinds[i],(bits>>i)&1);}
static void expect_extras(uint8_t*v,unsigned bits){for(unsigned i=0;i<4;i++)if(bits&(1u<<i))expect_effect(v,extra_types[i],1);}
static void unseal(void){pthread_jit_write_protect_np(0);}
static void seal(Module*m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
int main(int argc,char**argv){
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);void*input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
 Module m={.name="offline-movement-fixtures",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);unseal();memcpy(m.base,input,size);
 cheats_movement_install(&m);CHECK(runtime_cheat_available(CHEAT_MOVE_SPEED));CHECK(runtime_cheat_available(CHEAT_SLIP_PROOF));CHECK(!runtime_cheat_value(CHEAT_MOVE_SPEED));CHECK(!runtime_cheat_enabled(CHEAT_SLIP_PROOF));CHECK(runtime_cheat_available(CHEAT_SWIM_SPEED));CHECK(!runtime_cheat_value(CHEAT_SWIM_SPEED));for(unsigned i=0;i<4;i++){CHECK(runtime_cheat_available(extra_kinds[i]));CHECK(!runtime_cheat_enabled(extra_kinds[i]));}
 size_t fixture_size=movement_fixture_end-movement_fixture_start,cut=movement_fixture_cut-movement_fixture_start;
 memcpy(m.base+0x1000,movement_fixture_start,fixture_size);put32(m.base,0x1000+cut,branch(0x1000+cut,0x306594));
 // Also execute the complete original collect body: bind its memset PLT import and supply x8=sret buffer.
 putptr(m.base,0x398b410,(void*)memset);put32(m.base,0x1100,0xaa0103e8);put32(m.base,0x1104,branch(0x1104,0x3063d0));
 // Complete original VisualizeLife47 -> Condition flag block and UI bool load + actual numeric-display CBZ.
 // Isolate the original show/hide branch endpoints from graphics objects by returning1/0 there.
 put32(m.base,0x3361a4,0xd65f03c0);put32(m.base,0x7b8bac,branch(0x7b8bac,0x7b8ea8));
 put32(m.base,0x7b8eac,0x52800020);put32(m.base,0x7b8eb0,0xd65f03c0);
 put32(m.base,0x7b8f8c,0x52800000);put32(m.base,0x7b8f90,0xd65f03c0);seal(&m);
 uint8_t effect[0x1c0],effect_before[sizeof effect],actor[0x240],components[0x430],view[0x254],want[sizeof view];
 static const int levels[]={0,1,2,3,99};
 for(unsigned selection=0;selection<sizeof levels/sizeof *levels;selection++)for(unsigned swim=0;swim<5;swim++)for(int slip=0;slip<2;slip++)for(unsigned extras=0;extras<16;extras++)for(unsigned native=0;native<5;native++)for(unsigned owner=0;owner<6;owner++)for(int eq=0;eq<2;eq++){
  memset(effect,0,sizeof effect);memset(actor,0,sizeof actor);memset(components,0,sizeof components);
  putptr(effect,0x18,owner==2?NULL:actor);putptr(actor,0x228,owner==3?NULL:components);
  putptr(components,0x3a8,owner==1?NULL:actor);putptr(components,0x160,owner==4?actor:effect);effect[0x1a8]=owner==5;
  put32(effect,0x154,27);put32(effect,0x158,2);float timer=123.25f;memcpy(effect+0x15c,&timer,4);memcpy(effect_before,effect,sizeof effect);
  memset(view,0x5a,sizeof view);put32(view,8+27*8,native);put32(view,8+41*8,native);put32(view,8+55*8,native);put32(view,8+8*8,native);for(unsigned i=0;i<4;i++){put32(view,8+extra_types[i]*8,native);view[4+extra_types[i]*8]=native!=0;}memcpy(want,view,sizeof want);
  runtime_cheat_set(CHEAT_MOVE_SPEED,levels[selection]);runtime_cheat_set(CHEAT_SLIP_PROOF,slip);runtime_cheat_set(CHEAT_SWIM_SPEED,levels[swim]);set_extras(extras);
  if(!owner){if(levels[selection])expect_effect(want,27,levels[selection]>3?3:levels[selection]);if(levels[swim])expect_effect(want,8,levels[swim]>3?3:levels[swim]);if(slip)expect_effect(want,55,1);expect_extras(want,extras);}
  unsigned before=callbacks;State s;movement_call(m.base+0x1000,effect,view,&s,eq?0:1);
  CHECK(!memcmp(view,want,sizeof view));CHECK(!memcmp(effect,effect_before,sizeof effect));CHECK(callbacks-before==(unsigned)(levels[selection]||levels[swim]||slip||extras));
  for(unsigned reg=0;reg<10;reg++)CHECK(s.callee[reg]==(reg?0x2020u+(reg-1)*0x101u:0x1919u));
  CHECK(s.sp_after==s.sp_before);CHECK(s.d8==1.0&&s.d9==2.0);
  if(!levels[selection]&&!levels[swim]&&!slip&&!extras){CHECK(s.x16==0x1234);CHECK(s.x17==0x5678);CHECK(s.nzcv==(eq?0x60000000u:0x20000000u));}
 }
 // A fresh native aggregation on each call means lowering/disabling selection never leaves synthetic effects behind.
 memset(effect,0,sizeof effect);putptr(effect,0x18,actor);putptr(actor,0x228,components);putptr(components,0x3a8,actor);putptr(components,0x160,effect);
 static const int transitions[]={0,3,1,0,2,0};
 for(unsigned i=0;i<sizeof transitions/sizeof *transitions;i++){
  runtime_cheat_set(CHEAT_MOVE_SPEED,transitions[i]);runtime_cheat_set(CHEAT_SLIP_PROOF,transitions[i]!=0);runtime_cheat_set(CHEAT_SWIM_SPEED,transitions[i]);set_extras(transitions[i]?15:0);memset(view,0,sizeof view);put32(view,8+27*8,1);memcpy(want,view,sizeof want);
  if(transitions[i]){expect_effect(want,27,transitions[i]);expect_effect(want,55,1);expect_effect(want,8,transitions[i]);expect_extras(want,15);}State s;movement_call(m.base+0x1000,effect,view,&s,0);CHECK(!memcmp(view,want,sizeof view));
 }
 // Complete, unmodified native aggregate builder, its food branch and early suppression return, plus our epilogue.
 // NoSlip55 grants immunity; existing graded slip resistance41 and NoFallDamage54 remain unchanged.
 struct{uint8_t before[16],data[0x254],after[16];} bounded;
 static const unsigned foodtypes[]={0,5,6,8,27,41,47,53,54,55,13};
 for(unsigned selection=0;selection<sizeof levels/sizeof *levels;selection++)for(unsigned swim=0;swim<5;swim++)for(int slip=0;slip<2;slip++)for(unsigned extras=0;extras<16;extras++)for(unsigned native=0;native<5;native++)for(unsigned type=0;type<sizeof foodtypes/sizeof *foodtypes;type++)for(unsigned owner=0;owner<3;owner++)for(int suppressed=0;suppressed<2;suppressed++){
  memset(effect,0,sizeof effect);memset(actor,0,sizeof actor);memset(components,0,sizeof components);memset(&bounded,0xa5,sizeof bounded);memset(want,0,sizeof want);
  putptr(effect,0x18,actor);putptr(actor,0x228,components);putptr(components,0x3a8,owner==1?NULL:actor);putptr(components,0x160,owner==2?actor:effect);effect[0x1a8]=suppressed;
  put32(effect,0x154,foodtypes[type]);put32(effect,0x158,native);float timer=52.5f;memcpy(effect+0x15c,&timer,4);memcpy(effect_before,effect,sizeof effect);
  if(!suppressed&&foodtypes[type]){expect_effect(want,foodtypes[type],native);memcpy(want,&timer,4);}
  runtime_cheat_set(CHEAT_MOVE_SPEED,levels[selection]);runtime_cheat_set(CHEAT_SLIP_PROOF,slip);runtime_cheat_set(CHEAT_SWIM_SPEED,levels[swim]);set_extras(extras);
  if(!suppressed&&!owner){if(levels[selection])expect_effect(want,27,levels[selection]>3?3:levels[selection]);if(levels[swim])expect_effect(want,8,levels[swim]>3?3:levels[swim]);if(slip)expect_effect(want,55,1);expect_extras(want,extras);}
  State s;movement_call(m.base+0x1100,effect,bounded.data,&s,0);CHECK(!memcmp(bounded.data,want,sizeof want));CHECK(!memcmp(effect,effect_before,sizeof effect));
  uint8_t state[32],expected_state[32];memset(state,0xa5,sizeof state);memset(expected_state,0xa5,sizeof expected_state);unsigned strength;memcpy(&strength,bounded.data+8+47*8,4);put32(expected_state,0x18,(0xa5a5a5a5u&~32u)|((bounded.data[4+47*8]&&strength>0)?32u:0));
  movement_info_consume(m.base+0x336178,bounded.data,state);CHECK(!memcmp(state,expected_state,sizeof state));
  for(unsigned i=0;i<16;i++)CHECK(bounded.before[i]==0xa5&&bounded.after[i]==0xa5);
  for(unsigned reg=0;reg<10;reg++)CHECK(s.callee[reg]==(reg?0x2020u+(reg-1)*0x101u:0x1919u));CHECK(s.sp_after==s.sp_before);CHECK(s.d8==1.0&&s.d9==2.0);
 }
 // Existing numeric UI gate: EnemyInfo alone or mixed must enable current/max life display, other buffs alone must not.
 uint8_t ui_param[0x900],ui_before[sizeof ui_param];
 for(unsigned extras=0;extras<16;extras++)for(int native=0;native<3;native++)for(int speed=0;speed<4;speed++)for(int eq=0;eq<2;eq++){
  set_extras(extras);runtime_cheat_set(CHEAT_MOVE_SPEED,speed);memset(ui_param,0xa5,sizeof ui_param);ui_param[0x8e4]=native;memcpy(ui_before,ui_param,sizeof ui_param);uint64_t regs[4];
  int result=movement_ui_call(m.base+0x7b8ba8,ui_param,regs,eq?0:1);CHECK(result==((extras&1)||native!=0));CHECK(regs[0]==0x1234&&regs[1]==0x5678);CHECK(regs[2]==(eq?0x60000000u:0x20000000u));CHECK(regs[3]==(uint64_t)((extras&1)?1:native));CHECK(!memcmp(ui_param,ui_before,sizeof ui_param));
 }
 unseal();static const unsigned corrupts[]={0x306594,0x306598,0x3065a8,0x3063ec,0x306400,0x306414,0x3067f0,0x26c674,0x364ee84,0x364ebdd,0x364edb0,0x364edfd,0x364ee6b,0x364ebc0,0x364ebb0,0x336194,0x7b8ba8,0x7b8ea8,0x2c0d887};
 for(unsigned bad=0;bad<sizeof corrupts/sizeof *corrupts;bad++){
  memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;runtime_cheat_available_set(CHEAT_MOVE_SPEED,0);runtime_cheat_available_set(CHEAT_SLIP_PROOF,0);runtime_cheat_available_set(CHEAT_SWIM_SPEED,0);runtime_cheat_set(CHEAT_MOVE_SPEED,3);runtime_cheat_set(CHEAT_SLIP_PROOF,1);runtime_cheat_set(CHEAT_SWIM_SPEED,3);for(unsigned i=0;i<4;i++)runtime_cheat_available_set(extra_kinds[i],0);set_extras(15);
  put32(m.base,corrupts[bad],0xd503201f);cheats_movement_install(&m);CHECK(!runtime_cheat_available(CHEAT_MOVE_SPEED));CHECK(!runtime_cheat_available(CHEAT_SLIP_PROOF));CHECK(!runtime_cheat_available(CHEAT_SWIM_SPEED));CHECK(!runtime_cheat_value(CHEAT_MOVE_SPEED));CHECK(!runtime_cheat_enabled(CHEAT_SLIP_PROOF));CHECK(!runtime_cheat_value(CHEAT_SWIM_SPEED));for(unsigned i=0;i<4;i++){CHECK(!runtime_cheat_available(extra_kinds[i]));CHECK(!runtime_cheat_enabled(extra_kinds[i]));}
  CHECK(*(uint32_t*)(m.base+0x306594)==(corrupts[bad]==0x306594?0xd503201fu:0x910a43ffu));CHECK(*(uint32_t*)(m.base+0x7b8ba8)==(corrupts[bad]==0x7b8ba8?0xd503201fu:0x39639129u));
 }
 memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;cheats_movement_install(&m);CHECK(!runtime_cheat_available(CHEAT_MOVE_SPEED));CHECK(!runtime_cheat_available(CHEAT_SLIP_PROOF));CHECK(!runtime_cheat_available(CHEAT_SWIM_SPEED));CHECK(*(uint32_t*)(m.base+0x306594)==0x910a43ffu);CHECK(*(uint32_t*)(m.base+0x7b8ba8)==0x39639129u);for(unsigned i=0;i<4;i++)CHECK(!runtime_cheat_available(extra_kinds[i]));
 CHECK(!cheat_hook_call(&m,0,0xd503201f,NULL,NULL,0));free(input);munmap(m.base,m.size);
 printf("PASS: %u native ARM64 movement assertions (complete original collect body and epilogue,tiers0..3,clamp,preserve stronger food,movement/swimming tiers,NoSlip55,VisualizeLife47,current/max-life UI gate,NoBurning53,ResistFreeze6,ResitLightning5 coexist; graded resistance41/NoFallDamage54 untouched,Player ownership,suppression,off/on/lower/off,unaltered food/timer/other effects,bounded output,callee GPR/D8/D9/SP,off NZCV/x16/x17,whole-group negative guards). No gameplay.\n",tests);return 0;
}
