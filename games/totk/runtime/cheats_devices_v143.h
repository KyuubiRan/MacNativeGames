/* Zonai device use-time damage, TOTK1.4.3 BID277178B7DBA1B6D4.
   The published one-site duration code provided an initial site, checked against this exact original NSO:
   https://github.com/Arch9SK7/MyNXCheats/blob/main/The%20Legend%20Of%20Zelda%20Tears%20Of%20The%20Kingdom/0100F2C0115B6000/cheats/277178B7DBA1B6D4.txt
   Native SpecialParts damage calculator: suppress its use-time multiplier and the wing deferred-use catch-up.
   Keep ordinary hit/punch damage, owner deletion, distance unload, energy consumption, and existing life unchanged. */
#include "cheats.h"
#if !TARGET_OS_IPHONE
static void cheats_devices_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    static const struct{uint64_t site;uint32_t expected,replacement;} sites[]={
        {0x1ccc718,0x1e201c42,0x1e2703e2}, /* fcsel s2,s2,s0,ne -> fmov s2,wzr (use-time multiplier only) */
        {0x1ccc83c,0x1e220000,0x1e2703e0}, /* scvtf s0,w0 -> fmov s0,wzr (wing deferred use-time damage) */
    };
    static const struct{uint64_t site;uint32_t expected;} guards[]={
        /* This calculator resolves SpecialPartsParam by its native type, then reads its consumption speed. */
        {0x1ccc0c8,0xf9400416},{0x1ccc0cc,0xaa0003f5},
        {0x1ccc3c4,0xf00078e8},{0x1ccc3c8,0x9115a108},
        {0x1ccc3e8,0xf00078e8},{0x1ccc3ec,0x9115a108},
        {0x1ccc2f0,0xbd407740},{0x1ccc2f4,0x5e21d800},
        {0x1ccc544,0x97ee5536},{0x1ccc550,0x97f11a75},
        {0x1ccc708,0x1e2d1002},{0x1ccc70c,0x7100033f},{0x1ccc710,0x1e200821},{0x1ccc714,0x1e2e1000},
        {0x1ccc71c,0xbd400fe0},{0x1ccc720,0x1e210800},{0x1ccc724,0xbd4016a1},{0x1ccc728,0x1f020400},
        {0x1ccc72c,0x1e380008},{0x1ccc730,0xbd0016a0},{0x1ccc738,0x0b080128},
        /* Catch-up only adds rounded missed use time into the same fractional use-damage accumulator. */
        {0x1ccc834,0x940000d0},{0x1ccc838,0x340000a0},
        {0x1ccc840,0xbd4016a1},{0x1ccc844,0x1e202820},{0x1ccc848,0xbd0016a0},
    };
    int valid=1;
    for(unsigned i=0;i<sizeof sites/sizeof *sites;i++){
        uint32_t got=0;if(sites[i].site+4<=m->text_end)memcpy(&got,m->base+sites[i].site,4);
        if(got!=sites[i].expected)valid=0;
    }
    for(unsigned i=0;i<sizeof guards/sizeof *guards;i++){
        uint32_t got=0;if(guards[i].site+4<=m->text_end)memcpy(&got,m->base+guards[i].site,4);
        if(got!=guards[i].expected)valid=0;
    }
    uint64_t stubs=valid?cheat_reserve_stub(m,2*64):UINT64_MAX;
    if(stubs!=UINT64_MAX)for(unsigned i=0;i<2;i++){
        uint64_t stub=stubs+i*64,site=sites[i].site;
        uint32_t code[16];for(unsigned j=0;j<16;j++)code[j]=0xd503201f;
        code[0]=0xa9bf47f0; /* stp x16,x17,[sp,#-16]! */
        code[1]=0x58000170; /* ldr x16,flag literal at+48 */
        code[2]=0x88dffe10; /* ldar w16,[x16] */
        code[3]=0x34000090; /* cbz w16,original at+28 */
        code[4]=0xa8c147f0;code[5]=sites[i].replacement;code[6]=branch(stub+24,site+4);
        code[7]=0xa8c147f0;code[8]=sites[i].expected;code[9]=branch(stub+36,site+4);
        uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_DEVICE_LIFETIME);memcpy(code+12,&flag,8);
        memcpy(m->base+stub,code,sizeof code);uint32_t jump=branch(site,stub);memcpy(m->base+site,&jump,4);
    }
    runtime_cheat_available_set(CHEAT_DEVICE_LIFETIME,stubs!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 Zonai device use-time unlimited=%d (normal/deferred use-time only; damage/unload unchanged)\n",stubs!=UINT64_MAX);
}
#endif
