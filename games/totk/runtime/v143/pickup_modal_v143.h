/* Narrow guards for the blocking UI state used by the original item/event flow. */
static const uint8_t *pickupModalImage;
static _Atomic uint64_t pickupModalUntil;
static _Atomic int pickupGetWindow;
static int (*pickupReadBool)(void *,uint8_t *,uint32_t);
static int (*pickupDialogComplete)(void *);
static void (*pickupSetPopupBool)(void *,int,uint32_t);
static int pickupPlacementNames,pickupModalTrace;

static int pickup_read_memory(uintptr_t address,void *out,size_t size) {
    if (address<0x100000000ULL||address>UINTPTR_MAX-size) return 0;
    mach_vm_size_t copied=0;
    return mach_vm_read_overwrite(mach_task_self(),address,size,(uintptr_t)out,&copied)==KERN_SUCCESS&&copied==size;
}

static int pickup_event_item(const void *actor) {
    const char *name=(const void *)pickup_ptr(actor,0x18);
    if (!name) return 1;
    if (strstr(name,"_ForEvent")) return 1;
    if (strcmp(name,"Item_Fruit_H")) return 0;
    if (!pickupPlacementNames) return 1;
    /* Yiga's bait shares the real banana actor. Its native map instance name distinguishes
       the trap at every placement without excluding bananas on trees or player drops. */
    uintptr_t placement=pickup_ptr(actor,0x370),instanceName=0;
    char label[sizeof "AssassinBanana"];
    return placement<=UINTPTR_MAX-0x100&&pickup_read_memory(placement+0xf8,&instanceName,sizeof instanceName)&&
        pickup_read_memory(instanceName,label,sizeof label)&&!memcmp(label,"AssassinBanana",sizeof label);
}

static int pickup_modal_active(void) {
    if (atomic_load(&pickupGetWindow)) return 1;
    if (!pickupModalImage) return 0;
    const void *events=(const void *)pickup_ptr(pickupModalImage,0x3ada558);
    if (events&&(pickup_ptr(events,0x58)||(pickup_word(events,0xa8)&(1u<<14)))) return 1;
    uintptr_t dataSlot=pickup_ptr(pickupModalImage,0x395dff0);
    void *data=dataSlot?(void *)pickup_ptr((const void *)dataSlot,0):NULL;
    uint8_t open=0;
    if (data&&pickupReadBool&&(pickupReadBool(data,&open,0x35c62e1c)&1)&&open) return 1;

    uintptr_t uiSlot=pickup_ptr(pickupModalImage,0x3960158);
    const void *ui=uiSlot?(const void *)pickup_ptr((const void *)uiSlot,0):NULL;
    uintptr_t argumentSlot=pickup_ptr(pickupModalImage,0x3960020);
    void *argument=argumentSlot?(void *)pickup_ptr((const void *)argumentSlot,0):NULL;
    return pickupDialogComplete&&argument&&ui&&pickup_ptr(ui,0x10)&&pickup_ptr(ui,0x28)&&
        !(pickupDialogComplete(argument)&1);
}

static int pickup_modal_ready(uint64_t now) {
    if (pickup_modal_active()) {
        if (atomic_exchange(&pickupModalUntil,UINT64_MAX)!=UINT64_MAX&&pickupModalTrace)
            fprintf(stderr,"[pickup] waiting for blocking game UI\n");
        return 0;
    }
    uint64_t until=atomic_load(&pickupModalUntil);
    if (until==UINT64_MAX) {
        const uint64_t deadline=now+3000000000ULL;
        if (atomic_compare_exchange_strong(&pickupModalUntil,&until,deadline)) {
            if (pickupModalTrace) fprintf(stderr,"[pickup] blocking game UI closed; resuming in 3 s\n");
            return 0;
        }
    }
    return now>=until&&!atomic_load(&pickupGetWindow);
}

static void pickup_set_popup_bool(void *data,int open,uint32_t hash) {
    if (open) {
        atomic_store(&pickupGetWindow,1);
        if (atomic_exchange(&pickupModalUntil,UINT64_MAX)!=UINT64_MAX&&pickupModalTrace)
            fprintf(stderr,"[pickup] waiting for blocking item popup\n");
    }
    pickupSetPopupBool(data,open,hash);
    if (!open) atomic_store(&pickupGetWindow,0);
}

static void pickup_modal_install(Module *m) {
    if (m->size<=0x3ada560) return;
    pickupPlacementNames=pickup_word(m->base,0x2af54d4)==0xf941b808&&pickup_word(m->base,0x2af54dc)==0xf9407d08;
    if (pickup_word(m->base,0x2686e20)!=0x9000a2a8||pickup_word(m->base,0x2686e24)!=0x91156108||
        pickup_word(m->base,0x2686e2c)!=0xf9402d09) return;
    pickupModalImage=m->base;
    pickupModalTrace=getenv("TOTK_PICKUP_TRACE")!=NULL;
    if (pickup_word(m->base,0x20aff2c)==0x72a6b8c2&&pickup_word(m->base,0x20aff3c)==0x977e55b8&&
        pickup_word(m->base,0x4561c)==0x340007a2) pickupReadBool=(void *)(m->base+0x4561c);
    if (pickup_word(m->base,0x2481b50)==0x97a147b7&&pickup_word(m->base,0xcd3a48)==0xf940ae94&&
        pickup_word(m->base,0xcd3a54)==0xf94016a0) pickupDialogComplete=(void *)(m->base+0xcd3a2c);
    if (pickup_word(m->base,0x66de24)==0xd10103ff&&pickup_word(m->base,0x214f9ac)==0x52800021&&
        pickup_word(m->base,0x214ca6c)==0x2a1f03e1&&pickup_word(m->base,0x214f9b4)==0x9794791c&&
        pickup_word(m->base,0x214ca70)==0x979484ed) {
        uint64_t stub=cheat_reserve_stub(m,32);
        if (stub==UINT64_MAX) return;
        pickupSetPopupBool=(void *)(m->base+0x66de24);
        cheat_write_veneer(m,stub,(void *)pickup_set_popup_bool,NULL,0);
        uint32_t open=branch(0x214f9b4,stub)|0x80000000u,close=branch(0x214ca70,stub)|0x80000000u;
        memcpy(m->base+0x214f9b4,&open,sizeof open);
        memcpy(m->base+0x214ca70,&close,sizeof close);
    }
}
