/* Native1.4.3 Player Gloom immunity: combat damage remains ordinary HP damage.
   Real native heart conversion, HP subtraction, broken/max setters and clamping run. */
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
int runtime_cheat_enabled(int k){return atomic_load(&effective[k]);}
void runtime_cheat_available_set(int k,int v){atomic_store(&available[k],v);refresh(k);}
void runtime_cheat_set(int k,int v){atomic_store(&requested[k],v);refresh(k);}
const _Atomic int *runtime_cheat_switch(int k){return &effective[k];}
void *runtime_hle_wrap_named(void *f,const char *n){(void)n;return f;}
static uint32_t branch(uint64_t pc,uint64_t to){int64_t d=(int64_t)(to-pc);assert(!(d&3)&&d>=-0x8000000&&d<0x8000000);return 0x14000000|((d>>2)&0x3ffffff);}
#include "v143/cheats_patch_v143.h"
#include "v143/cheats_gloom_v143.h"
#include "v143/cheats_vitals_v143.h"
typedef struct{uint64_t x16,x17,nzcv;} State;
extern unsigned gloom_branch(void*,void*,unsigned,unsigned,State*);
extern void gloom_health(void*,void*,void*);
extern void gloom_corruption(void*,void*,void*,void*);
extern void gloom_refill(void*,void*,void*);
static unsigned checks;
static unsigned char life[0x1a00],actor[0x300],components[0x500],hp[0x30],maxhp[0x30],broken[0x30],yellow[0x30],guard[0x30];
static unsigned char resource[0x180],condition[0x100],params[0x700],ratioParam[0xa0],permanentParam[0x190];
static uint8_t isPermanent;
static float ratio;
static int terrainAllowed=1;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void pointer(void *p,unsigned at,const void *v){memcpy((uint8_t*)p+at,&v,8);}
static void integer(void *p,unsigned at,int32_t v){memcpy((uint8_t*)p+at,&v,4);}
static int32_t value(void *p,unsigned at){int32_t v;memcpy(&v,(uint8_t*)p+at,4);return v;}
static int terrain_eligible(void){return terrainAllowed;}
static float *native_ratio(void *p){CHECK(p==ratioParam);return &ratio;}
static uint8_t *native_permanent(void *p){CHECK(p==permanentParam);return &isPermanent;}
static void native_health(void *p){CHECK(p==hp);}
static void word(Module *m,uint64_t at,uint32_t v){memcpy(m->base+at,&v,4);}
static void resume(Module *m,uint64_t at){word(m,at,0xf94023fe);word(m,at+4,0xd65f03c0);}
static void stop(Module *m,uint64_t at,unsigned result){word(m,at,0x52800000|(result<<5));resume(m,at+4);}
static void native_stub(Module *m,uint64_t at,void *f){word(m,at,0x58000050);word(m,at+4,0xd61f0200);pointer(m->base,(unsigned)at+8,f);}
static void seal(Module *m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
static void setup(int player,int damage,int hard,int full,unsigned terrain,int yellowHp,int oldBroken,int permanent){
    memset(life,0,sizeof life);memset(actor,0,sizeof actor);memset(components,0,sizeof components);
    memset(hp,0,sizeof hp);memset(maxhp,0,sizeof maxhp);memset(broken,0,sizeof broken);memset(yellow,0,sizeof yellow);memset(guard,0,sizeof guard);
    memset(resource,0,sizeof resource);memset(condition,0,sizeof condition);memset(params,0,sizeof params);
    pointer(life,0x18,actor);pointer(actor,0x228,components);pointer(components,0x3a8,player?actor:NULL);
    pointer(life,0x1830,hp);pointer(life,0x1838,maxhp);pointer(life,0x1848,broken);pointer(life,0x1840,yellow);
    pointer(life,0x1850,guard);pointer(life,0x1908,resource);pointer(resource,0x158,condition);
    pointer(life,0x1938,ratioParam);pointer(life,0x1940,permanentParam);
    integer(hp,8,80-oldBroken);integer(hp,0x18,80);integer(maxhp,8,80);integer(broken,8,oldBroken);integer(yellow,8,yellowHp);
    integer(life,0x1a8,damage);integer(life,0x1968,1<<6); /* conversion state intentionally remains set */
    integer(condition,0x1c,(int32_t)terrain);integer(guard,8,12); /* finite Gloom Guard must not be consumed by immunity */
    life[0x23c]=(uint8_t)(hard?1<<6:0);life[0x1d6]=(uint8_t)(full?1<<1:0);life[0x1d3]=(uint8_t)(permanent?1<<4:0);
    isPermanent=(uint8_t)permanent;
}
int main(int argc,char **argv){
    CHECK(argc==2);FILE *f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);
    void *input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
    Module m={.name="offline-gloom",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
    m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);
    pthread_jit_write_protect_np(0);memcpy(m.base,input,size);cheats_gloom_install(&m);CHECK(atomic_load(&available[CHEAT_GLOOM_IMMUNITY]));
    CHECK(!runtime_cheat_enabled(CHEAT_GLOOM_IMMUNITY));CHECK(!memcmp(m.base+0x31e44c,(uint8_t*)input+0x31e44c,4)); /* One-hit has its own site */
    /* Test all three installed branch veneers directly: Player scope, missing owner/components,
       original bit-test direction and both NZCV seeds, without any service call clobbering scratch regs. */
    const uint64_t ends[]={0x440398,0x440eac,0x441488,0x44057c,0x440590,0x441504};
    for(unsigned i=0;i<3;i++){stop(&m,cheat_gloom_sites[i].site+4,0);stop(&m,cheat_gloom_sites[i].taken,1);}seal(&m);
    for(unsigned pass=0;pass<3;pass++)for(unsigned who=0;who<5;who++)for(unsigned i=0;i<3;i++)for(unsigned bit=0;bit<2;bit++)for(unsigned seed=0;seed<2;seed++){
        runtime_cheat_set(CHEAT_GLOOM_IMMUNITY,pass==1);setup(who==0,7,1,1,4,0,0,0);
        if(who==2)pointer(life,0x18,NULL);if(who==3)pointer(actor,0x228,NULL);if(who==4)pointer(components,0x3a8,NULL);
        unsigned nativeTaken=i==1?!bit:bit,expected=pass==1&&who==0?(i==1):nativeTaken;
        State state;CHECK(gloom_branch(m.base+cheat_gloom_sites[i].site,life,bit<<(i==2?2:6),seed,&state)==expected);
        CHECK(state.x16==0x1234&&state.x17==0x5678);CHECK(state.nzcv==(seed?0x20000000ULL:0x60000000ULL));
    }
    pthread_jit_write_protect_np(0);
    for(unsigned i=0;i<sizeof ends/sizeof*ends;i++)memcpy(m.base+ends[i],(uint8_t*)input+ends[i],16);
    cheats_vitals_install(&m);CHECK(atomic_load(&available[CHEAT_HEALTH]));
    resume(&m,0x440450);resume(&m,0x440320);resume(&m,0x4407dc);
    native_stub(&m,0x1b3e44c,terrain_eligible);native_stub(&m,0x1ba15d8,native_ratio);native_stub(&m,0x1ba1648,native_permanent);
    word(&m,0x1979130,0xd65f03c0);word(&m,0x1cd79fc,0xd65f03c0); /* resource adapter + event notification */
    seal(&m);
    const int damages[]={0,1,3,4,7,17,79,100};
    /* Hard/full enemy Gloom: native HP conversion is reproduced while off; on it is ordinary enemy
       damage, with yellow-heart absorption, no new broken/lost hearts, and independent health toggle. */
    for(unsigned pass=0;pass<3;pass++)for(unsigned player=0;player<2;player++)for(unsigned hard=0;hard<2;hard++)for(unsigned terrain=0;terrain<2;terrain++)for(unsigned full=0;full<2;full++)for(unsigned permanent=0;permanent<2;permanent++)for(unsigned extra=0;extra<2;extra++)for(unsigned heal=0;heal<2;heal++)for(unsigned d=0;d<sizeof damages/sizeof*damages;d++){
        if(terrain&&!hard)continue; /* soft-only cases and recovery are covered separately below */
        runtime_cheat_set(CHEAT_GLOOM_IMMUNITY,pass==1);runtime_cheat_set(CHEAT_HEALTH,heal);
        ratio=2.0f;int damage=damages[d],oldBroken=8,yellowHp=extra?12:0;setup(player,damage,hard,full,terrain?4:0,yellowHp,oldBroken,permanent);
        int immune=pass==1&&player,normal=hard&&!immune?0:damage;
        int expectedHP=72,expectedYellow=yellowHp,expectedBroken=oldBroken,expectedMax=80,amount=0;
        if(hard&&!immune){
            int n=damage*(full?1:2);amount=((n+3)/4)*4;if(amount<4)amount=4;
            if(expectedYellow>0)expectedYellow=0;
            else if(permanent){int consumed=amount<oldBroken?amount:oldBroken;expectedBroken-=consumed;expectedMax-=amount;if(expectedMax<0)expectedMax=0;}
            else{expectedBroken+=amount;if(expectedBroken>expectedMax)expectedBroken=expectedMax;}
        }
        gloom_corruption(m.base+0x441480,life,life+0x1968,params);
        CHECK(value(broken,8)==expectedBroken);CHECK(value(maxhp,8)==expectedMax);CHECK(value(yellow,8)==expectedYellow);
        int cap=expectedMax-expectedBroken;if(expectedHP>cap)expectedHP=cap;if(expectedHP<0)expectedHP=0;
        CHECK(value(hp,8)==expectedHP);CHECK(value(guard,8)==12);CHECK(value(life,0x18f0)==amount);CHECK(value(life,0x1a8)==damage);
        /* Real Life440314..31c admits heart conversion first, then branches440320 to ordinary HP.
           Run the same order so off-mode damage still feeds its native conversion before it is zeroed. */
        int left=normal>expectedYellow?normal-expectedYellow:0;expectedHP-=left;if(expectedHP<0)expectedHP=0;
        expectedYellow-=normal;if(expectedYellow<0)expectedYellow=0;
        gloom_health(m.base+0x440380,life,life+0x1968);
        CHECK(value(hp,8)==expectedHP);CHECK(value(yellow,8)==expectedYellow);CHECK(value(life,0x1a8)==normal);CHECK(value(life,0x18e8)==normal);
        void *propertyVtable[3]={NULL,NULL,native_health};pointer(hp,0,propertyVtable);
        gloom_refill(m.base+0x4407d0,life,hp);CHECK(value(hp,8)==(heal&&player?80:expectedHP));
        CHECK(value(broken,8)==expectedBroken);CHECK(value(maxhp,8)==expectedMax);
    }
    /* Terrain tick immunity still allows ordinary enemy HP damage on the same terrain. Existing broken
       hearts can recover through the unchanged bit3 native atomic path; immunity never consumes guard stock. */
    for(unsigned pass=0;pass<3;pass++)for(unsigned player=0;player<2;player++)for(unsigned recover=0;recover<2;recover++)for(unsigned permanent=0;permanent<2;permanent++)for(unsigned guardRoute=0;guardRoute<2;guardRoute++)for(unsigned d=0;d<3;d++){
        runtime_cheat_set(CHEAT_GLOOM_IMMUNITY,pass==1);runtime_cheat_set(CHEAT_HEALTH,0);
        terrainAllowed=!guardRoute;int damage=(int)d*7;setup(player,damage,0,0,4|(recover?8:0),0,8,permanent);
        gloom_corruption(m.base+0x44057c,life,life+0x1968,params);
        int immune=pass==1&&player,expectedBroken=immune?(recover?4:8):(guardRoute?8:(permanent?4:12)),expectedMax=!immune&&permanent&&!guardRoute?76:80;
        CHECK(value(broken,8)==expectedBroken);CHECK(value(maxhp,8)==expectedMax);CHECK(value(life,0x1a8)==damage);CHECK(value(guard,8)==(!immune&&guardRoute?8:12));
        int expectedHP=72>expectedMax-expectedBroken?expectedMax-expectedBroken:72;
        gloom_health(m.base+0x440380,life,life+0x1968);CHECK(value(hp,8)==expectedHP-damage);
    }
    pthread_jit_write_protect_np(0);
    unsigned n=sizeof cheat_gloom_sites/sizeof*cheat_gloom_sites,g=sizeof cheat_gloom_guards/sizeof*cheat_gloom_guards;
    for(unsigned bad=0;bad<n+g;bad++){
        memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;
        uint64_t at=bad<n?cheat_gloom_sites[bad].site:cheat_gloom_guards[bad-n].site;word(&m,at,0xd503201f);
        runtime_cheat_available_set(CHEAT_GLOOM_IMMUNITY,0);runtime_cheat_set(CHEAT_GLOOM_IMMUNITY,1);cheats_gloom_install(&m);
        CHECK(!atomic_load(&available[CHEAT_GLOOM_IMMUNITY]));CHECK(!runtime_cheat_enabled(CHEAT_GLOOM_IMMUNITY));
        for(unsigned i=0;i<n;i++)CHECK(*(uint32_t*)(m.base+cheat_gloom_sites[i].site)==(at==cheat_gloom_sites[i].site?0xd503201fu:cheat_gloom_sites[i].expected));
    }
    memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;cheats_gloom_install(&m);CHECK(!atomic_load(&available[CHEAT_GLOOM_IMMUNITY]));
    for(unsigned i=0;i<n;i++)CHECK(*(uint32_t*)(m.base+cheat_gloom_sites[i].site)==cheat_gloom_sites[i].expected);
    CHECK(!cheat_hook_call(&m,0,0,NULL,NULL,0));free(input);munmap(m.base,m.size);
    printf("PASS: %u native ARM64 Gloom assertions (ordinary enemy HP loss,soft/hard/full,broken/max hearts,yellow absorption,native recovery,health toggle independent,Player scope,off/on/off,NZCV/scratch,55 guards). No gameplay.\n",checks);return 0;
}
