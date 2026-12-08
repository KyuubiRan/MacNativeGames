/* 1.4.3 world-pickup quantities. Scope belongs to the two normal world PushToPouch calls, never the shared
   inventory setter. Event grants, shops, rewards and held-material cancellation have no multiplier scope. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
static int (*pickupMultiplierPush)(void *, int, int, int);
static int (*pickupMultiplierCapacity)(void *, const void *, int, void *, int);
static int (*pickupMultiplierDelta)(void *, int, void *, uint32_t);
static int (*pickupMultiplierWrite)(void *, int, void *, uint32_t);
static int (*pickupMultiplierRead)(void *, int *, void *, uint32_t);
static void *(*pickupMultiplierInfo)(void *, const void *);
/* All eight native stack arguments occupy eight-byte slots. Explicit uint64_t arguments preserve that layout
   when calling the Switch function from Darwin, whose ordinary int stack arguments would instead be packed. */
typedef int (*PickupMultiplierBundle)(void *, const void *, const void *, uint64_t, int, int, uint64_t, int,
                                    uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
static PickupMultiplierBundle pickupMultiplierBundle;
static uintptr_t *pickupMultiplierRoot;
typedef struct { void *manager; const void *name; unsigned level; } PickupMultiplierScope;
static _Thread_local PickupMultiplierScope pickupMultiplierScope;
static uintptr_t pickup_multiplier_ptr(const void *p, size_t offset) {
    uintptr_t value; memcpy(&value, (const uint8_t *)p + offset, sizeof value); return value;
}
static int pickup_multiplier_allowed(const char *category, const char *name) {
    if (!category) return 0;
    if (!strcmp(category,"Material") || !strcmp(category,"SpecialParts") || !strcmp(category,"Arrow")) return 1;
    /* Poes are stockable KeyItems. These exact world IDs have native bundle quantities 1, 5 and 20.
       Never widen this exception to seals, Sage's Wills, heart containers or other quest items. */
    return !strcmp(category,"KeyItem") && name &&
           (!strcmp(name,"MinusRupee_00") || !strcmp(name,"MinusRupee_01") || !strcmp(name,"MinusRupee_02"));
}
static int pickup_multiplier_push(void *component, int first, int second, int third) {
    PickupMultiplierScope saved=pickupMultiplierScope;
    pickupMultiplierScope=(PickupMultiplierScope){0};
    int level=runtime_cheat_value(CHEAT_PICKUP_MULTIPLIER);
    uintptr_t actor=component?pickup_multiplier_ptr(component,0x18):0;
    uintptr_t root=pickupMultiplierRoot?*pickupMultiplierRoot:0;
    uintptr_t table=root?pickup_multiplier_ptr((void *)root,0x60):0;
    const void *name=actor?(const uint8_t *)actor+0x18:NULL;
    int active=level>0||runtime_cheat_enabled(CHEAT_PICKUP_FULL)||runtime_cheat_value(CHEAT_STACK_LIMIT)>0;
    void *row=table&&name&&active&&level>=0&&level<=5?pickupMultiplierInfo((void *)table,name):NULL;
    const char *category=row?(const char *)pickup_multiplier_ptr(row,0x80):NULL;
    if (row && pickup_multiplier_allowed(category,(const char *)pickup_multiplier_ptr(name,0)))
        pickupMultiplierScope=(PickupMultiplierScope){(void *)pickup_multiplier_ptr(component,0x38),name,(unsigned)level};
    int result=pickupMultiplierPush(component,first,second,third);
    pickupMultiplierScope=saved; /* Nested/native callbacks cannot leak a grant scope into later inventory work. */
    return result;
}
static int pickup_multiplier_quantity(int quantity) {
    PickupMultiplierScope scope=pickupMultiplierScope;
    if (quantity<=0 || scope.level>5 || !scope.manager || !scope.name) return quantity;
    int full=runtime_cheat_enabled(CHEAT_PICKUP_FULL),extended=runtime_cheat_value(CHEAT_STACK_LIMIT)>0;
    if(!scope.level&&!full&&!extended)return quantity;
    /* Native stock is S32. Wide multiplication and midpoint arithmetic also cover the INT32_MAX ceiling.
       With both new settings off, retain the original multiplier's bounded request policy. */
    if (quantity>999999&&!full&&!extended) return quantity;
    uint64_t multiplied=(uint64_t)(unsigned)quantity << scope.level;
    unsigned ceiling=(full||extended)?INT32_MAX:999999;
    int wanted=multiplied>ceiling?(int)ceiling:(int)multiplied;
    /* Native capacity checks include existing stock, stackability, free category slots and per-item rules.
       Find the largest admitted quantity. Do not turn a nearly-full stack into a failed pickup or exceed its cap. */
    if (pickupMultiplierCapacity(scope.manager,scope.name,wanted,NULL,1)&1) return wanted;
    int low=0,high=wanted;
    while (low<high) {
        int middle=low+(int)(((int64_t)high-low+1)/2);
        if (pickupMultiplierCapacity(scope.manager,scope.name,middle,NULL,1)&1) low=middle;
        else high=middle-1;
    }
    /* Only the native count-ceiling failure permits a zero credit. Other failures (category slots, unknown
       records, progression, etc.) retain the old forwarding behavior. Acquisition effects and actor removal
       still run in the original world pickup; never debit/refill a stock snapshot to discard an excess item. */
    if(!low&&(full||extended)){
        int reason=-1;
        if(!(pickupMultiplierCapacity(scope.manager,scope.name,1,&reason,1)&1)&&reason==1)return 0;
    }
    return low>0?low:quantity;
}
static int pickup_multiplier_delta(void *data,int quantity,void *entry,uint32_t field,int nativeCap) {
    int credit=pickup_multiplier_quantity(quantity);
    if(credit>0&&field==0x22344481u){
        int stock=0;
        if((pickupMultiplierRead(data,&stock,entry,field)&1)&&stock>=0){
            int cap=INT32_MAX;
            if(runtime_cheat_value(CHEAT_STACK_LIMIT)>0){cap=cheat_stack_limit_for(nativeCap);if(stock>cap)cap=stock;}
            /* Actor-event grants can reach this same world-credit instruction without a multiplier scope.
               They receive no multiplier, but must still respect an enabled ceiling and never wrap S32. */
            int64_t total=(int64_t)stock+credit;
            if(total>cap)credit=cap-stock;
        }
    }
    return pickupMultiplierDelta(data,credit,entry,field);
}
static int pickup_multiplier_write(void *data,int quantity,void *entry,uint32_t field) {
    return pickupMultiplierWrite(data,pickup_multiplier_quantity(quantity),entry,field);
}
static int pickup_multiplier_bundle(void *manager,const void *name,const void *metadata,uint64_t category,
                                    int quantity,int flags,uint64_t reason,const uint64_t *nativeStack) {
    /* 209dcfc is the world actor's BundleActor/BundleActorNum delegation, with original w7=0. Forward every
       original stack field unchanged (equipment metadata, optional output pointer and final notification flag). */
    /* The source actor's BundleActorNum has already been applied to quantity. Capacity must query the resolved
       unit name passed here, otherwise the native capacity function would apply the bundle conversion twice. */
    PickupMultiplierScope saved=pickupMultiplierScope;
    if (pickupMultiplierScope.manager&&pickupMultiplierScope.name) pickupMultiplierScope.name=name;
    int multiplied=pickup_multiplier_quantity(quantity);
    pickupMultiplierScope=saved;
    /* The generic add API requires a positive request. Its native stack write is separately saturated, so
       a full bundle keeps its positive acquisition request while crediting zero units to the existing row. */
    if(!multiplied&&quantity>0)multiplied=quantity;
    return pickupMultiplierBundle(manager,name,metadata,category,multiplied,flags,reason,0,
           nativeStack[0],nativeStack[1],nativeStack[2],nativeStack[3],nativeStack[4],nativeStack[5],nativeStack[6],nativeStack[7]);
}
static void cheats_pickup_multiplier_install(Module *m) {
    runtime_cheat_available_set(CHEAT_PICKUP_MULTIPLIER,0);
    static const struct { uint64_t site; uint32_t word; } guards[]={
        /* Normal actor pickup and PouchContent's normal automatic pickup; the event-only 25602c0 is untouched. */
        {0x42b7fc,0x2a1f03e1},{0x42b800,0x52800022},{0x42b804,0x2a1f03e3},{0x42b808,0x945eb137},
        {0x1bd84cc,0x12000281},{0x1bd84d4,0x2a1f03e2},{0x1bd84d8,0x2a1f03e3},{0x1bd84dc,0x97fffe02},
        {0x25602b4,0x52800021},{0x25602c0,0x97d9de89},
        /* Push's two calls enter the world-actor acquisition function, not the event/name-based add API. */
        {0x1bd7df0,0x9413140b},{0x1bd7ea4,0x941313de},
        {0x209ce98,0xb9406414},{0x209cea0,0xf9400ee8},
        {0x63307c,0xa9be7bfd},{0x209cf24,0x9000c64b},
        {0x20ae90c,0x9783c432},{0x19fb50,0xb86e5908},{0x19fb58,0xb9000028}, /* saved S32 count getter */
        /* Material, capsule, arrow and Poe existing/new-slot credits; untouched native UI bookkeeping follows. */
        {0x209e708,0x942803fc},{0x209e11c,0x9783472c},
        {0x209e818,0x942803b8},{0x209e230,0x978346e7},
        {0x209e630,0x94280432},{0x209edb4,0x97834406},
        {0x209f068,0x942801a4},{0x209eadc,0x978344bc},
        {0x209e108,0x52889023},{0x209e10c,0x72a44683},{0x209e118,0x52800021},
        {0x209e21c,0x52889023},{0x209e220,0x72a44683},{0x209e22c,0x52800021},
        {0x209e6ec,0x52889023},{0x209e6f0,0x72a44683},{0x209e6fc,0x52800021},
        {0x209e7fc,0x52889023},{0x209e800,0x72a44683},{0x209e80c,0x52800021},
        {0x209f04c,0x52889023},{0x209f050,0x72a44683},{0x209f05c,0x52800021},
        {0x209dc70,0xb9410aa4},{0x209dce0,0x2a1f03e7},{0x209dcfc,0x97ffea6d},
        /* Capacity query's amount-1 accounting and native 999/999999 ceilings. */
        {0x20ae2ac,0x2a0203f5},{0x20ae918,0x510006a8},{0x20ae930,0x52807cea},
        {0x20ae938,0x528847c9},{0x20ae93c,0x72a001e9},{0x20ae940,0x32000129},
        {0x20ae944,0x1a8a1129},{0x20ae948,0x6b09011f},{0x20ae94c,0x5400182a},
        /* Redirected acquisition reads eight native eight-byte stack argument slots. */
        {0x20991b0,0xf9404ba4},{0x20991d4,0xf94033a1},{0x20991d8,0x394263b7},
    };
    if (getenv("TOTK_EXPORT_IOS") || m->size<=0x395f908) return;
    for (unsigned i=0;i<sizeof guards/sizeof *guards;i++) {
        uint32_t word=0;
        if (guards[i].site+4<=m->text_end) memcpy(&word,m->base+guards[i].site,4);
        if (word!=guards[i].word) {
            fprintf(stderr,"[cheats] pickup multiplier unavailable: 1.4.3 guard +0x%llx\n",(unsigned long long)guards[i].site);
            return;
        }
    }
    pickupMultiplierPush=(void *)(m->base+0x1bd7ce4);
    pickupMultiplierCapacity=(void *)(m->base+0x20ae25c);
    pickupMultiplierDelta=(void *)(m->base+0x2a9f6f8);
    pickupMultiplierWrite=(void *)(m->base+0x16fdcc);
    pickupMultiplierRead=(void *)(m->base+0x19f9d4);
    pickupMultiplierInfo=(void *)(m->base+0x63307c);
    pickupMultiplierBundle=(void *)(m->base+0x20986b0);
    pickupMultiplierRoot=(uintptr_t *)pickup_multiplier_ptr(m->base,0x395f900);
    static const uint64_t deltaSites[]={0x209e708,0x209e818,0x209e630,0x209f068};
    static const uint32_t deltaWords[]={0x942803fc,0x942803b8,0x94280432,0x942801a4};
    static const uint64_t writeSites[]={0x209e11c,0x209e230,0x209edb4,0x209eadc};
    static const uint32_t writeWords[]={0x9783472c,0x978346e7,0x97834406,0x978344bc};
    static const uint64_t pushSites[]={0x42b808,0x1bd84dc};
    static const uint64_t bundleSites[]={0x209dcfc};
    int ok=cheat_hook_call(m,pushSites[0],0x945eb137,(void *)pickup_multiplier_push,NULL,0);
    ok &= cheat_hook_call(m,pushSites[1],0x97fffe02,(void *)pickup_multiplier_push,NULL,0);
    for (unsigned i=0;i<4;i++) {
        const uint32_t lowCap[]={0x52807ce4}; /* mov w4,#999 */
        const uint32_t highCap[]={0x528847e4,0x72a001e4}; /* mov/movk w4,#999999 */
        ok &= cheat_hook_call(m,deltaSites[i],deltaWords[i],(void *)pickup_multiplier_delta,
                              i==3?highCap:lowCap,i==3?2:1);
        ok &= cheat_hook_call(m,writeSites[i],writeWords[i],(void *)pickup_multiplier_write,NULL,0);
    }
    const uint32_t stackPrefix[]={0x910003e7}; /* mov x7,sp; original w7 was zero */
    ok &= cheat_hook_call(m,bundleSites[0],0x97ffea6d,(void *)pickup_multiplier_bundle,stackPrefix,1);
    runtime_cheat_available_set(CHEAT_PICKUP_MULTIPLIER,ok);
    fprintf(stderr,"[cheats] pickup multiplier 1.4.3: %s (world material/arrow/capsule/Poe credits; native capacity; default off)\n",
            ok?"installed":"unavailable");
}
#endif
