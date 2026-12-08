/* Player health/stamina, exact TOTK 1.4.3 BID 277178B7DBA1B6D4 only. Included after cheats_patch_v143.h.
   Offset/restore-word reference, independently verified against the original NSO and its owning actor accesses:
   https://github.com/Arch9SK7/MyNXCheats/blob/main/The%20Legend%20Of%20Zelda%20Tears%20Of%20The%20Kingdom/0100F2C0115B6000/cheats/277178B7DBA1B6D4.txt
   All veneers are installed before text sealing; live changes read the shared effective atomic switches. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static uint32_t cheats_vitals_cbz(unsigned reg,uint64_t pc,uint64_t target,int wide){
    return (wide?0xb4000000u:0x34000000u)|(((uint32_t)((int64_t)(target-pc)>>2)&0x7ffffu)<<5)|reg;
}
static int cheats_vitals_health(Module *m){
    const uint64_t site=0x4407d0;
    const uint32_t context[]={0xf94c1a60,0xb4000080,0xf9400008,0xf9400908};
    if(site+8>m->text_end||memcmp(m->base+site-8,context,sizeof context))return 0;
    uint64_t stub=cheat_reserve_stub(m,80);if(stub==UINT64_MAX)return 0;
    uint32_t code[20];for(unsigned i=0;i<20;i++)code[i]=0xd503201f;
    code[0]=0xa9bf47f0;                  /* stp x16,x17,[sp,#-16]! */
    code[1]=0x58000230;                  /* ldr x16,effective flag pointer at +72 */
    code[2]=0x88dffe10;                  /* ldar w16,[x16] */
    code[3]=cheats_vitals_cbz(16,stub+12,stub+56,0);
    code[4]=0xf9400e70;                  /* ldr x16,[x19,#0x18]: component owner actor */
    code[5]=cheats_vitals_cbz(16,stub+20,stub+56,1);
    code[6]=0xf9411610;                  /* actor.components (+0x228) */
    code[7]=cheats_vitals_cbz(16,stub+28,stub+56,1);
    code[8]=0xf941d610;                  /* Player component (+0x3a8), never refill NPCs */
    code[9]=cheats_vitals_cbz(16,stub+36,stub+56,1);
    code[10]=0xb9401810;                 /* ldr w16,[x0,#0x18]: native HP capacity */
    code[11]=cheats_vitals_cbz(16,stub+44,stub+56,0);
    code[12]=0xb9000810;                 /* str w16,[x0,#8]: current HP; zero capacity stays untouched */
    code[14]=0xa8c147f0;                 /* restore scratch pair, NZCV/SIMD unchanged */
    code[15]=0xf9400008;                 /* exact displaced ldr x8,[x0], on and off */
    code[16]=branch(stub+64,site+4);
    uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_HEALTH);memcpy(code+18,&flag,8);
    memcpy(m->base+stub,code,sizeof code);uint32_t jump=branch(site,stub);memcpy(m->base+site,&jump,4);
    return 1;
}
static int cheats_vitals_stamina(Module *m){
    const uint64_t site=0x31d398;
    const uint32_t context[]={0xbd405660,0xbd407662,0x1f080800,0x1e202008};
    /* Both native direct callers pass their owner component's embedded state at +0x1390. Verify that layout
       before recovering the owner, rather than treating this state object's integer +0x18 as an actor pointer. */
    const uint32_t state_offset=0x52827208,state_add=0x8b080274;
    if(site+8>m->text_end||0x89f384>m->text_end||memcmp(m->base+site-8,context,sizeof context)||
       memcmp(m->base+0x318b10,&state_offset,4)||memcmp(m->base+0x318b1c,&state_add,4)||
       memcmp(m->base+0x89f37c,&state_offset,4)||memcmp(m->base+0x89f380,&state_add,4))return 0;
    uint64_t stub=cheat_reserve_stub(m,96);if(stub==UINT64_MAX)return 0;
    uint32_t code[24];for(unsigned i=0;i<24;i++)code[i]=0xd503201f;
    code[0]=0xa9bf47f0;code[1]=0x580002b0;code[2]=0x88dffe10;
    code[3]=cheats_vitals_cbz(16,stub+12,stub+64,0);
    code[4]=0xd1400670;                  /* sub x16,x19,#1,lsl #12 */
    code[5]=0xd10e4210;                  /* sub x16,x16,#0x390: owning component */
    code[6]=0xf9400e10;                  /* ldr x16,[x16,#0x18]: component owner actor */
    code[7]=cheats_vitals_cbz(16,stub+28,stub+64,1);
    code[8]=0xf9411610;code[9]=cheats_vitals_cbz(16,stub+36,stub+64,1);
    code[10]=0xf941d610;code[11]=cheats_vitals_cbz(16,stub+44,stub+64,1);
    code[12]=0xa8c147f0;
    code[13]=0x1f080800;                 /* original fmadd s0,s0,s8,s2 */
    code[14]=0x1e224800;                 /* fmax s0,s0,s2: block consumption, retain native recovery */
    code[15]=branch(stub+60,site+4);
    code[16]=0xa8c147f0;
    code[17]=0x1f080800;                 /* original fmadd s0,s0,s8,s2 when disabled/non-player */
    code[18]=branch(stub+72,site+4);
    uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_STAMINA);memcpy(code+22,&flag,8);
    memcpy(m->base+stub,code,sizeof code);uint32_t jump=branch(site,stub);memcpy(m->base+site,&jump,4);
    return 1;
}
static void cheats_vitals_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    /* Literal guarded sites also register both overwritten words in the build-time mod collision inventory. */
    static const struct {uint64_t site;uint32_t expected;int kind;} guards[]={
        {0x4407d0,0xf9400008,CHEAT_HEALTH},
        {0x31d398,0x1f080800,CHEAT_STAMINA},
    };
    int valid[2]={1,1};
    for(unsigned i=0;i<2;i++){
        uint32_t actual=0;if(guards[i].site+4<=m->text_end)memcpy(&actual,m->base+guards[i].site,4);
        if(actual!=guards[i].expected)valid[i]=0;
    }
    int health=valid[0]&&cheats_vitals_health(m),stamina=valid[1]&&cheats_vitals_stamina(m);
    runtime_cheat_available_set(CHEAT_HEALTH,health);runtime_cheat_available_set(CHEAT_STAMINA,stamina);
    fprintf(stderr,"[cheats] 1.4.3 player health=%d, player stamina=%d (instruction guards; default off)\n",health,stamina);
}
#endif
