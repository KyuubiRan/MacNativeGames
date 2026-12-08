/* Exact TOTK 1.4.3 / BID 277178B7DBA1B6D4, included after cheats_patch_v143.h.
   Bow charge multiplier site and original instruction independently checked against the original NSO:
   https://github.com/Arch9SK7/MyNXCheats/blob/main/The%20Legend%20Of%20Zelda%20Tears%20Of%20The%20Kingdom/0100F2C0115B6000/cheats/277178B7DBA1B6D4.txt */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static uint32_t cheats_actions_cbz(unsigned reg,uint64_t pc,uint64_t to,int wide){
    return (wide?0xb4000000u:0x34000000u)|(((uint32_t)((int64_t)(to-pc)>>2)&0x7ffffu)<<5)|reg;
}
static void cheats_actions_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    static const struct {uint64_t site;uint32_t expected,replacement;} guards[]={
        {0x23bbe00,0x1e204100,0x1e209000}, /* fmov s0,s8 -> fmov s0,#2.5 */
    };
    const uint64_t site=guards[0].site;
    const uint32_t context[]={0xf9400288,0x1e204100,0xb94d7401,0xaa1403e0};
    int valid=site+12<=m->text_end&&!memcmp(m->base+site-4,context,sizeof context);
    uint64_t stub=valid?cheat_reserve_stub(m,96):UINT64_MAX;
    if(stub!=UINT64_MAX){
        uint32_t code[24];for(unsigned i=0;i<24;i++)code[i]=0xd503201f;
        code[0]=0xa9bf47f0;code[1]=0x580002b0;code[2]=0x88dffe10;
        code[3]=cheats_actions_cbz(16,stub+12,stub+64,0);
        /* x19 is the native action's actor (6bc918 returns it; ba8ed0 reads its component table).
           The following native call194f72c returns actor.components.Player into x0. Still explicitly scope
           the override to the Player actor so other actors retain their native charge parameter. */
        code[4]=0xaa1303f0;               /* mov x16,x19 */
        code[5]=cheats_actions_cbz(16,stub+20,stub+64,1);
        code[6]=0xf9411610;code[7]=cheats_actions_cbz(16,stub+28,stub+64,1);
        code[8]=0xf941d610;code[9]=cheats_actions_cbz(16,stub+36,stub+64,1);
        code[10]=0xa8c147f0;code[11]=guards[0].replacement;code[12]=branch(stub+48,site+4);
        code[16]=0xa8c147f0;code[17]=guards[0].expected;code[18]=branch(stub+72,site+4);
        uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_FAST_BOW);memcpy(code+22,&flag,8);
        memcpy(m->base+stub,code,sizeof code);uint32_t jump=branch(site,stub);memcpy(m->base+site,&jump,4);
    }
    runtime_cheat_available_set(CHEAT_FAST_BOW,stub!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 player bow charge x2.5=%d (instruction guards; default off)\n",stub!=UINT64_MAX);
}
#endif
