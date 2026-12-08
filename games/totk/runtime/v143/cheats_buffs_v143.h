/* Player food/elixir effect timer, exact TOTK1.4.3 BID277178B7DBA1B6D4.
   Freeze the actual countdown call, before the native expiry check and save-data publication.
   Do not patch the shared timer routine globally or alter new-effect application/replacement. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static void (*buffTimerUpdate)(void *);
static uintptr_t buff_ptr(const void *p,size_t offset){
    uintptr_t value;memcpy(&value,(const uint8_t *)p+offset,8);return value;
}
static void buff_timer_update(void *timer){
    void *effect=(uint8_t *)timer-0x15c;
    uintptr_t actor=buff_ptr(effect,0x18);
    uintptr_t components=actor?buff_ptr((void *)actor,0x228):0;
    float remaining;memcpy(&remaining,timer,4);
    if(runtime_cheat_enabled(CHEAT_BUFF_TIME)&&components&&
       buff_ptr((void *)components,0x160)==(uintptr_t)effect&&buff_ptr((void *)components,0x3a8)&&
       remaining>0.0f){
        /* Generic timer stores {current,previous,rate}; synchronise previous without advancing current.
           Type, strength, consumption rate and effect-replacement handlers remain native. */
        memcpy((uint8_t *)timer+4,&remaining,4);
        return;
    }
    buffTimerUpdate(timer);
}
static void cheats_buffs_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    const uint64_t buffSites[]={0x43a04c};
    static const struct{uint64_t site;uint32_t expected;} guards[]={
        {0x425520,0xf940a3e0},{0x425528,0x940052ae}, /* Actor effect component simulation update */
        {0x439ff0,0xb9415408},{0x43a008,0xbd415c00},{0x43a02c,0x91057114},
        {0x43a048,0xaa1403e0},{0x43a04c,0x97f5d9fa},{0x43a050,0xbd400280},
        {0x43a058,0x1e212000},{0x43a05c,0x54000068},{0x43a064,0xa9007ebf},
        {0x1b0910,0xbd400a62},{0x1b0914,0x1e220800},{0x1b0918,0xbd400261},
        {0x1b0920,0x1e202820},{0x1b0924,0x2d000660},
        {0x1952768,0xf9411408},{0x1952770,0xf940b100},
        {0x1b2e454,0xb901594b},{0x1b2e45c,0xb9015541},{0x1b2e460,0xbd015d40},
    };
    int valid=1;
    for(unsigned i=0;i<sizeof guards/sizeof *guards;i++){
        uint32_t got=0;if(guards[i].site+4<=m->text_end)memcpy(&got,m->base+guards[i].site,4);
        if(got!=guards[i].expected)valid=0;
    }
    buffTimerUpdate=(void *)(m->base+0x1b0834);
    int installed=valid&&cheat_hook_call(m,buffSites[0],0x97f5d9fa,(void *)buff_timer_update,NULL,0);
    runtime_cheat_available_set(CHEAT_BUFF_TIME,installed);
    fprintf(stderr,"[cheats] 1.4.3 Player buff timer freeze=%d (food/elixir countdown; replacement and NPC timers unchanged)\n",installed);
}
#endif
