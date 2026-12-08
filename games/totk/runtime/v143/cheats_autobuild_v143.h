/* Exact TOTK1.4.3 / BID277178B7DBA1B6D4. Local Autobuild missing-part Zonaite costs only.
   Two UI totals and the builder's per-part budget check read GameActorInfo.AutoBuilderReplaceConsumption.
   The final debit has its own AutoBuilder=12 reason. Keep actor creation, physical parts and space checks native. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static void cheats_autobuild_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    const uint64_t autobuildSites[]={0x81ad78,0x81ae20,0x1d40bf4,0x1d3c52c};
    /* First two are UI totals, third is the actual missing-part budget, fourth the AutoBuilder debit. */
    const uint32_t originals[]={0xb9404808,0xb9404808,0xb9404808,0x940d7c8a};
    static const struct{uint64_t site;uint32_t expected;} guards[]={
        {0x81ad2c,0x2a1f03f5},{0x81ad70,0x940b3025},{0x81ad74,0xb4fffee0},{0x81ad7c,0x0b150115},
        {0x81adc8,0x2a1f03f5},{0x81ae18,0x940b2ffb},{0x81ae1c,0xb4fffee0},{0x81ae24,0x0b150115},
        {0x81ae74,0x6b1602bf},{0x81ae78,0x1a9fd7e1},{0x81afe8,0x6b0802bf},
        {0x1d40bc8,0x3900939f},{0x1d40bcc,0xb9401f88},{0x1d40bd0,0x7100051f},
        {0x1d40bec,0x97b69886},{0x1d40bf0,0xb4000080},{0x1d40bf8,0x6b080294},{0x1d40bfc,0x540000aa},
        {0x1d3c188,0xf0007ce8},{0x1d3c18c,0x91206108}, /* Item_Ore_L: the actual Zonaite actor ID */
        {0x1d3c500,0x97b6aa41},{0x1d3c504,0xb4000160},{0x1d3c514,0xb9404802},
        {0x1d3c518,0x52800023},{0x1d3c51c,0x52800184},{0x1d3c520,0x2a1f03e5},
        {0x1d3c528,0xaa0803e0},{0x1d3c530,0xaa1303e0},
    };
    int valid=1;
    for(unsigned i=0;i<4;i++){
        uint32_t got=0;if(autobuildSites[i]+4<=m->text_end)memcpy(&got,m->base+autobuildSites[i],4);
        if(got!=originals[i])valid=0;
    }
    for(unsigned i=0;i<sizeof guards/sizeof *guards;i++){
        uint32_t got=0;if(guards[i].site+4<=m->text_end)memcpy(&got,m->base+guards[i].site,4);
        if(got!=guards[i].expected)valid=0;
    }
    uint64_t stubs=valid?cheat_reserve_stub(m,4*64):UINT64_MAX;
    if(stubs!=UINT64_MAX)for(unsigned i=0;i<4;i++){
        uint64_t stub=stubs+i*64,site=autobuildSites[i];
        uint32_t code[16];for(unsigned j=0;j<16;j++)code[j]=0xd503201f;
        code[0]=0xa9bf47f0;code[1]=0x58000170;code[2]=0x88dffe10; /* save x16/x17; acquire live flag */
        code[3]=0x34000090; /* cbz w16,original at+28; does not change NZCV */
        code[4]=0xa8c147f0;
        code[5]=i<3?0x2a1f03e8:0xd65f03c0; /* zero this cost read, or return without debiting */
        code[6]=i<3?branch(stub+24,site+4):0xd503201f;
        code[7]=0xa8c147f0;
        code[8]=i<3?originals[i]:branch(stub+32,0x209b754);
        code[9]=i<3?branch(stub+36,site+4):0xd503201f;
        uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_AUTOBUILD);memcpy(code+12,&flag,8);
        memcpy(m->base+stub,code,sizeof code);
        uint32_t jump=branch(site,stub)|(i==3?0x80000000u:0);memcpy(m->base+site,&jump,4);
    }
    runtime_cheat_available_set(CHEAT_AUTOBUILD,stubs!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 free Autobuild=%d (UI cost,zero-Zonaite budget,and isolated AutoBuilder debit)\n",stubs!=UINT64_MAX);
}
#endif
