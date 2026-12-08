#include <TargetConditionals.h>
#include <assert.h>
#include <stdint.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/mman.h>
#include <libkern/OSCacheControl.h>
#include "runtime.h"
#include "common/cheats.h"
static _Atomic int available[CHEAT_COUNT],effective[CHEAT_COUNT];
int runtime_cheat_available(int k){return atomic_load(&available[k]);}
void runtime_cheat_available_set(int k,int v){atomic_store(&available[k],v);}
int runtime_cheat_enabled(int k){return atomic_load(&effective[k])&&runtime_cheat_available(k);}
const _Atomic int *runtime_cheat_switch(int k){return &effective[k];}
void *runtime_hle_wrap_named(void *f,const char *n){(void)n;return f;}
_Noreturn void runtime_fail(const char *s){fprintf(stderr,"%s\n",s);abort();}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)to-(int64_t)pc;assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_homing_v143.h"
static unsigned tests;
#define CHECK(x) do{tests++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void ptr(void *p,unsigned at,void *v){memcpy((uint8_t*)p+at,&v,8);}
static void integer(void *p,unsigned at,int v){memcpy((uint8_t*)p+at,&v,4);}
static void number(void *p,unsigned at,float v){memcpy((uint8_t*)p+at,&v,4);}
static uint8_t flight[0x210],shootable[0x150],arrow[0x230],arrowComponents[0x450],creator[0x230],components[0x450];
static uint8_t fused[0x230],fusedComponents[0x130],attachment[0x420],shot[0x100],target[0x230];
static uint8_t acquireParam[0x180],aimControl[0x3f04],affiliation[0x38];
static void *ownerLink,*fuseLink,*targetLink;static int ownerMode,hasFuse,hasTarget,releases,ownedReleases,resolves,copies,physicsCalls,velocityCalls;
static void *lastCopySource;static float aim[3],velocity[3];
typedef struct{uint64_t x19,x20,x21,x22;double d8,d9;uint64_t stack;} State;
extern void homing_call_fixture(void*,void*,State*);
extern int homing_init_fixture(void*,void*,void*);
extern int homing_acquire_fixture(void*,void*,void*,void*,void*,void*);
extern void homing_resolve_fixture(void);
void homing_resolve_mock(void *link,CheatHomingActor *out){
    resolves++;CHECK(link==ownerLink||link==targetLink||link==fuseLink);
    out->actor=link==fuseLink?fused:link==ownerLink?(ownerMode==2?NULL:creator):hasTarget?target:NULL;
    out->owns=link==ownerLink?ownerMode==0:0;
}
static void release_mock(CheatHomingActor *a){releases++;if(a->owns)ownedReleases++;}
static int valid_mock(void *link){return link==fuseLink?hasFuse:link==(uint8_t*)flight+0x70?!!cheat_homing_ptr(link,0):1;}
static void *fuse_mock(void *link,void *actor,int mode){(void)actor;CHECK(link==fuseLink&&mode==1);return hasFuse?fused:NULL;}
static float rate_mock(void *p){CHECK(p==attachment);return 1.25f;}
static void *acquire_param_mock(void **p){CHECK(*p==attachment);return acquireParam;}
static void *null_component(void *p){(void)p;return NULL;}
static void copy_mock(void *dest,void *source,void *kind){CHECK(dest==flight+0x70);CHECK(!kind);copies++;lastCopySource=source;ptr(dest,0,hasTarget?target:NULL);}
static void clear_mock(void *p){if(p==flight+0x70)ptr(p,0,NULL);else if(p==flight+0x178)number(flight,0x178,0);else CHECK(0);}
static void *physics_mock(void *actor,void *name,void *body){(void)name;(void)body;CHECK(actor==arrow);physicsCalls++;return arrow;}
static void position_mock(void *body,float *out){CHECK(body==arrow);out[0]=out[1]=out[2]=0;}
static int target_valid_mock(void *link){CHECK(link==flight+0x70);return !!cheat_homing_ptr(link,0);}
static int aim_mock(void *p,float *out,void *link){CHECK(p==flight&&link==flight+0x70);memcpy(out,aim,sizeof aim);return 1;}
static int special_mock(void *p,int bit){CHECK(p==flight&&bit==0);return 0;}
static void velocity_mock(void *body,float *v,int mode){CHECK(body==arrow&&mode==0);memcpy(velocity,v,sizeof velocity);velocityCalls++;}
static void word(Module*m,uint64_t at,uint32_t w){memcpy(m->base+at,&w,4);}
static void jump_host(Module*m,uint64_t at,void *f){uint32_t code[]={0x58000050,0xd61f0200,0,0};memcpy(code+2,&f,8);memcpy(m->base+at,code,sizeof code);}
static void seal(Module*m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
static void unseal(void){pthread_jit_write_protect_np(0);}
static void setup(void){
 memset(flight,0,sizeof flight);memset(shootable,0,sizeof shootable);memset(arrow,0,sizeof arrow);
 memset(creator,0,sizeof creator);memset(components,0,sizeof components);memset(attachment,0,sizeof attachment);
 memset(fused,0,sizeof fused);memset(fusedComponents,0,sizeof fusedComponents);memset(shot,0,sizeof shot);
 memset(arrowComponents,0,sizeof arrowComponents);memset(acquireParam,0,sizeof acquireParam);
 ptr(flight,0x18,arrow);ptr(flight,0x50,shootable);ptr(shootable,0x18,arrow);
 ptr(arrow,0x228,arrowComponents);ptr(arrowComponents,0x440,shootable); /* live type field at +0x24 is zero */
 ptr(arrow,0x18,"NormalArrow");ptr(creator,0x228,components);ptr(components,0x3a8,creator);
 ptr(fused,0x228,fusedComponents);ptr(fusedComponents,0x120,attachment);
 ownerLink=shootable+0x70;fuseLink=shootable+0x130;targetLink=shot+0x38;ptr(shootable,0x130,fuseLink);
 ownerMode=0;hasFuse=0;hasTarget=1;releases=ownedReleases=resolves=copies=physicsCalls=velocityCalls=0;lastCopySource=NULL;
}
static void dependencies(Module*m){
 jump_host(m,0x1b2f20,valid_mock);jump_host(m,0xa15d14,fuse_mock);jump_host(m,0x1b25c90,rate_mock);
 jump_host(m,0x1afbe4,homing_resolve_fixture);jump_host(m,0xc7b9ec,release_mock);
 jump_host(m,0x1a54198,null_component);jump_host(m,0x1b0614,copy_mock);
 jump_host(m,0x41960,acquire_param_mock);
 word(m,0x1d1f138,0x52800020);word(m,0x1d1f13c,0xd61f0380); /* begins the native enemy search */
 word(m,0x1d1f4b4,0x52800000);word(m,0x1d1f4b8,0xd61f0380); /* native no-search path */
 word(m,0x1d1f4d8,0x52800000);word(m,0x1d1f4dc,0xd61f0380); /* native no-affiliation path */
 word(m,0x1d221e0,0x52800000);word(m,0x1d221e4,0xd61f0380);
 word(m,0x1d226a8,0x52800020);word(m,0x1d226ac,0xd61f0380);
 jump_host(m,0x2b490a4,physics_mock);jump_host(m,0x29a8ccc,position_mock);
 jump_host(m,0x1d1e180,target_valid_mock);jump_host(m,0x1d26250,aim_mock);jump_host(m,0x1d1ea00,special_mock);
 jump_host(m,0x1aff9c,clear_mock);jump_host(m,0x1b0834,clear_mock);jump_host(m,0x567750,velocity_mock);
 jump_host(m,0x2bb7430,atan2f);jump_host(m,0x2bb7440,sinf);jump_host(m,0x2bb7410,cosf);
}
static void state_check(State*s){CHECK(s->x19==0x1919&&s->x20==0x2020&&s->x21==0x2121&&s->x22==0x2222);CHECK(s->d8==1&&s->d9==2&&s->stack==0);}
int main(int argc,char**argv){
 CHECK(argc==2);FILE*f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);
 uint8_t*input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
 Module m={.name="offline-homing",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};
 m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);
 unseal();memcpy(m.base,input,size);cheats_homing_install(&m);CHECK(runtime_cheat_available(CHEAT_ARROW_HOMING));
 CHECK(!runtime_cheat_enabled(CHEAT_ARROW_HOMING));dependencies(&m);seal(&m);
 /* Run the complete original trait refresh. Only Homing changes; all original accessory traits and floats match. */
 for(int mask=0;mask<32;mask++)for(int blocked=0;blocked<2;blocked++)for(int mode=0;mode<8;mode++)for(int on=0;on<3;on++){
  setup();hasFuse=mode!=1;ownerMode=mode==2?1:mode==3?2:0;
  if(mode==4)ptr(components,0x3a8,NULL);
  if(mode==5)ptr(arrow,0x18,"Sage_NormalArrow");
  if(mode==6)ptr(arrowComponents,0x440,NULL);
  if(mode==7)ptr(shootable,0x18,target);
  const unsigned bits[]={22,39,43,66,19};
  for(unsigned b=0;b<5;b++){
   unsigned off=(bits[b]/32)*4;uint32_t w=1u<<(bits[b]%32),prior;
   if(mask&(1<<b)){memcpy(&prior,attachment+0x2b4+off,4);prior|=w;memcpy(attachment+0x2b4+off,&prior,4);}
   if(blocked){memcpy(&prior,attachment+0x410+off,4);prior|=w;memcpy(attachment+0x410+off,&prior,4);}
  }
  uint8_t original[sizeof flight];State state;
  homing_call_fixture((void*)cheat_homing_refresh_native,flight,&state);state_check(&state);memcpy(original,flight,sizeof original);
  atomic_store(&effective[CHEAT_ARROW_HOMING],on==1);
  homing_call_fixture(m.base+0x1d22a54,flight,&state);state_check(&state);
  int forced=on==1&&mode!=3&&mode!=4&&mode!=5&&mode!=6&&mode!=7;
  if(forced)original[0x1f2]|=2;
  CHECK(!memcmp(original,flight,sizeof original));
  int expectedResolve=on==1&&mode<5;
  CHECK(resolves==expectedResolve&&releases==expectedResolve);
  CHECK(ownedReleases==(expectedResolve&&ownerMode==0));
 }
 /* Begin with an empty target. Execute both native eye gates and the draw threshold, then supply a
    world query result only when the original enemy search is reached. Test no fuse, eye and other fuse. */
 for(int fuse=0;fuse<3;fuse++)for(int on=0;on<2;on++)for(int npc=0;npc<2;npc++)for(int targetPresent=0;targetPresent<2;targetPresent++){
  setup();hasFuse=fuse!=0;hasTarget=0;int eye=fuse==1;
  if(eye){integer(attachment,0x2b8,1<<7);acquireParam[0x178]=0x80;}
  if(fuse==2)integer(attachment,0x2b4,1<<22); /* preserve the original non-homing trait */
  if(npc)ptr(components,0x3a8,NULL);
  atomic_store(&effective[CHEAT_ARROW_HOMING],on);
  int enabled=eye||(on&&!npc);
  uint8_t beforeFuse[sizeof attachment],beforeShootable[sizeof shootable];
  memcpy(beforeFuse,attachment,sizeof attachment);memcpy(beforeShootable,shootable,sizeof shootable);
  number(aimControl,0x3f00,100.0f);
  for(int affiliationValue=0;affiliationValue<=6;affiliationValue+=6){
   integer(affiliation,0x34,affiliationValue);
   int searched=homing_acquire_fixture(m.base+0x1d1f0c8,flight,shot,aimControl,fuseLink,affiliation);
   CHECK(searched==((eye&&affiliationValue==6)||(on&&!npc)));
  }
  CHECK(homing_acquire_fixture(m.base+0x1d1f0c8,flight,shot,aimControl,fuseLink,NULL)==(on&&!npc));
  number(aimControl,0x3f00,0.25f);
  CHECK(!homing_acquire_fixture(m.base+0x1d1f0c8,flight,shot,aimControl,fuseLink,affiliation));
  number(aimControl,0x3f00,100.0f);
  int searched=homing_acquire_fixture(m.base+0x1d1f0c8,flight,shot,aimControl,fuseLink,affiliation);
  hasTarget=searched&&targetPresent;
  ((void(*)(void*)) (m.base+0x1d22a54))(flight);
  CHECK(!memcmp(beforeFuse,attachment,sizeof attachment)&&!memcmp(beforeShootable,shootable,sizeof shootable));
  CHECK((flight[0x1f2]&1)==(fuse==2));
  CHECK(homing_init_fixture(m.base+0x1d221d8,flight,shot)==enabled);
  CHECK(copies==enabled);CHECK(!enabled||lastCopySource==shot+0x38);
  CHECK(!!cheat_homing_ptr(flight,0x70)==(enabled&&hasTarget));
  /* Execute original steering with its original target link and real ARM64 vector/trigonometric calculation. */
  for(int side=-1;side<=1;side++){
   number(flight,0x108,40);number(flight,0x10c,40);number(flight,0x110,0);
   number(flight,0x114,0);number(flight,0x118,0);number(flight,0x11c,1);
   integer(flight,0x170,2);number(flight,0x178,6);aim[0]=side*25;aim[1]=5;aim[2]=100;
   ((void(*)(void*,float,float))(m.base+0x1d25be4))(flight,1.0f,1.0f);
   float dir[3];memcpy(dir,flight+0x114,sizeof dir);
   CHECK(isfinite(dir[0])&&isfinite(dir[1])&&isfinite(dir[2]));
   CHECK(fabsf(dir[0]*dir[0]+dir[1]*dir[1]+dir[2]*dir[2]-1)<0.0001f);
   CHECK(enabled&&hasTarget?(dir[1]>0&&dir[0]*side>=0):(dir[0]==0&&dir[1]==0&&dir[2]==1));
  }
 }
 unseal();
 const unsigned guards=sizeof cheat_homing_guards/sizeof*cheat_homing_guards;
 const unsigned sites=sizeof cheat_homing_sites/sizeof*cheat_homing_sites;
 for(unsigned bad=0;bad<guards+sites+2;bad++){
  memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;
  uint64_t at=bad<guards?cheat_homing_guards[bad].site:
   bad<guards+sites?cheat_homing_sites[bad-guards].site:bad==guards+sites?0x3653111:0;
  if(at)word(&m,at,0xd503201f);else cheatStubTop=m.patch_off;
  cheats_homing_install(&m);CHECK(!runtime_cheat_available(CHEAT_ARROW_HOMING));
  CHECK(*(uint32_t*)(m.base+0x1d22a54)==(at==0x1d22a54?0xd503201fu:0xa9be7bfdu));
  CHECK(*(uint32_t*)(m.base+0x1d1f0c8)==(at==0x1d1f0c8?0xd503201fu:0xb4002080u));
 }
 CHECK(!cheat_hook_call(&m,0,0xd503201f,NULL,NULL,0));free(input);munmap(m.base,m.size);
 printf("PASS: %u native ARM64 arrow-homing assertions (native eye search gates, plain/eye/other fusions, preserved fuse state, Player/NPC ownership, native target copy and steering, callee ABI, whole-group guards). No gameplay.\n",tests);
 return 0;
}
