/* ExecuteMasterSwordUpdateAnim, 1.4.3 Mac (BID 277178B7DBA1B6D4). */
#if !TARGET_OS_IPHONE && defined(TOTK_GAME_V143)
static void cheats_master_sword_install(Module *m) {
    const uint64_t masterSwordSites[] = {0x236b084};
    const uint64_t site = masterSwordSites[0];
    const uint64_t apply = 0x236b4dc;
    const uint32_t selection[] = {0xf940266a,0x927ef54a,0xb940226b,0x7100057f,0xb940014a};
    const uint32_t transition[] = {0xb900226a,0x17fffef1};
    const _Atomic int *option = runtime_cheat_switch(CHEAT_MASTER_SWORD_STATE);
    int valid = option && apply + sizeof transition <= m->text_end &&
        !memcmp(m->base + site, selection, sizeof selection) &&
        !memcmp(m->base + apply, transition, sizeof transition);
    uint64_t stub = valid ? cheat_reserve_stub(m, 128) : UINT64_MAX;
    if (stub != UINT64_MAX) {
        /* Supply the form at the native transition. Keep the sheathed transition (EquipmentState 2).
           Forms 0, 2 and 3 apply the visuals, +0/+15/+30 attack and wear protection. */
        uint32_t code[32] = {
            0xf940266a, /* ldr x10, [x19,#0x48]   original EquipmentState input */
            0x5800032b, /* ldr x11, option */
            0x88dffd6b, /* ldar w11, [x11] */
            0x340002cb, /* cbz w11, resume */
            0x927ef54c, /* and x12, x10, #-4      remove the parameter pointer's tag */
            0xb940018c, /* ldr w12, [x12] */
            0x7100099f, /* cmp w12, #2 */
            0x54000240, /* b.eq resume            the original sheath transition */
            0xf940050c, /* ldr x12, [x8,#8]       use the node's already validated actor */
            0xf940fd8c, /* ldr x12, [x12,#0x1f8] */
            0xf9410d8c, /* ldr x12, [x12,#0x218]  actor name */
            0xb40001cc, /* cbz x12, resume */
            0x5800020d, /* ldr x13, name */
            0xf940018e, /* ldr x14, [x12] */
            0xeb0d01df, /* cmp x14, x13 */
            0x54000141, /* b.ne resume */
            0x580001cd, /* ldr x13, name+8 */
            0xf940058e, /* ldr x14, [x12,#8] */
            0xeb0d01df, /* cmp x14, x13 */
            0x540000c1, /* b.ne resume */
            0x3940418c, /* ldrb w12, [x12,#16] */
            0x3500008c, /* cbnz w12, resume */
            0x7100057f, /* cmp w11, #1 */
            0x1a8b03ea, /* csel w10, wzr, w11, eq  unpowered=0, half=2, full=3 */
            branch(stub + 0x60, apply),
            branch(stub + 0x64, site + 4), /* resume */
        };
        uint64_t optionAddress = (uintptr_t)option;
        memcpy(code + 26, &optionAddress, sizeof optionAddress);
        memcpy(code + 28, "Weapon_Sword_070", 16);
        memcpy(m->base + stub, code, sizeof code);
        uint32_t jump = branch(site, stub);
        memcpy(m->base + site, &jump, sizeof jump);
    }
    runtime_cheat_available_set(CHEAT_MASTER_SWORD_STATE, stub != UINT64_MAX);
    fprintf(stderr, "[cheats] 1.4.3 Master Sword state=%d\n", stub != UINT64_MAX);
}
#endif
