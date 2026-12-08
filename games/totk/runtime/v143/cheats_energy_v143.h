/* Player Zonai energy gauge, exact TOTK1.4.3 BID277178B7DBA1B6D4, after cheats_patch_v143.h.
   Original battery-cheat store sites / restore words were checked against the original NSO:
   https://github.com/Arch9SK7/MyNXCheats/blob/main/The%20Legend%20Of%20Zelda%20Tears%20Of%20The%20Kingdom/0100F2C0115B6000/cheats/277178B7DBA1B6D4.txt
   Instead of forcing capacity at those stores, intercept their preceding arithmetic: max(native result,current).
   Charging and native capacity clamping remain intact. No item/inventory consumption or NPC stats are changed. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static void cheats_energy_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    static const struct{uint64_t site;uint32_t expected,replacement;} guards[]={
        {0x782518,0x1e202828,0x1e214908}, /* fadd s8,s1,s0; enabled adds fmax s8,s8,s1 */
        {0x782560,0x1f080408,0x1e214908}, /* fmadd s8,s0,s8,s1; original FCMP then sees preserved energy */
    };
    static const struct{uint64_t site;uint32_t expected;} context[]={
        {0x782514,0xbd404661}, {0x78251c,0xbd004668},
        {0x78255c,0xbd404661}, {0x782564,0x1e202108},
        {0x782568,0xbd004668}, {0x78256c,0x54ffe8a5},
        /* Both direct callers belong to EnergyGaugeMgr::update and pass its embedded state at this+0x18. */
        {0x781590,0x91006274}, {0x7815e8,0x940002dc},
        {0x7817b0,0x91006274}, {0x7817f4,0x94000259},
        /* The native class destructor reassigns this exact vtable; its name getter returns EnergyGaugeMgr. */
        {0x1fa5434,0xb000b988}, {0x1fa5438,0x913d6108}, {0x1fa543c,0xf9000008},
        {0x1fa5480,0xb0006480}, {0x1fa5484,0x910ebc00},
    };
    int valid=1;
    for(unsigned i=0;i<sizeof guards/sizeof guards[0];i++){
        uint32_t word=0;if(guards[i].site+4<=m->text_end)memcpy(&word,m->base+guards[i].site,4);
        if(word!=guards[i].expected)valid=0;
    }
    for(unsigned i=0;i<sizeof context/sizeof context[0];i++){
        uint32_t word=0;if(context[i].site+4<=m->text_end)memcpy(&word,m->base+context[i].site,4);
        if(word!=context[i].expected)valid=0;
    }
    uint64_t stubs=valid?cheat_reserve_stub(m,2*96):UINT64_MAX;
    if(stubs!=UINT64_MAX)for(unsigned i=0;i<2;i++){
        uint64_t stub=stubs+i*96,site=guards[i].site;
        uint32_t code[24];for(unsigned j=0;j<24;j++)code[j]=0xd503201f;
        code[0]=0xa9bf47f0;code[1]=0x58000230;code[2]=0x88dffe10; /* save x16/x17; LDAR effective flag */
        code[3]=0x34000170;             /* cbz w16,original at+56 */
        code[4]=0xf85e8270;             /* ldur x16,[x19,#-0x18]: embedded state's owning manager vtable */
        code[5]=0x580001f1;             /* ldr x17,exact EnergyGaugeMgr vtable literal at+80 */
        code[6]=0xca110210;             /* eor x16,x16,x17, leave NZCV unchanged */
        code[7]=0xb50000f0;             /* cbnz x16,original at+56: other gauge classes remain native */
        code[8]=0xa8c147f0;code[9]=guards[i].expected;code[10]=guards[i].replacement;code[11]=branch(stub+44,site+4);
        code[14]=0xa8c147f0;code[15]=guards[i].expected;code[16]=branch(stub+64,site+4);
        uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_ENERGY);memcpy(code+18,&flag,8);
        uint64_t vtable=(uintptr_t)(m->base+0x36d6f58);memcpy(code+20,&vtable,8);
        memcpy(m->base+stub,code,sizeof code);uint32_t jump=branch(site,stub);memcpy(m->base+site,&jump,4);
    }
    runtime_cheat_available_set(CHEAT_ENERGY,stubs!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 Zonai energy no consumption=%d (native charging preserved; default off)\n",stubs!=UINT64_MAX);
}
#endif
