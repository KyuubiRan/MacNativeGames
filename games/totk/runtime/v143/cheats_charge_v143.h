/* TOTK1.4.3 melee charge rate. Native +1cfdd40 combines the weapon's ChargeSpeedUp bonus with the Player's
   ConditionParam::ChargeSpeedRate [1,2]. Its two callers publish the fast-charge animation flag and divide
   the charged-attack scheduler's 30/90-frame thresholds by that same rate. Bow charge has a separate path.
   Keep every native calculation and return at least the game's own quick-charge rate for Player only. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static float (*cheatChargeRate)(void *);
static uintptr_t cheat_charge_ptr(const void *p,size_t offset){
    uintptr_t value;memcpy(&value,(const uint8_t *)p+offset,8);return value;
}
static float cheat_charge_rate(void *actor){
    float rate=cheatChargeRate(actor);
    uintptr_t components=actor?cheat_charge_ptr(actor,0x228):0;
    if(runtime_cheat_enabled(CHEAT_FAST_CHARGE)&&components&&cheat_charge_ptr((void *)components,0x3a8)&&
       rate>0.0f&&rate<2.0f)return 2.0f;
    return rate; /* Stronger native weapon bonuses and invalid rates retain their native behavior. */
}
static void cheats_charge_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    static const struct{uint64_t site;uint32_t expected;} guards[]={
        {0x1cfdd40,0xfc1d0fe8},{0x1cfdd50,0xf9411408},{0x1cfdd58,0xf9411913},
        {0x1cfdd60,0x97f9f1c3},{0x1cfdd70,0x540001ec},{0x1cfdda4,0x97f9024e},
        {0x1cfdda8,0x1e200908},{0x1cfddb0,0x1e204100},
        {0x1b3e6e4,0xbd40d900},{0x1b3e6ec,0xf27f783f},{0x3367c4,0x9104c356},{0x336828,0xbd00da68},
        {0x4cfbf8,0xaa1503e0},{0x4cfbfc,0x9460b851},{0x4cfc10,0x1e212000},{0x4cfc18,0x1a9fd7e2},
        {0x277d858,0xaa1503e0},{0x277d85c,0x97d60139},{0x277d860,0x52a86f48},
        {0x277d88c,0x1e281800},{0x277d8b4,0x1e281800},
    };
    int valid=1;
    for(unsigned i=0;i<sizeof guards/sizeof *guards;i++){
        uint32_t word=0;if(guards[i].site+4<=m->text_end)memcpy(&word,m->base+guards[i].site,4);
        if(word!=guards[i].expected)valid=0;
    }
    const uint64_t chargeSites[]={0x4cfbfc,0x277d85c};
    const uint32_t chargeWords[]={0x9460b851,0x97d60139};
    cheatChargeRate=(void *)(m->base+0x1cfdd40);
    int ok=valid;
    if(valid)for(unsigned i=0;i<2;i++)ok&=cheat_hook_call(m,chargeSites[i],chargeWords[i],(void *)cheat_charge_rate,NULL,0);
    runtime_cheat_available_set(CHEAT_FAST_CHARGE,ok);
    fprintf(stderr,"[cheats] 1.4.3 Player melee charge rate x2=%d (native weapon bonuses preserved; default off)\n",ok);
}
#endif
