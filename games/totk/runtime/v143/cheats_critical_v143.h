/* Native last-durability melee critical, TOTK1.4.3 / BID277178B7DBA1B6D4.
   1b69270 returns component.type38==1 && (Equipment1830.life8+1840.life8)<2. Its attack-only caller
   1b691e0 sets Critical attribute12 through1b691e4..1b691f0. Force that predicate for Player-owned standard
   melee weapons only; leave real durability and the other two predicate callers (break/action logic) native.
   This is NOT WeaponRicketyCritical39/RicketyDamageUp's separate low-durability weapon trait at1b69144.
   Native2fb468 resolves the component's owning actor link with generation/lifetime validation. The original
   caller1b690c4..1b690e4 uses this resolver then actor.components.Player3a8, proving the ownership contract.
   Included after cheats_patch_v143.h. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static int (*cheats_critical_query_native)(void *);
static void *(*cheats_critical_owner_native)(void *);
static uintptr_t cheats_critical_ptr(const void *p,unsigned offset){
    uintptr_t v;memcpy(&v,(const uint8_t *)p+offset,8);return v;
}
static int cheats_critical_query(void *component,const uint64_t *attributes){
    int native=cheats_critical_query_native(component);
    if(native||!runtime_cheat_enabled(CHEAT_CRITICAL)||!attributes)return native;
    unsigned type;memcpy(&type,(const uint8_t *)component+0x38,4);
    if(type!=1||(*attributes&((1ULL<<50)|(1ULL<<55))))return native; /* thrown boomerang / weapon throw */
    uintptr_t weapon=cheats_critical_ptr(component,0x18);
    uintptr_t components=weapon?cheats_critical_ptr((void *)weapon,0x228):0;
    if(!components||!cheats_critical_ptr((void *)components,0x2f8))return native;
    const char *name=(const char *)cheats_critical_ptr((void *)weapon,0x18);
    /* Original RSDB/GameActorInfo.Product.143.rstbl.byml.zs contains126 actors in these melee families,
       including rods, boomerangs, two-handed axes/torches and Master Sword (Sword070, SmallSword, MaxLife40).
       Explicitly
       exclude bows, shields, projectiles, unarmed actors and unknown/custom actor families. */
    if(!name||(strncmp(name,"Weapon_Sword_",13)&&strncmp(name,"Weapon_Lsword_",14)&&strncmp(name,"Weapon_Spear_",13)))return native;
    void *owner=cheats_critical_owner_native(component);
    uintptr_t owner_components=owner?cheats_critical_ptr(owner,0x228):0;
    return owner_components&&cheats_critical_ptr((void *)owner_components,0x3a8)?1:native;
}
static void cheats_critical_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    static const struct{uint64_t site;uint32_t expected;unsigned displaced;} sites[]={
        {0x1b691e0,0x94000024,1},
    };
    static const struct{uint64_t site;uint32_t expected;} guards[]={
        /* Original predicate in full: no stores, sum real base/fused life, compare2, return LT. */
        {0x1b69270,0xb9403808},{0x1b69274,0x7100051f},{0x1b69278,0x54000201},
        {0x1b6927c,0xf9400c08},{0x1b69280,0xf9411508},{0x1b69284,0xb40001a8},
        {0x1b69288,0xf9417d09},{0x1b6928c,0xb4000169},{0x1b69290,0xf94c1928},
        {0x1b69294,0xb4000048},{0x1b69298,0xb9400908},{0x1b6929c,0xf94c2129},
        {0x1b692a0,0xb4000049},{0x1b692a4,0xb9400929},{0x1b692a8,0x0b080128},
        {0x1b692ac,0x7100091f},{0x1b692b0,0x1a9fa7e0},{0x1b692b4,0xd65f03c0},
        {0x1b692b8,0x2a1f03e0},{0x1b692bc,0xd65f03c0},
        /* Modify the attack-attribute call only, not the shared predicate or break/action callers. */
        {0x1b69188,0xaa0103f6},{0x1b6918c,0xaa0003f5}, /* x22=attributes,x21=damage component */
        {0x1b691dc,0xaa1503e0},{0x1b691e4,0x36000080},{0x1b691e8,0xf94002c8},
        {0x1b691ec,0xb2740108},{0x1b691f0,0xf90002c8},
        /* Native owner resolver and its Player ownership use in the same damage-component family. */
        {0x1b690c0,0xaa1403e0},{0x1b690c4,0x979e48e9},{0x1b690cc,0xf9411408},{0x1b690d4,0xf941d508},
        {0x2fb488,0xb9403008},{0x2fb49c,0xf9400c16},{0x2fb4a8,0xf9401418},{0x2fb6f4,0xaa1403e0},
        {0x1bd9f98,0x97fe3cb6},{0x1cc4aac,0x97fa91f1}, /* other native predicate callers remain unchanged */
    };
    int valid=1;
    for(unsigned i=0;i<sizeof sites/sizeof *sites;i++){
        uint32_t w=0;if(sites[i].site+4<=m->text_end)memcpy(&w,m->base+sites[i].site,4);if(w!=sites[i].expected)valid=0;
    }
    for(unsigned i=0;i<sizeof guards/sizeof *guards;i++){
        uint32_t w=0;if(guards[i].site+4<=m->text_end)memcpy(&w,m->base+guards[i].site,4);if(w!=guards[i].expected)valid=0;
    }
    if(m->file_size<0x3665e0b||memcmp(m->base+0x3665e01," Critical",10))valid=0;
    uint64_t stub=valid?cheat_reserve_stub(m,112):UINT64_MAX;
    if(stub!=UINT64_MAX){
        cheats_critical_query_native=(void *)(m->base+0x1b69270);
        cheats_critical_owner_native=(void *)(m->base+0x2fb468);
        uint32_t code[28];for(unsigned i=0;i<28;i++)code[i]=0xd503201f;
        code[0]=0xa9bf47f0;code[1]=0x580002f0;code[2]=0x88dffe10;
        code[3]=0x340001b0; /* cbz w16,+64; all selection instructions preserve NZCV */
        code[4]=0xa8c147f0;code[5]=0xaa1603e1; /* original x0=component, expose x22 attack attributes asx1 */
        code[6]=0x58000290;code[7]=0xd61f0200; /* tail-call callback, retain original native LR */
        code[16]=0xa8c147f0;code[17]=branch(stub+68,0x1b69270); /* off: exact native predicate and ABI */
        uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_CRITICAL);
        uint64_t callback=(uintptr_t)runtime_hle_wrap_named((void *)cheats_critical_query,"Player last-durability critical");
        memcpy(code+24,&flag,8);memcpy(code+26,&callback,8);memcpy(m->base+stub,code,sizeof code);
        uint32_t call=branch(sites[0].site,stub)|0x80000000u;memcpy(m->base+sites[0].site,&call,4);
    }
    runtime_cheat_available_set(CHEAT_CRITICAL,stub!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 Player melee last-durability critical=%d (real durability unchanged; default off)\n",stub!=UINT64_MAX);
}
#endif
