/* TOTK1.4.3 / BID277178B7DBA1B6D4. Accepted Player -> hostile Enemy damage only.
   31dbc0 rejects invalid hits, runs extension/shield rejection and the native damage cap, then
   calls1ccebcc at31e44c immediately before loading/aggregating the accepted integer damage.
   Preserve that call and raise a positive ordinary hit to current HP, respecting the native cap.
   AttackAttribute.Instakill25 exists, but its specialized handler1cd7494 does not establish generic
   enemy death semantics. Do not add it, change health directly, or bypass boss/guard rejection.
   1cd18d0 stores the credited source ActorLink at result+20 and affiliation at+c8. Native5fe3b0
   resolves this link with generation/lifetime validation into an indirect16-byte ScopedActor;
   c7b9ec releases it. Player component3a8 and live target affiliation f0.28 prove the scope.
   Enum3634920: None0,Enemy1,EnemyZonau2,Predator3,EnemyLikeLike4,Neutral5,Player6,
   Sage7,Friendly8,DomesticAnimal9,PlayerCreated10,EnemyAssassin11,undefined12. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
typedef struct{void *actor;uint8_t owns,padding[7];} CheatOneHitActor;
static void (*cheat_one_hit_native_hint)(void *,void *);
static void (*cheat_one_hit_resolve_actor)(void *,CheatOneHitActor *);
static void (*cheat_one_hit_release_actor)(CheatOneHitActor *);
static uintptr_t cheat_one_hit_pointer(const void *p,unsigned offset){uintptr_t v;memcpy(&v,(const uint8_t*)p+offset,8);return v;}
static int32_t cheat_one_hit_integer(const void *p,unsigned offset){int32_t v;memcpy(&v,(const uint8_t*)p+offset,4);return v;}
static void cheat_one_hit_apply(void *calculator,void *result){
    cheat_one_hit_native_hint(calculator,result);
#ifdef TOTK_KILL_AURA_RESULT
    if(TOTK_KILL_AURA_RESULT(result))return;
#endif
    if(!runtime_cheat_enabled(CHEAT_ONE_HIT))return;
    int32_t damage=cheat_one_hit_integer(result,0);
    uint64_t attributes=cheat_one_hit_pointer(result,0x68);
    if(damage<=0||cheat_one_hit_integer(result,0xc8)!=6||(attributes&(1ULL<<41))||(cheat_one_hit_integer(calculator,0x10)&3))return; /* retain native minimum/disabled damage */
    void *target=(void*)cheat_one_hit_pointer(calculator,8);
    uintptr_t components=target?cheat_one_hit_pointer(target,0x228):0;
    if(!components||cheat_one_hit_pointer((void*)components,0x3a8))return;
    const char *name=(const char*)cheat_one_hit_pointer(target,0x18);
    uintptr_t affiliation=cheat_one_hit_pointer((void*)components,0xf0);
    uintptr_t life=cheat_one_hit_pointer((void*)components,0x2f8);
    if(!name||strncmp(name,"Enemy_",6)||!affiliation||!life)return;
    int32_t kind=cheat_one_hit_integer((void*)affiliation,0x28);
    if(kind!=1&&kind!=2&&kind!=3&&kind!=4&&kind!=11)return;
    uintptr_t health=cheat_one_hit_pointer((void*)life,0x1830);
    int32_t fatal=health?cheat_one_hit_integer((void*)health,8):0;
    if(fatal<=damage)return;
    /* The native cap may describe a phase or the remaining damage budget, not the actor's full HP. */
    if(*((const uint8_t*)result+0x1c)){
        int32_t cap=cheat_one_hit_integer(result,0x18);
        if(cap<fatal)fatal=cap;
    }
    int32_t accumulated=cheat_one_hit_integer(calculator,0x18);
    int32_t remaining=INT32_MAX-(accumulated>0?accumulated:0);
    if(fatal>remaining)fatal=remaining;
    if(fatal<=damage)return;
    CheatOneHitActor source={0};
    cheat_one_hit_resolve_actor((uint8_t*)result+0x20,&source);
    uintptr_t source_components=source.actor?cheat_one_hit_pointer(source.actor,0x228):0;
    if(source.actor&&source.actor!=target&&source_components&&cheat_one_hit_pointer((void*)source_components,0x3a8))memcpy(result,&fatal,4);
    cheat_one_hit_release_actor(&source);
}
static const struct{uint64_t site;uint32_t expected;} cheat_one_hit_guards[]={
    {0x31e44c,0x9466c1e0},{0x31e3e0,0xaa1303e1},{0x31e3f0,0xaa1403e0},
    {0x31e450,0xb9400268},{0x31e454,0xb9401669},{0x31e458,0xb940128a},
    {0x31e45c,0x3700024a},{0x31e468,0x370801ea},
    {0x31e498,0x0b0a010a},{0x31e49c,0x880b7d2a}, /* accepted amount -> native atomic accumulator */
    {0x31dbd4,0xb8414d09},{0x31dbd8,0x340000e9},{0x31dbec,0xb9406049},{0x31dbf0,0x350000a9},
    {0x31dc10,0x36080088},{0x31dc18,0x52800029},{0x31dc1c,0xb9000109}, /* MinimumDamageAttack41 */
    {0x31dc24,0x39407108},{0x31dc34,0xb940190a},{0x31dc3c,0x1a8ab129},{0x31dc40,0xb9000109},
    {0x31dc50,0x9466c397},{0x31dc78,0x54fffbe0}, /* extension rejection remains before the hook */
    {0x1ccebcc,0xa9be7bfd},{0x1ccebd8,0xb940dc28},{0x1ccebf8,0xf9400400},
    {0x1cd18fc,0x91008260},{0x1cd1908,0x97937b43},{0x1cd1914,0x979378b4},
    {0x1cd1920,0xf9411509},{0x1cd1928,0xf9407929},{0x1cd1950,0xb900ca68},
    {0x5fe3cc,0xaa0803f3},{0x5fe4c4,0xb94012a8},
    {0x5fe4d4,0xb940492a},{0x5fe4d8,0x6b08015f},{0x5fe4e0,0xf9402128}, /* native generation test + actor-holder resolution */
    {0xa6d328,0xf9400000},{0xa6d35c,0xb9402809}, /* current affiliation, not default param */
    {0x1952a08,0xf9411408},{0x1952a10,0xf9417d00}, /* native Life component slot2f8 */
    {0x1cd24cc,0xf94c1848},{0x1cd24d4,0xb9400908}, /* native current health property */
    {0xc7b9ec,0x39402008},{0xc7ba0c,0x885f7d09},{0xc7ba10,0x51000529},{0xc7ba14,0x880a7d09},
};
static void cheats_one_hit_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    int valid=1;
    for(unsigned i=0;i<sizeof cheat_one_hit_guards/sizeof*cheat_one_hit_guards;i++){
        uint32_t word=0;
        if(cheat_one_hit_guards[i].site+4<=m->text_end)memcpy(&word,m->base+cheat_one_hit_guards[i].site,4);
        if(word!=cheat_one_hit_guards[i].expected)valid=0;
    }
    if(m->file_size<0x363497e||memcmp(m->base+0x36348a6,"Enemy",6)||memcmp(m->base+0x36348db,"Player",7)||memcmp(m->base+0x36348e9,"Friendly",9))valid=0;
    uint64_t stub=valid?cheat_reserve_stub(m,48):UINT64_MAX;
    if(stub!=UINT64_MAX){
        cheat_one_hit_native_hint=(void*)(m->base+0x1ccebcc);
        cheat_one_hit_resolve_actor=(void*)(m->base+stub+32);
        cheat_one_hit_release_actor=(void*)(m->base+0xc7b9ec);
        uint32_t shim[4]={0xaa0103e8,branch(stub+36,0x5fe3b0),0xd503201f,0xd503201f}; /* C arg1 -> C++ indirect-result x8 */
        memcpy(m->base+stub+32,shim,sizeof shim);
        uint32_t code[8]={0x58000090,0xd61f0200,0xd503201f,0xd503201f,0,0,0xd503201f,0xd503201f};
        uint64_t callback=(uintptr_t)runtime_hle_wrap_named((void*)cheat_one_hit_apply,"Player accepted enemy damage");
        memcpy(code+4,&callback,8);memcpy(m->base+stub,code,sizeof code);
        uint32_t call=branch(0x31e44c,stub)|0x80000000u;memcpy(m->base+0x31e44c,&call,4);
    }
    runtime_cheat_available_set(CHEAT_ONE_HIT,stub!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 Player one-hit hostile enemies=%d (accepted positive damage; native caps,phases,ownership retained)\n",stub!=UINT64_MAX);
}
#endif
