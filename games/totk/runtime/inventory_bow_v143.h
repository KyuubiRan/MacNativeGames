#pragma once

static int inventory_bow_three_shot_supported;

static void inventory_bow_install(Module *m) {
    const uint64_t bowSites[]={0xd4b8c8,0x1b2cea0};
    const uint64_t modifierCheck=bowSites[0],angleCall=bowSites[1];
    const uint64_t setShotCount=0xd4bba4,nativeShotAngle=0x1b07ef4;
    const uint32_t modifierContext[]={0xb944fa88,0x7100251f,0x540016a0};
    const uint32_t shotCountContext[]={0xb9065288,0x39595288,0x32000108,0x39195288,0x17ffff4c};
    const uint32_t angleContext[]={0xaa1303e0,0x97ff6c15,0xbd465261};
    if(angleCall+8>m->text_end||
       memcmp(m->base+modifierCheck-4,modifierContext,sizeof modifierContext)||
       memcmp(m->base+setShotCount,shotCountContext,sizeof shotCountContext)||
       memcmp(m->base+angleCall-4,angleContext,sizeof angleContext))return;

    uint64_t stub=cheat_reserve_stub(m,64);
    if(stub==UINT64_MAX)return;
    uint64_t angleStub=stub+32;
    /* ThreeWayZoom is saved as modifier 8. Its three arrows use the same BowComponent fields as FiveWay. */
    const uint32_t modifierCode[]={
        0x7100211f,0x54000061,              /* cmp w8, #8; b.ne original comparison */
        0x52800068,branch(stub+12,setShotCount), /* mov w8, #3; b shared multishot setup */
        modifierContext[1],branch(stub+20,modifierCheck+4),
    };
    /* Use the native triple bows' spread. Some single-shot bows have a much wider unused ShotAngle. */
    const uint32_t angleCode[]={
        0xb944f808,0x7100211f,0x54000040,   /* ldr w8, [x0, #0x4f8]; cmp w8, #8; b.eq +8 */
        branch(angleStub+12,nativeShotAngle),
        0x1e211000,0xd65f03c0,              /* fmov s0, #3.0; ret */
    };
    memcpy(m->base+stub,modifierCode,sizeof modifierCode);
    memcpy(m->base+angleStub,angleCode,sizeof angleCode);
    uint32_t jump=branch(modifierCheck,stub),call=branch(angleCall,angleStub)|0x80000000u;
    memcpy(m->base+modifierCheck,&jump,sizeof jump);
    memcpy(m->base+angleCall,&call,sizeof call);
    inventory_bow_three_shot_supported=1;
}
