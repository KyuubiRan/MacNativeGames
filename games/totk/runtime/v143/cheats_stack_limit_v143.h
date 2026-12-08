/* TOTK1.4.3 / BID277178B7DBA1B6D4. Quantity storage is signed32, not a larger UI number.
   Original GameDataList.Product.140.byml Data.Struct members Hash22344481 point to
   Data.IntArray hashes53b27d94,2a952a60,60fac288,de2d8500,60d16ab0 (SaveFileIndex0).
   Native count read19fb50..58 and save queue write1700bc..c0 transfer four bytes.
   Thus the largest persistable nonnegative count is INT32_MAX. Rupee c995bbb8 is separate.
   Include BEFORE pickup_multiplier; install AFTER it, because that installer verifies
   the original capacity block before this feature replaces it. All slot, equipment,
   quest, stackability and spending admission remains native. No global setter hooks. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static int cheat_stack_limit_for(int nativeCap){
    int level=runtime_cheat_value(CHEAT_STACK_LIMIT);
    int selected=level==1?9999:level==2?99999:level==3?INT32_MAX:0;
    return nativeCap>selected?nativeCap:selected;
}
static int cheat_stack_integer(const void *p,unsigned at){int v;memcpy(&v,(const uint8_t*)p+at,4);return v;}
static void (*cheat_stack_write_native)(void *,int,void *,uint32_t);
static void cheat_stack_new(void *data,int clipped,void *entry,uint32_t field,const void *frame,int nativeCap){
    int quantity=clipped;
    if(field==0x22344481u&&nativeCap>0){
        int requested=cheat_stack_integer(frame,0x9c),cap=cheat_stack_limit_for(nativeCap);
        if(requested>=0)quantity=requested<cap?requested:cap;
    }
    cheat_stack_write_native(data,quantity,entry,field);
}
static void cheat_stack_existing(void *data,int clipped,void *entry,uint32_t field,const void *frame,int nativeCap){
    int quantity=clipped;
    if(field==0x22344481u&&nativeCap>0){
        int stock=cheat_stack_integer(frame,0x108),requested=cheat_stack_integer(frame,0x9c);
        int cap=cheat_stack_limit_for(nativeCap);if(stock>cap)cap=stock;
        int64_t sum=(int64_t)stock+requested;
        /* Preserve stock above a newly lowered/native ceiling. Ordinary negative deltas still debit;
           signed underflow saturates at the storage bound rather than becoming a free positive grant. */
        quantity=sum>cap?cap:sum<INT32_MIN?INT32_MIN:(int)sum;
    }
    cheat_stack_write_native(data,quantity,entry,field);
}
static const struct{uint64_t site;uint32_t expected;unsigned kind;} cheat_stack_sites[]={
    {0x20ae914,0xb94013e9,0}, /* capacity: signed64 stock + (quantity-1), then selected/native maximum */
    {0x20995b8,0x1b1b7d04,1}, /* bundle count multiplication before recursive generic Add */
    {0x209a318,0x978356ad,2}, /* new generic stock: original request rather than already-clippedw1 */
    {0x209a42c,0x97835668,3}, /* existing generic stock: original S32 and requested delta */
    {0x20aeb78,0x1b157d02,4}, /* capacity bundle multiplication before its recursive query */
};
static const struct{uint64_t site;uint32_t expected;} cheat_stack_guards[]={
    {0x20ae2ac,0x2a0203f5},{0x20ae90c,0x9783c432},{0x20ae910,0x36000200},
    {0x20ae918,0x510006a8},{0x20ae91c,0x7200013f},{0x20ae920,0xb94017e9},{0x20ae924,0xb9400bea},
    {0x20ae928,0x1a9f1108},{0x20ae92c,0x7100015f},{0x20ae930,0x52807cea},{0x20ae934,0x0b080128},
    {0x20ae938,0x528847c9},{0x20ae93c,0x72a001e9},{0x20ae940,0x32000129},{0x20ae944,0x1a8a1129},
    {0x20ae948,0x6b09011f},{0x20ae94c,0x5400182a},{0x20aec50,0x2a1f03e0},{0x20aec58,0x52800028},
    {0x20986d4,0xb9009fe4},{0x20995b4,0x38296a9f},{0x20995bc,0x39456269},{0x2099608,0x97fffc2a},
    {0x20aeb60,0xb94023e8},{0x20aeb68,0x5a9f1108},{0x20aeb7c,0x12000284},{0x20aeb90,0x97fffdb3},
    {0x209a2d8,0xb94047e8},{0x209a2dc,0x34000208},{0x209a2e8,0x528847e8},{0x209a2ec,0x72a001e8},
    {0x209a2fc,0xb9409fe9},{0x209a300,0x52889023},{0x209a304,0x72a44683},{0x209a310,0x6b08013f},{0x209a314,0x1a88b121},
    {0x209a3d0,0x528847e8},{0x209a3d4,0x72a001e8},{0x209a3dc,0x2a0803f4},
    {0x209a404,0x9799d987},{0x209a408,0x36000140},{0x209a40c,0xb9410be8},{0x209a418,0xb9409fe9},
    {0x209a420,0x0b090108},{0x209a424,0x6b14011f},{0x209a428,0x1a94b101},
    {0x209a564,0x52807cf4},{0x209a5b0,0x1a941114},{0x209a688,0x52807ceb},
    {0x209a6a8,0x2a0b03e8},{0x209a6ac,0x17ffff14},
    {0x19fb50,0xb86e5908},{0x19fb58,0xb9000028}, /* native S32 quantity read */
    {0x16ffdc,0x7100055f},{0x1700bc,0x2900a58a},{0x1700c0,0xb9000181}, /* native IntArray save queue */
};
static void cheats_stack_limit_install(Module *m){
    if(getenv("TOTK_EXPORT_IOS"))return;
    int valid=1;
    for(unsigned i=0;i<sizeof cheat_stack_sites/sizeof*cheat_stack_sites;i++){
        uint32_t word=0;if(cheat_stack_sites[i].site+4<=m->text_end)memcpy(&word,m->base+cheat_stack_sites[i].site,4);
        if(word!=cheat_stack_sites[i].expected)valid=0;
    }
    for(unsigned i=0;i<sizeof cheat_stack_guards/sizeof*cheat_stack_guards;i++){
        uint32_t word=0;if(cheat_stack_guards[i].site+4<=m->text_end)memcpy(&word,m->base+cheat_stack_guards[i].site,4);
        if(word!=cheat_stack_guards[i].expected)valid=0;
    }
    uint64_t stub=valid?cheat_reserve_stub(m,320):UINT64_MAX;
    if(stub!=UINT64_MAX){
        cheat_stack_write_native=(void*)(m->base+0x16fdcc);
        /* Entire original20ae914..948 calculation, widened before the addition. W21=request,
           sp10=amount flag, sp14=existing S32, sp8=original high-ceiling selector.
           Native capacity still rejects with its original reason1 branch20ae94c. */
        uint32_t capacity[32]={
            0xa9bf47f0,0xb94023e9,0x93407ea8,0xd1000508,0x7200013f,0xb98027e9,0xb9401bea,0x9a9f1108,
            0x7100015f,0x52807cea,0x8b080128,0x528847e9,0x72a001e9,0x1a8a1129,0x58000190,0x88dffe10,
            0x71000e1f,0x540000a8,0x10000151,0xb8705a30,0x6b10013f,0x1a90c129,0xeb09011f,0xa8c147f0,
            0,0xd503201f,0,0,0,9999,99999,INT32_MAX,
        };
        capacity[24]=branch(stub+96,0x20ae94c);uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_STACK_LIMIT);memcpy(capacity+26,&flag,8);
        memcpy(m->base+stub,capacity,sizeof capacity);
        for(unsigned i=0;i<2;i++){
            unsigned result=i?2:4,request=i?21:27;uint64_t multiplyStub=stub+128+i*64;
            uint32_t multiply[16]={0xa9bf47f0,0xd53b4210,0,0x12b00011,0,0,0x52b00011,0x93407e31,
                                   0,0,0xd51b4210,0xa8c147f0,0,0xd503201f,0xd503201f,0xd503201f};
            multiply[2]=0x9b207c00u|(request<<16)|(8u<<5)|result;
            multiply[4]=multiply[8]=0xeb11001fu|(result<<5);
            multiply[5]=0x9a91d000u|(result<<5)|result;multiply[9]=0x9a91a000u|(result<<5)|result;
            multiply[12]=branch(multiplyStub+48,i?0x20aeb7c:0x20995bc);memcpy(m->base+multiplyStub,multiply,sizeof multiply);
        }
        for(unsigned i=0;i<2;i++){
            uint64_t callStub=stub+256+i*32;
            uint32_t call[8]={0x910003e4,i?0x2a1403e5:0x2a0803e5,0x58000090,0xd61f0200,0xd503201f,0xd503201f,0,0};
            uint64_t callback=(uintptr_t)runtime_hle_wrap_named(i?(void*)cheat_stack_existing:(void*)cheat_stack_new,"TOTK1.4.3 stack ceiling");
            memcpy(call+6,&callback,8);memcpy(m->base+callStub,call,sizeof call);
        }
        static const unsigned offsets[]={0,128,256,288,192};
        for(unsigned i=0;i<5;i++){
            uint64_t dest=stub+offsets[i];
            uint32_t jump=branch(cheat_stack_sites[i].site,dest)|((i==2||i==3)?0x80000000u:0);memcpy(m->base+cheat_stack_sites[i].site,&jump,4);
        }
    }
    runtime_cheat_available_set(CHEAT_STACK_LIMIT,stub!=UINT64_MAX);
    fprintf(stderr,"[cheats] 1.4.3 stack ceiling=%d (9999/99999/INT32_MAX; native higher limits and saved over-cap stock retained)\n",stub!=UINT64_MAX);
}
#endif
