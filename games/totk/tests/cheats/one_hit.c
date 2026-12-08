/* Original1.4.3 damage settlement, original cap/minimum/rejection/atomic arithmetic,
   actual installed host call and C++ indirect result ABI. No game process executes. */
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
#include "v143/cheats_one_hit_v143.h"
#include "v143/cheats_vitals_v143.h"
#include "v143/cheats_critical_v143.h"
extern void one_hit_resolver_boundary(void);
extern void one_hit_health(void*,void*,void*);
static unsigned checks,hints,resolutions;
static int rejected,borrowed;
static unsigned char target[0x300],targetComponents[0x600],targetAffiliation[0x40],targetLife[0x1900],health[0x40];
static unsigned char source[0x300],sourceComponents[0x600],sourceHolder[0x60];
static void *expectedCalculator,*expectedResult;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"failed line %d: %s\n",__LINE__,#x);abort();}}while(0)
static void pointer_at(void *p,unsigned at,const void *v){memcpy((uint8_t*)p+at,&v,8);}
static void integer_at(void *p,unsigned at,int32_t v){memcpy((uint8_t*)p+at,&v,4);}
static int32_t integer(void *p,unsigned at){int32_t v;memcpy(&v,(uint8_t*)p+at,4);return v;}
void one_hit_resolve(void *link,CheatOneHitActor *out){
    CHECK(link==(uint8_t*)expectedResult+0x20);CHECK(out);CHECK(!out->actor&&!out->owns);resolutions++;
    uintptr_t holder=cheat_one_hit_pointer(link,8);
    if(holder&&integer(link,0x10)==integer((void*)holder,0x48)){
        out->actor=(void*)cheat_one_hit_pointer((void*)holder,0x40);
        if(out->actor&&!borrowed){out->owns=1;integer_at(out->actor,0x1b0,integer(out->actor,0x1b0)+1);}
    }
}
static int native_extension(void *calculator,void *state,void *result){CHECK(calculator==expectedCalculator);CHECK(state);CHECK(result==expectedResult);return rejected;}
static int native_hint_class(void *actor){CHECK(actor==target);hints++;return 1;}
static void native_health_update(void *property){CHECK(property==health);}
static void word(Module *m,uint64_t at,uint32_t v){memcpy(m->base+at,&v,4);}
static void native_stub(Module *m,uint64_t at,void *f){word(m,at,0x58000050);word(m,at+4,0xd61f0200);pointer_at(m->base,(unsigned)at+8,f);}
static void seal(Module *m){sys_icache_invalidate(m->base,m->size);pthread_jit_write_protect_np(1);}
static void actors(const char *name,int affiliation,int playerTarget,int playerSource,int sourceValid,int hp){
    memset(target,0,sizeof target);memset(targetComponents,0,sizeof targetComponents);memset(targetAffiliation,0,sizeof targetAffiliation);memset(targetLife,0,sizeof targetLife);memset(health,0,sizeof health);
    memset(source,0,sizeof source);memset(sourceComponents,0,sizeof sourceComponents);memset(sourceHolder,0,sizeof sourceHolder);
    pointer_at(target,0x18,name);pointer_at(target,0x228,targetComponents);
    pointer_at(targetComponents,0xf0,targetAffiliation);pointer_at(targetComponents,0x2f8,targetLife);
    pointer_at(targetComponents,0x3a8,playerTarget?target:NULL);integer_at(targetAffiliation,0x28,affiliation);
    pointer_at(targetLife,0x18,target);pointer_at(targetLife,0x1830,health);integer_at(health,8,hp);integer_at(health,0x18,hp+20);
    pointer_at(source,0x18,"Player");pointer_at(source,0x228,sourceComponents);pointer_at(sourceComponents,0x3a8,playerSource?source:NULL);
    pointer_at(sourceHolder,0x40,sourceValid?source:NULL);integer_at(sourceHolder,0x48,7);
}
int main(int argc,char **argv){
    CHECK(argc==2);FILE *f=fopen(argv[1],"rb");CHECK(f);fseek(f,0,SEEK_END);size_t size=ftell(f);rewind(f);
    void *input=malloc(size);CHECK(input);CHECK(fread(input,1,size,f)==size);fclose(f);
    Module m={.name="offline-one-hit",.file_size=0x5000000,.size=0x5004000,.text_end=0x2bb9c00,.patch_off=0x4800000};CHECK(size<m.patch_off);
    m.base=mmap(NULL,m.size,PROT_READ|PROT_WRITE|PROT_EXEC,MAP_PRIVATE|MAP_ANON|MAP_JIT,-1,0);CHECK(m.base!=MAP_FAILED);
    pthread_jit_write_protect_np(0);memcpy(m.base,input,size);cheats_one_hit_install(&m);CHECK(atomic_load(&available[CHEAT_ONE_HIT]));CHECK(!runtime_cheat_enabled(CHEAT_ONE_HIT));
    CHECK(!memcmp(m.base+0x1b691e0,(uint8_t*)input+0x1b691e0,4));CHECK(!memcmp(m.base+0x4407d0,(uint8_t*)input+0x4407d0,4));
    cheats_vitals_install(&m);cheats_critical_install(&m);
    CHECK(atomic_load(&available[CHEAT_HEALTH]));CHECK(atomic_load(&available[CHEAT_CRITICAL]));CHECK(atomic_load(&available[CHEAT_ONE_HIT]));
    /* Execute the entire original31dbc0. Only opaque game services are bounded here; the entry rejection,
       extension result branch, cap, minimum flag, native1ccebcc hint logic and atomic damage sum execute. */
    native_stub(&m,0x1cceaac,native_extension);native_stub(&m,0x19691ec,native_hint_class);
    native_stub(&m,0x5fe3b0,one_hit_resolver_boundary);
    word(&m,0x1b2f20,0x52800000);word(&m,0x1b2f24,0xd65f03c0); /* no history links; resolver above independently handles real source link */
    word(&m,0x1ccecb4,0xd65f03c0); /* bounded native per-hit history queue */
    pointer_at(m.base,0x3a82e70,m.base+0x4700100); /* native hint no HUD instance */
    /* Execute health's original property vcall after its installed veneer for coexistence. */
    word(&m,0x4407dc,0xf9401bfe);word(&m,0x4407e0,0xd65f03c0);seal(&m);
    void(*settle)(void*,void*,void*)=(void*)(m.base+0x31dbc0);
    const struct{const char *name;int affiliation,playerTarget,playerSource,sourceValid,hp,eligible;} cases[]={
        {"Enemy_Bokoblin_Junior",1,0,1,1,300,1},{"Enemy_Zonau_Robot_Junior",2,0,1,1,100,1},
        {"Enemy_Sandworm",3,0,1,1,1000,1},{"Enemy_LikeLike_Plane",4,0,1,1,500,1},
        {"Enemy_Assassin_Junior",11,0,1,1,200,1},{"Enemy_Lynel_Senior",1,0,1,1,5000,1},
        {"Npc_Soldier_001",1,0,1,1,300,0},{"Npc_RaumiGolem_Sage",7,0,1,1,300,0},
        {"Player",6,1,1,1,40,0},{"Enemy_Test",1,1,1,1,300,0},
        {"Enemy_Bokoblin_Junior",8,0,1,1,300,0},{"Enemy_Bokoblin_Junior",10,0,1,1,300,0},
        {"Enemy_Bokoblin_Junior",0,0,1,1,300,0},{"Enemy_Bokoblin_Junior",12,0,1,1,300,0},
        {"Weapon_Sword_001",1,0,1,1,40,0},{"SpObj_FlameThrower_A_01",1,0,1,1,300,0},
        {"Enemy_Bokoblin_Junior",1,0,0,1,300,0},{"Enemy_Bokoblin_Junior",1,0,1,0,300,0},
        {"Enemy_Bokoblin_Junior",1,0,1,1,0,0},{"Enemy_Bokoblin_Junior",1,0,1,1,100000000,1},
    };
    const int damageValues[]={-3,0,1,8,400};
    for(unsigned pass=0;pass<3;pass++)for(unsigned i=0;i<sizeof cases/sizeof*cases;i++)for(unsigned di=0;di<sizeof damageValues/sizeof*damageValues;di++)for(unsigned mode=0;mode<16;mode++){
        runtime_cheat_set(CHEAT_ONE_HIT,pass==1);runtime_cheat_set(CHEAT_CRITICAL,1);runtime_cheat_set(CHEAT_HEALTH,1);
        actors(cases[i].name,cases[i].affiliation,cases[i].playerTarget,cases[i].playerSource,cases[i].sourceValid,cases[i].hp);
        unsigned char calculator[0x300]={0},state[0x100]={0},result[0x100]={0},saved[0x100];
        expectedCalculator=calculator;expectedResult=result;pointer_at(calculator,8,target);
        integer_at(result,0,damageValues[di]);integer_at(result,0x14,7);integer_at(result,0x78,1);integer_at(result,0x60,1);
        integer_at(result,0xc8,6);integer_at(result,0xcc,12);integer_at(result,0xd0,12);integer_at(result,0xd4,12);integer_at(result,0xd8,12);
        pointer_at(result,0x28,sourceHolder);integer_at(result,0x30,7); /* source ActorLink starts+20 */
        uint64_t attributes=(1ULL<<12)|(1ULL<<9);if(mode==1)attributes|=1ULL<<41;pointer_at(result,0x68,(void*)(uintptr_t)attributes);
        if(mode==2){result[0x1c]=1;integer_at(result,0x18,20);} /* native phase/remaining budget */
        if(mode==3)integer_at(result,0x30,8); /* stale source generation */
        if(mode==4)integer_at(result,0xc8,10); /* PlayerCreated / incidental ownership is not direct Player credit */
        if(mode==5)integer_at(calculator,0x18,INT32_MAX-20); /* bounded native addition */
        if(mode==6)integer_at(calculator,0x10,1); /* native disabled damage aggregation */
        if(mode==8)pointer_at(sourceHolder,0x40,target); /* self provenance */
        if(mode==9)pointer_at(target,0x228,NULL);
        if(mode==10)pointer_at(targetComponents,0xf0,NULL);
        if(mode==11)pointer_at(targetComponents,0x2f8,NULL);
        if(mode==12)pointer_at(targetLife,0x1830,NULL);
        if(mode==13)pointer_at(target,0x18,NULL);
        if(mode==14){result[0x1c]=1;integer_at(result,0x18,0);} /* phase cannot take damage */
        borrowed=mode==15;
        rejected=mode==7;if(rejected)calculator[0xc2]=3;
        memcpy(saved,result,sizeof result);unsigned beforeHints=hints;
        int base=mode==1?1:damageValues[di];if(mode==2&&base>20)base=20;if(mode==14&&base>0)base=0;
        int expected=base;
        if(pass==1&&cases[i].eligible&&base>0&&mode!=1&&mode!=3&&mode!=4&&mode!=6&&(mode<8||mode==15)&&!rejected){
            int fatal=cases[i].hp;if(mode==2&&fatal>20)fatal=20;if(mode==5&&fatal>20)fatal=20;if(fatal>base)expected=fatal;
        }
        if(rejected)expected=base; /* early rejected native path never calls the hook */
        int initial=integer(calculator,0x18);settle(calculator,state,result);
        CHECK(integer(result,0)==expected);
        CHECK(integer(calculator,0x18)==(rejected||mode==6?initial:(int32_t)((uint32_t)initial+(uint32_t)expected)));
        CHECK(hints==beforeHints+(unsigned)(!rejected&&base>=1));
        CHECK(integer(source,0x1b0)==0);CHECK(integer(target,0x1b0)==0);CHECK(integer(health,8)==cases[i].hp); /* refs balanced; HP is never written directly */
        CHECK(cheat_one_hit_pointer(result,0x68)==attributes);CHECK(!memcmp(result+0x20,saved+0x20,0x18));
        /* Critical and health switches coexist: the critical attribute survives and friendly/player hits retain native damage. */
        CHECK(runtime_cheat_enabled(CHEAT_CRITICAL));CHECK(runtime_cheat_enabled(CHEAT_HEALTH));
    }
    /* Invalid native hit rows return before the hook, regardless of player identity. */
    for(unsigned kind=0;kind<2;kind++){
        actors("Enemy_Bokoblin_Junior",1,0,1,1,300);unsigned char calculator[0x300]={0},state[0x100]={0},result[0x100]={0};
        expectedCalculator=calculator;expectedResult=result;pointer_at(calculator,8,target);integer_at(result,0,1);integer_at(result,0x14,kind?7:0);
        runtime_cheat_set(CHEAT_ONE_HIT,1);unsigned before=resolutions;settle(calculator,state,result);CHECK(integer(calculator,0x18)==0);CHECK(integer(result,0)==1);CHECK(resolutions==before);
    }
    /* Real infinite-health veneer remains Player-only while one-hit is active. */
    void *propertyVtable[3]={NULL,NULL,native_health_update};
    for(unsigned player=0;player<2;player++){
        actors(player?"Player":"Enemy_Bokoblin_Junior",player?6:1,player,1,1,50);pointer_at(health,0,propertyVtable);
        one_hit_health(m.base+0x4407d0,targetLife,health);CHECK(integer(health,8)==(player?70:50));
    }
    pthread_jit_write_protect_np(0);
    for(unsigned bad=0;bad<sizeof cheat_one_hit_guards/sizeof*cheat_one_hit_guards;bad++){
        memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;uint64_t at=cheat_one_hit_guards[bad].site;word(&m,at,0xd503201f);
        runtime_cheat_available_set(CHEAT_ONE_HIT,0);runtime_cheat_set(CHEAT_ONE_HIT,1);cheats_one_hit_install(&m);
        CHECK(!atomic_load(&available[CHEAT_ONE_HIT]));CHECK(!runtime_cheat_enabled(CHEAT_ONE_HIT));
        CHECK(*(uint32_t*)(m.base+0x31e44c)==(at==0x31e44c?0xd503201fu:0x9466c1e0u));
    }
    const uint64_t enumStrings[]={0x36348a6,0x36348db,0x36348e9};
    for(unsigned bad=0;bad<sizeof enumStrings/sizeof*enumStrings;bad++){
        memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=0;m.base[enumStrings[bad]]^=1;
        runtime_cheat_available_set(CHEAT_ONE_HIT,0);cheats_one_hit_install(&m);
        CHECK(!atomic_load(&available[CHEAT_ONE_HIT]));CHECK(*(uint32_t*)(m.base+0x31e44c)==0x9466c1e0u);
    }
    memset(m.base,0,m.size);memcpy(m.base,input,size);cheatStubTop=m.patch_off;cheats_one_hit_install(&m);CHECK(!atomic_load(&available[CHEAT_ONE_HIT]));CHECK(*(uint32_t*)(m.base+0x31e44c)==0x9466c1e0u);
    CHECK(!cheat_hook_call(&m,0,0,NULL,NULL,0));CHECK(resolutions>0);free(input);munmap(m.base,m.size);
    printf("PASS: %u native ARM64 one-hit assertions (whole damage settlement,native cap/minimum/rejection/atomic sum,Player/hostile ownership,friendly/NPC/self/object/stale links,owned+borrowed ref release,critical+health coexistence,off/on/off,47 instruction+3 enum guards). No gameplay.\n",checks);return 0;
}
