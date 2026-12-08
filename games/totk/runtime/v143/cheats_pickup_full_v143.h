/* TOTK1.4.3 world pickup only. The shared capacity query reports reason1 at20aec50 exclusively after its
   stock-count comparison. Override that result at world-item callers only, never at shops/events/quests or
   the shared query itself. Existing world credit wrappers discard only the overflow quantity; native effects,
   bookkeeping and actor removal still execute. No stock is written by this admission callback. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static int pickup_full_capacity(void *manager,const void *name,int quantity,void *error,int flags){
    if(!runtime_cheat_enabled(CHEAT_PICKUP_FULL)||quantity<=0)
        return pickupMultiplierCapacity(manager,name,quantity,error,flags);
    int reason=-1;
    int result=pickupMultiplierCapacity(manager,name,quantity,&reason,flags);
    if(!(result&1)&&reason==1){
        uintptr_t root=pickupMultiplierRoot?*pickupMultiplierRoot:0;
        uintptr_t table=root?pickup_multiplier_ptr((void *)root,0x60):0;
        void *row=table&&name?pickupMultiplierInfo((void *)table,name):NULL;
        const char *category=row?(const char *)pickup_multiplier_ptr(row,0x80):NULL;
        const char *id=name?(const char *)pickup_multiplier_ptr(name,0):NULL;
        if(pickup_multiplier_allowed(category,id)){result=1;reason=-1;}
    }
    if(error)memcpy(error,&reason,sizeof reason);
    return result;
}
static void cheats_pickup_full_install(Module *m){
    runtime_cheat_available_set(CHEAT_PICKUP_FULL,0);
    if(getenv("TOTK_EXPORT_IOS")||!runtime_cheat_available(CHEAT_PICKUP_MULTIPLIER)||
       !runtime_cheat_available(CHEAT_STACK_LIMIT))return;
    static const struct{uint64_t site;uint32_t expected;unsigned world;} sites[]={
        {0x427eb8,0x947218e9,1}, /* Player's ordinary pickup acceptance */
        {0x1b27708,0x94161ad5,1}, /* native CanGetPouch item-interaction check */
        {0x1bd7d38,0x94135949,1}, /* world PushToPouch admission */
        {0x1bd81e8,0x9413581d,1},{0x1bd83b8,0x941357a9,1}, /* normal PouchContent acquisition states */
        {0x1bda178,0x94135039,1}, /* normal in-range item's availability state */
    };
    static const struct{uint64_t site;uint32_t expected;} guards[]={
        {0x427ea4,0x52800022},{0x427eac,0xf9401d00},{0x427eb4,0x91006101},{0x427ebc,0x360003a0},
        {0x1b276f8,0xaa1403e1},{0x1b276fc,0x52800022},{0x1b27710,0x1a9f07e8},
        {0x1bd7d20,0xf9400e68},{0x1bd7d28,0x52800022},{0x1bd7d2c,0xf9401e60},{0x1bd7d3c,0x36000cc0},
        {0x1bd81c0,0xf9401e60},{0x1bd81cc,0xb9406662},{0x1bd81e4,0x91006101},{0x1bd81ec,0x36000080},
        {0x1bd83ac,0x52800022},{0x1bd83b4,0x91006101},{0x1bd83bc,0x36000c60},
        {0x1bda174,0x91006101},{0x1bda17c,0x2a0003f4},
        {0x20aec50,0x2a1f03e0},{0x20aec54,0xb4fffa13},{0x20aec58,0x52800028},{0x20aec5c,0x17ffff40},
    };
    unsigned count=sizeof sites/sizeof *sites;int valid=1;
    for(unsigned i=0;i<count;i++){
        uint32_t word=0;if(sites[i].site+4<=m->text_end)memcpy(&word,m->base+sites[i].site,4);
        if(word!=sites[i].expected)valid=0;
    }
    for(unsigned i=0;i<sizeof guards/sizeof *guards;i++){
        uint32_t word=0;if(guards[i].site+4<=m->text_end)memcpy(&word,m->base+guards[i].site,4);
        if(word!=guards[i].expected)valid=0;
    }
    uint64_t stubs=valid?cheat_reserve_stub(m,count*32):UINT64_MAX;
    if(stubs!=UINT64_MAX)for(unsigned i=0;i<count;i++){
        uint64_t stub=stubs+i*32;
        uint32_t code[8]={0x58000090,0xd61f0200,0xd503201f,0xd503201f,0,0,0xd503201f,0xd503201f};
        uint64_t callback=(uintptr_t)runtime_hle_wrap_named((void *)pickup_full_capacity,"Full world stack pickup");
        memcpy(code+4,&callback,8);memcpy(m->base+stub,code,sizeof code);
        uint32_t call=branch(sites[i].site,stub)|0x80000000u;memcpy(m->base+sites[i].site,&call,4);
    }
    runtime_cheat_available_set(CHEAT_PICKUP_FULL,stubs!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 full world stacks pickup=%d (world count-ceiling failure only; saturated zero credit)\n",stubs!=UINT64_MAX);
}
#endif
