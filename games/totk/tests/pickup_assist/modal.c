/* Verify the native popup call sites and the combined event/UI cooldown. */
#include <assert.h>
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../runtime/runtime.h"

static unsigned pickup_word(const void *base,size_t offset) {
    unsigned value;
    memcpy(&value,(const uint8_t *)base+offset,sizeof value);
    return value;
}

static uintptr_t pickup_ptr(const void *base,size_t offset) {
    uintptr_t value;
    memcpy(&value,(const uint8_t *)base+offset,sizeof value);
    return value;
}

static void put_ptr(void *base,size_t offset,const void *value) {
    memcpy((uint8_t *)base+offset,&value,sizeof value);
}

static uint64_t cheat_reserve_stub(Module *m,unsigned bytes) {
    (void)m;
    assert(bytes==32);
    return 0x2bb9c00;
}

static void cheat_write_veneer(Module *m,uint64_t stub,void *callback,const uint32_t *prefix,unsigned count) {
    (void)m;
    assert(stub==0x2bb9c00&&callback&&!prefix&&!count);
}

static uint32_t branch(uint64_t site,uint64_t to) {
    return 0x14000000u|(((to-site)>>2)&0x3ffffffu);
}

#include "../../runtime/v143/pickup_modal_v143.h"

static uint8_t popup,dialogDone=1;
static int read_popup(void *data,uint8_t *out,uint32_t hash) {
    assert(data==&popup&&hash==0x35c62e1c);
    *out=popup;
    return 1;
}

static void write_popup(void *data,int open,uint32_t hash) {
    assert(data==&popup&&hash==0x35c62e1c);
    popup=open;
}

static int dialog_complete(void *argument) {
    assert(argument==&dialogDone);
    return dialogDone;
}

int main(int argc,char **argv) {
    assert(argc==2);
    FILE *file=fopen(argv[1],"rb");
    assert(file&&!fseek(file,0,SEEK_END));
    size_t size=ftell(file);
    assert(!fseek(file,0,SEEK_SET));
    uint8_t *image=malloc(size);
    assert(image&&fread(image,1,size,file)==size);
    fclose(file);
    Module module={.base=image,.size=size,.text_end=size};
    pickup_modal_install(&module);
    assert(pickupPlacementNames&&pickupModalImage==image&&pickupSetPopupBool);
    assert(pickup_word(image,0x214f9b4)!=0x9794791c&&pickup_word(image,0x214ca70)!=0x979484ed);
    pickupSetPopupBool=write_popup;
    pickupReadBool=read_popup;
    pickupDialogComplete=dialog_complete;

    uint8_t actor[0x378]={0},placement[0x100]={0};
    put_ptr(actor,0x370,placement);
    put_ptr(actor,0x18,"Item_Fruit_H");
    put_ptr(placement,0xf8,"AssassinBanana");
    assert(pickup_event_item(actor));
    put_ptr(placement,0xf8,"Banana");
    assert(!pickup_event_item(actor));
    put_ptr(actor,0x370,(void *)(uintptr_t)0x30000);
    assert(!pickup_event_item(actor));
    put_ptr(actor,0x18,"Item_Fruit_H_ForEvent");
    assert(pickup_event_item(actor));

    uint8_t events[0xb0]={0},ui[0x30]={0};
    void *uiPtr=ui,*dataPtr=&popup,*argument=&dialogDone;
    put_ptr(ui,0x10,ui);
    put_ptr(ui,0x28,ui);
    put_ptr(image,0x3ada558,events);
    put_ptr(image,0x395dff0,&dataPtr);
    put_ptr(image,0x3960158,&uiPtr);
    put_ptr(image,0x3960020,&argument);

    assert(pickup_modal_ready(1000000000ULL));
    pickup_set_popup_bool(&popup,1,0x35c62e1c);
    assert(!pickup_modal_ready(2000000000ULL));
    assert(!pickup_modal_ready(6000000000ULL)); /* time open does not count toward the delay */
    pickup_set_popup_bool(&popup,0,0x35c62e1c);
    dialogDone=0;
    assert(!pickup_modal_ready(7000000000ULL)); /* overlapping dialogue still blocks */
    dialogDone=1;
    assert(!pickup_modal_ready(8000000000ULL));
    assert(!pickup_modal_ready(10999999999ULL));
    assert(pickup_modal_ready(11000000000ULL));

    uint32_t pendingEvent=1u<<14;
    memcpy(events+0xa8,&pendingEvent,sizeof pendingEvent);
    assert(!pickup_modal_ready(12000000000ULL));
    memset(events+0xa8,0,sizeof pendingEvent);
    assert(!pickup_modal_ready(14000000000ULL));
    assert(pickup_modal_ready(17000000000ULL));

    pickup_set_popup_bool(&popup,1,0x35c62e1c);
    pickup_set_popup_bool(&popup,0,0x35c62e1c);
    assert(!pickup_modal_ready(18000000000ULL)); /* no Player tick ran while the popup was open */
    assert(pickup_modal_ready(21000000000ULL));
    free(image);
    puts("PASS: Yiga bait exclusion, ordinary bananas, native popup guards, and three seconds after every blocking UI closes.");
}
