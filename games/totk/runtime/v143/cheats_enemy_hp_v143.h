/* UIEnemyInfoScreen already tracks, positions, and updates every enemy life bar. Use its native HP getters,
   TextVisible animation, and TextBox setter with the pane restored by enemy_hp_layout.py. */
#include "../common/cheats.h"
#if !TARGET_OS_IPHONE
typedef struct {
    const uint16_t *text;
    int32_t length;
    uint32_t reserved;
    uint64_t tag_processor;
    uint16_t buffer[32];
} EnemyHpText;

_Static_assert(offsetof(EnemyHpText, tag_processor)==0x10 && sizeof(EnemyHpText)<=0x60,
               "native text descriptor and formatter veneer");

static void cheat_enemy_hp_format(int32_t current, int32_t maximum, EnemyHpText *value) {
    char ascii[sizeof value->buffer / sizeof value->buffer[0]];
    int length=snprintf(ascii,sizeof ascii,"%d / %d",current<0?0:current,maximum<0?0:maximum);
    for(int i=0;i<=length;i++)value->buffer[i]=(unsigned char)ascii[i];
    value->text=value->buffer;
    value->length=length;
    value->reserved=0;
    value->tag_processor=UINT64_MAX;
}

static int cheats_enemy_hp_layout_present(void) {
    const char *overlay=getenv("TOTK_ROMFS_PATCHES");
    if(overlay&&!strcmp(overlay,"0"))return 0;
    if(!overlay)overlay="extracted/v143/romfs-patches";
    char path[4096];
    int length=snprintf(path,sizeof path,"%s/enemy-hp-layout-v1",overlay);
    return length>0 && (size_t)length<sizeof path && access(path,R_OK)==0;
}

static void cheats_enemy_hp_install(Module *m) {
    if(!cheats_enemy_hp_layout_present())return;
    static const struct { uint64_t site; uint32_t expected; } guards[]={
        {0x7b8ba8,0x39639129}, /* native numeric-display byte */
        {0x7b8bac,0xb90017e9}, {0x7b8d50,0xb94017e9}, {0x7b8d54,0x35000149},
        {0x7b8ea0,0xb94017e9}, {0x7b8ea8,0x34000729}, {0x7b8eb0,0xd63f0100},
        {0x7b8eb4,0x9100c3e0}, /* start of native localized formatter, after the show animation */
        {0x7b8eb8,0x940facee}, {0x7b8f20,0x9411bf22}, {0x7b8f74,0x17ffff3c},
        {0x7b8c64,0x385e83a8}, {0xc28ba8,0xd100c3ff},
    };
    const char pane[]="T_CurrentLife_00";
    const uint64_t pane_name=0x2c0d887;
    for(unsigned i=0;i<sizeof guards/sizeof *guards;i++){
        uint32_t word=0;
        if(guards[i].site+4<=m->text_end)memcpy(&word,m->base+guards[i].site,4);
        if(word!=guards[i].expected)return;
    }
    if(pane_name+sizeof pane>m->file_size || memcmp(m->base+pane_name,pane,sizeof pane))return;

    uint64_t stub=cheat_reserve_stub(m,128);
    if(stub==UINT64_MAX)return;
    uint64_t writer=stub+40;
    /* Keep the native low byte and record this frame's switch in bit 8. Both existing consumers test nonzero.
       No singleton write. The original hide animation runs when the native byte and our bit are both clear. */
    uint32_t gate[]={
        0xa9bf47f0, /* stp x16,x17,[sp,#-16]! */
        0x580000f0, /* ldr x16, flag */
        0x88dffe10, /* ldar w16,[x16] */
        0x39639129, /* ldrb w9,[x9,#0x8e4] */
        0x2a102129, /* orr w9,w9,w16,lsl #8 */
        0xa8c147f0, /* ldp x16,x17,[sp],#16 */
        branch(stub+24,0x7b8bac),0xd503201f,0,0,
    };
    /* Build the descriptor on the guest stack, format through a host-stack thunk, then call the game's
       text setter back on the guest stack. Skip the replaced message formatting to its original continuation. */
    uint32_t format[]={
        0xb94017e9, /* ldr w9,[sp,#0x14] */
        0x37400069, /* tbnz w9,#8, enabled */
        0x9100c3e0, /* add x0,sp,#0x30 (original) */
        branch(writer+12,0x7b8eb8),
        0xb94013e1, /* ldr w1,[sp,#0x10] (maximum) */
        0xd10183ff, /* sub sp,sp,#0x60 */
        0x2a1703e0, /* mov w0,w23 (current) */
        0x910003e2, /* mov x2,sp */
        0x58000190, /* ldr x16, formatter */
        0xd63f0200, /* blr x16 */
        0xf9400320, /* ldr x0,[x25] (native layout) */
        adrp(1,writer+44,pane_name),
        0x91221c21, /* add x1,x1,#0x887 (pane name) */
        0x910003e2, /* mov x2,sp (descriptor) */
        0x52800023, /* mov w3,#1 */
        0xaa1f03e4, /* mov x4,xzr */
        branch(writer+64,0xc28ba8)|0x80000000u,
        0x910183ff, /* add sp,sp,#0x60 */
        branch(writer+72,0x7b8c64),0xd503201f,0,0,
    };
    uint64_t flag=(uintptr_t)runtime_cheat_switch(CHEAT_ENEMY_HP);
    uint64_t formatter=(uintptr_t)runtime_hle_wrap_named(cheat_enemy_hp_format,"Enemy HP text formatter");
    memcpy(gate+8,&flag,sizeof flag);
    memcpy(format+20,&formatter,sizeof formatter);
    memcpy(m->base+stub,gate,sizeof gate);
    memcpy(m->base+writer,format,sizeof format);
    uint32_t entry=branch(0x7b8ba8,stub),write=branch(0x7b8eb4,writer);
    memcpy(m->base+0x7b8ba8,&entry,sizeof entry);
    memcpy(m->base+0x7b8eb4,&write,sizeof write);
    runtime_cheat_available_set(CHEAT_ENEMY_HP,1);
    fprintf(stderr,"[cheats] 1.4.3 native enemy HP numbers available\n");
}
#endif
