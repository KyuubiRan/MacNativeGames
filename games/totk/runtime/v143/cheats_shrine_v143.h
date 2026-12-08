/* TOTK 1.4.3, BID 277178B7DBA1B6D4. Local SmallDungeon restrictions only.
   OnLoadBancParam.module.ainb copies GameBancParam.IsEnableSpecialPartsCapsule
   into the same-name GameData bool (Murmur3 1c96382f). SmallDungeonBase sets it
   false. Override its five Pouch/UI reads, without writing GameData or inventory.
   Autobuild has separate SmallDungeon calls in action admission, wheel and hint.
   The Amiibo availability query 1f87c98 deliberately remains untouched. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static int (*cheat_shrine_native_scene)(void);
static int (*cheat_shrine_native_bool)(void *,uint8_t *,uint32_t);
static int cheat_shrine_autobuild_scene(void){
    int native=cheat_shrine_native_scene();
    return runtime_cheat_enabled(CHEAT_SHRINE_UNLOCK)?0:native;
}
static int cheat_shrine_capsule_bool(void *manager,uint8_t *out,uint32_t hash){
    int success=cheat_shrine_native_bool(manager,out,hash);
    if(success&&(hash==0x1c96382fu)&&!*out&&runtime_cheat_enabled(CHEAT_SHRINE_UNLOCK)&&cheat_shrine_native_scene())*out=1;
    return success;
}
static const struct{uint64_t site;uint32_t expected;unsigned capsule;} cheat_shrine_sites[]={
    {0x1d015fc,0x979f26e9,0}, /* actual Autobuild admission; player state and ownership below remain native */
    {0x2181600,0x978d26e8,0}, /* Obj_AutoBuilder wheel entry */
    {0x7113d4,0x97f6e773,0},  /* AutoBuilder action hint; selected power hash84328ce6 */
    {0x20bf52c,0x977e183c,1},{0x20bfcec,0x977e164c,1}, /* Pouch special-parts state */
    {0x2125b78,0x977c7ea9,1}, /* quick-select capsule category and disabled hint */
    {0x2178c04,0x977b3286,1}, /* capsule take-out context-menu admission */
    {0x21832a0,0x977b08df,1}, /* capsule selection UI state */
};
static const struct{uint64_t site;uint32_t expected;} cheat_shrine_guards[]={
    {0x4cb1a0,0xa9be7bfd},{0x4cb1ac,0xd001a488},{0x4cb1b4,0xf9463908},
    {0x4561c,0x340007a2},{0x45630,0xf9401008},
    {0x1d015f8,0xaa0003f4},{0x1d01600,0x360000c0},{0x1d01650,0x940025d0},
    {0x1d01658,0x94002632}, /* native ownership/progression check1d0af20 */
    {0x21815f0,0x90005b68},{0x21815f4,0x910d2108},{0x2181604,0x360002e0},
    {0x711228,0x52919cc9},{0x71122c,0x72b08649},{0x711234,0x54000d00},{0x7113d8,0x370000e0},
    {0x20bf520,0x528705e2},{0x20bf524,0x72a392c2},{0x20bf530,0x360003c0},{0x20bf53c,0x35000368},
    {0x20bfcd8,0x528705e2},{0x20bfcdc,0x72a392c2},{0x20bfcf0,0x36000920},{0x20bfcf8,0x340009e8},
    {0x2125b6c,0x528705e2},{0x2125b70,0x72a392c2},{0x2125b7c,0x360005c0},{0x2125b88,0x34000248},
    {0x2178bf0,0x528705e2},{0x2178bf4,0x72a392c2},{0x2178c14,0x97fcdcc1},{0x2178c28,0x0a080002},
    {0x218327c,0x528705e2},{0x2183280,0x72a392c2},{0x21832a4,0x36000220},{0x21832ac,0x340001e8},
};
static void cheats_shrine_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    unsigned count=sizeof cheat_shrine_sites/sizeof*cheat_shrine_sites;
    int valid=1;
    for(unsigned i=0;i<count;i++){
        uint32_t word=0;
        if(cheat_shrine_sites[i].site+4<=m->text_end)memcpy(&word,m->base+cheat_shrine_sites[i].site,4);
        if(word!=cheat_shrine_sites[i].expected)valid=0;
    }
    for(unsigned i=0;i<sizeof cheat_shrine_guards/sizeof*cheat_shrine_guards;i++){
        uint32_t word=0;
        if(cheat_shrine_guards[i].site+4<=m->text_end)memcpy(&word,m->base+cheat_shrine_guards[i].site,4);
        if(word!=cheat_shrine_guards[i].expected)valid=0;
    }
    uint64_t stubs=valid?cheat_reserve_stub(m,count*32):UINT64_MAX;
    if(stubs!=UINT64_MAX){
        cheat_shrine_native_scene=(void*)(m->base+0x4cb1a0);
        cheat_shrine_native_bool=(void*)(m->base+0x4561c);
        for(unsigned i=0;i<count;i++){
            uint64_t stub=stubs+i*32;
            uint32_t code[8]={0x58000090,0xd61f0200,0xd503201f,0xd503201f,0,0,0xd503201f,0xd503201f};
            uint64_t callback=(uintptr_t)runtime_hle_wrap_named(cheat_shrine_sites[i].capsule?(void*)cheat_shrine_capsule_bool:(void*)cheat_shrine_autobuild_scene,"TOTK 1.4.3 shrine unlock");
            memcpy(code+4,&callback,8);memcpy(m->base+stub,code,sizeof code);
            uint32_t call=branch(cheat_shrine_sites[i].site,stub)|0x80000000u;
            memcpy(m->base+cheat_shrine_sites[i].site,&call,4);
        }
    }
    runtime_cheat_available_set(CHEAT_SHRINE_UNLOCK,stubs!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 shrine capsules + Autobuild=%d (8 scoped scene gates; native ownership,stock,costs retained)\n",stubs!=UINT64_MAX);
}
#endif
