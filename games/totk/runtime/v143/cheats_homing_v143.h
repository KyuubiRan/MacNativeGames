/* TOTK1.4.3 / BID277178B7DBA1B6D4. Item_Enemy_19's original AttachmentParam has
   AdditionalSubType.Homing39 (enum36534c8[39]). Arrow flight's refresh1d22a54 queries
   this trait at1d22ac0 and writes only bit1 of flight+1f2. Its initialization then
   copies the native shot target at1d22664;1d25be4/1d26250 retain native target validity,
   weak-point selection and steering. Reuse that flag, without creating/consuming an eye
   or replacing other fused traits. Refresh runs at initialization and during flight.
   Prepare::acquire1d1f064 separately gates the native enemy search on affiliation and a real fused eye.
   At1d1f0c8, verified Player ownership allows the same search at1d1f124 with or without an accessory. Native range,
   enemy filters, direction scoring and target publication at1d1f568 remain unchanged.
   flight+50 is Shootable; its creator ActorLink+70 is resolved by the same native path
   as1bf6488/1bf703c. Require NormalArrow, actor.Shootable440 identity and creator.Player3a8.
   Live1.4.3 NormalArrow's Shootable+24 is0; the previous assumed Arrow1 rejected every plain arrow.
   No material, inventory or damage changes. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
typedef struct{void *actor;uint8_t owns,padding[7];} CheatHomingActor;
static void (*cheat_homing_refresh_native)(void *);
static void (*cheat_homing_resolve_native)(void *,CheatHomingActor *);
static void (*cheat_homing_release_native)(CheatHomingActor *);
static uintptr_t cheat_homing_ptr(const void *p,unsigned at){uintptr_t v;memcpy(&v,(const uint8_t*)p+at,8);return v;}
static int cheat_homing_player(void *flight){
    if(!runtime_cheat_enabled(CHEAT_ARROW_HOMING)||!flight)return 0;
    void *actor=(void*)cheat_homing_ptr(flight,0x18),*shootable=(void*)cheat_homing_ptr(flight,0x50);
    if(!actor||!shootable||cheat_homing_ptr(shootable,0x18)!=(uintptr_t)actor)return 0;
    uintptr_t arrowComponents=cheat_homing_ptr(actor,0x228);
    const char *name=(const char*)cheat_homing_ptr(actor,0x18);
    if(!arrowComponents||cheat_homing_ptr((void*)arrowComponents,0x440)!=(uintptr_t)shootable||
       !name||strcmp(name,"NormalArrow"))return 0;
    CheatHomingActor creator={0};
    cheat_homing_resolve_native((uint8_t*)shootable+0x70,&creator);
    uintptr_t components=creator.actor?cheat_homing_ptr(creator.actor,0x228):0;
    int player=components&&cheat_homing_ptr((void*)components,0x3a8);
    cheat_homing_release_native(&creator);
    return player;
}
static void cheat_homing_refresh(void *flight){
    cheat_homing_refresh_native(flight);
    if(cheat_homing_player(flight))((uint8_t*)flight)[0x1f2]|=2;
}
static const struct{uint64_t site;uint32_t expected;unsigned entry;} cheat_homing_sites[]={
    {0x1d22a54,0xa9be7bfd,1}, /* the Arrow flight trait refresh, including its un-fused early return */
    {0x1d1f0c8,0xb4002080,1}, /* affiliation lookup, before the native eye gates */
};
static const struct{uint64_t site;uint32_t expected;} cheat_homing_guards[]={
    {0x1d22a58,0xa9014ff4},{0x1d22a5c,0x910003fd},{0x1d22a60,0xf9402808},
    {0x1d22a64,0x3907c81f},{0x1d22a68,0xaa0003f3},{0x1d22a6c,0xf9409914},
    {0x1d22a78,0x36000760},{0x1d22a98,0xf9409114},{0x1d22ab0,0x528004e1},
    {0x1d22ac0,0x97f805f3},{0x1d22ac4,0x3947ca68},{0x1d22acc,0x52800049},
    {0x1d22ad0,0x1a9f1129},{0x1d22ae0,0x2a090108},{0x1d22ae4,0x3907ca68},
    {0x1d22b5c,0x97f80c4d},{0x1d22b60,0xbd017660},{0x1d22b64,0xa9414ff4},
    {0x1d22b68,0xa8c27bfd},{0x1d22b6c,0xd65f03c0},
    {0x1d22028,0x9400028b},{0x1d24e2c,0x17fff70a}, /* both original callers remain native */
    {0x1d221d8,0x3947ca68},{0x1d221dc,0x37082448},{0x1d22664,0x9100e2b6},
    {0x1d22694,0xaa1603e1},{0x1d2269c,0x979237de}, /* original target ActorLink copy */
    {0x1d25c84,0x9101c276},{0x1d25c8c,0x97ffe13d},{0x1d25d98,0xaa1603e2},
    {0x1d25d9c,0x9400012d},{0x1d25f5c,0xbd011661}, /* native target validation, aim point and steering */
    {0x1951368,0xf9411408},{0x1951370,0xf9422100}, /* actor.Shootable440 */
    {0x1d1f0b4,0x97fb5cf5},{0x1d1f0b8,0xb4002100},{0x1d1f0bc,0xaa0003f3},
    {0x1d1f0c4,0x97f0c1dc},{0x1d1f0cc,0xb9403408},{0x1d1f0d0,0x7100191f},{0x1d1f0d4,0x54002021},
    {0x1d1f0d8,0xaa1603e0},{0x1d1f0dc,0x97924f91},{0x1d1f0e0,0x36001ea0},{0x1d1f0e4,0x9101e3e8},
    {0x1d1f11c,0x3945e2c8},{0x1d1f120,0x36381ca8}, /* native fused-eye Homing39 bit */
    {0x1d1f124,0xd0007f08},{0x1d1f138,0xf9400eb7},{0x1d1f164,0x910ad2f4},
    {0x1d1f218,0x97a80246},{0x1d1f55c,0x9100e260},{0x1d1f568,0x9792442b},
    {0x1d1f8dc,0x97fffde2}, /* prepare calls native acquisition before firing */
    {0x1bf649c,0x9101c000},{0x1bf64a4,0x9796e5d0},
    {0x1bf705c,0x97f56f45},{0x1952d78,0xf9422500}, /* creator -> Shooter component */
    {0x1afc00,0xaa0803f3},{0x1afc04,0xb9401008}, /* native indirect ScopedActor result */
    {0xc7b9ec,0x39402008},{0xc7ba10,0x51000529},{0xc7ba14,0x880a7d09},
};
static void cheats_homing_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    int valid=1;
    for(unsigned i=0;i<sizeof cheat_homing_sites/sizeof*cheat_homing_sites;i++){
        uint32_t w=0;if(cheat_homing_sites[i].site+4<=m->text_end)memcpy(&w,m->base+cheat_homing_sites[i].site,4);
        if(w!=cheat_homing_sites[i].expected)valid=0;
    }
    for(unsigned i=0;i<sizeof cheat_homing_guards/sizeof*cheat_homing_guards;i++){
        uint32_t w=0;if(cheat_homing_guards[i].site+4<=m->text_end)memcpy(&w,m->base+cheat_homing_guards[i].site,4);
        if(w!=cheat_homing_guards[i].expected)valid=0;
    }
    if(m->file_size<0x3653608||memcmp(m->base+0x3653111,"Homing",7))valid=0;
    uint64_t stub=valid?cheat_reserve_stub(m,192):UINT64_MAX;
    if(stub!=UINT64_MAX){
        cheat_homing_refresh_native=(void*)(m->base+stub+64);
        cheat_homing_resolve_native=(void*)(m->base+stub+72);
        cheat_homing_release_native=(void*)(m->base+0xc7b9ec);
        uint32_t code[24];for(unsigned i=0;i<24;i++)code[i]=0xd503201f;
        code[0]=0xa9bf47f0;code[1]=0x58000270;code[2]=0x88dffe10;code[3]=0x34000130;
        code[4]=0xa8c147f0;code[5]=0x58000230;code[6]=0xd61f0200;
        code[12]=0xa8c147f0;code[13]=branch(stub+52,stub+64);
        code[16]=cheat_homing_sites[0].expected;code[17]=branch(stub+68,0x1d22a58);
        code[18]=0xaa0103e8;code[19]=branch(stub+76,0x1afbe4); /* x1 -> indirect result x8 */
        uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_ARROW_HOMING);
        uint64_t callback=(uintptr_t)runtime_hle_wrap_named((void*)cheat_homing_refresh,"Player native eye homing");
        memcpy(code+20,&flag,8);memcpy(code+22,&callback,8);memcpy(m->base+stub,code,sizeof code);
        uint32_t jump=branch(0x1d22a54,stub);memcpy(m->base+0x1d22a54,&jump,4);
        /* x19=shot, x20=Player control, x21=Prepare and x22=accessory link are callee-saved.
           At this boundary x1..x18 and caller FP registers are dead: each is redefined by the original
           eye-resolution or search block. Preserve x0 (the original affiliation component), LR and scratch pair.
           Off/non-Player retains the original affiliation and eye gates. */
        uint64_t acquire=stub+96;
        uint32_t gate[24];for(unsigned i=0;i<24;i++)gate[i]=0xd503201f;
        gate[0]=0xa9be7be0;gate[1]=0xa90147f0; /* stp x0,lr pre32; stp x16,x17 at16 */
        gate[2]=0x58000250;gate[3]=0x88dffe10;gate[4]=0x34000190; /* off -> original at+64 */
        gate[5]=0xaa1503e0;gate[6]=0x58000210;gate[7]=0xd63f0200; /* player predicate(Prepare) */
        gate[8]=0x34000100; /* non-Player -> original at+64 */
        gate[9]=0xa94147f0;gate[10]=0xa8c27be0;gate[11]=branch(acquire+44,0x1d1f124);
        gate[16]=0xa94147f0;gate[17]=0xa8c27be0;
        gate[14]=branch(acquire+56,0x1d1f0cc);
        gate[18]=0xb5ffff80; /* CBNZ x0 to gate[14] */
        gate[19]=branch(acquire+76,0x1d1f4d8);
        uint64_t predicate=(uintptr_t)runtime_hle_wrap_named((void*)cheat_homing_player,"Player eye target acquisition");
        memcpy(gate+20,&flag,8);memcpy(gate+22,&predicate,8);memcpy(m->base+acquire,gate,sizeof gate);
        jump=branch(0x1d1f0c8,acquire);memcpy(m->base+0x1d1f0c8,&jump,4);
    }
    runtime_cheat_available_set(CHEAT_ARROW_HOMING,stub!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 Player arrow homing=%d (native eye target acquisition, trait and steering; other fused traits retained)\n",stub!=UINT64_MAX);
}
#endif
