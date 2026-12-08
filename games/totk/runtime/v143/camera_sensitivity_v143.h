/* TOTK1.4.3 / BID277178B7DBA1B6D4: scale only native camera option/gyro coefficients.
   C9C is the original camera option sensitivity, not a Npad stick. Gyro consumers below follow the named
   LatGyroScale/LngGyroScale getters for the three native camera families. Input, movement, menu wheels and IMU
   gravity/bias fusion are untouched. The1.0x path skips FP arithmetic, preserving every original float bit.
   Included after cheats_patch_v143.h for the shared executable stub arena; these are input settings, not cheats. */
#if !TARGET_OS_IPHONE
typedef struct{uint64_t site;uint32_t expected;unsigned source,dest;} CameraSensitivitySite;
static const CameraSensitivitySite camera_sensitivity_sites[]={
    {0x18ebb4,0xbd4c9e60,RUNTIME_TURN_STICK,0},
    {0x191b84,0xbd4c9c08,RUNTIME_TURN_STICK,8},
    {0x1bd3528,0xbd4c9c00,RUNTIME_TURN_STICK,0},
    {0x23beae8,0xbd400000,RUNTIME_TURN_GYRO,0},
    {0x23bed4c,0xbd400000,RUNTIME_TURN_GYRO,0},
    {0x23c0ad8,0xbd400000,RUNTIME_TURN_GYRO,0},
    {0x23c0c4c,0xbd400000,RUNTIME_TURN_GYRO,0},
    {0x23d3128,0xbd400000,RUNTIME_TURN_GYRO,0},
    {0x23d32b8,0xbd400000,RUNTIME_TURN_GYRO,0},
};
static const struct{uint64_t site;uint32_t expected;} camera_sensitivity_guards[]={
    {0x18ebac,0xbd40bf00},{0x18ebb0,0x1e200969},{0x18ebb8,0xf9401697},{0x18ebbc,0xbd001be0},
    {0x191b70,0xd10103ff},{0x191b80,0x910083fd},{0x191b88,0xf9400808},
    {0x191c14,0xbd418500},{0x191c18,0x1e200900},{0x1bd352c,0xd65f03c0},
    {0x23beae4,0x97d357af},{0x23beaec,0x1e200920},{0x23beaf0,0xbd415661},{0x23beaf4,0x1e202820},
    {0x23bed48,0x97d3572b},{0x23bed50,0x1e200940},{0x23bed54,0xbd415a61},{0x23bed58,0x1e202820},
    {0x23c0ad4,0x97d35457},{0x23c0adc,0x1e200900},{0x23c0ae0,0xbd41b261},{0x23c0afc,0x1e23180e},
    {0x23c0c48,0x97d3540f},{0x23c0c50,0xbd400fe1},{0x23c0c54,0x1e200820},{0x23c0c5c,0x1e202820},
    {0x23d3124,0x97d352d0},{0x23d312c,0x1e200901},{0x23d3130,0xbd400a80},{0x23d3134,0x1e210800},
    {0x23d3154,0x1e23180f},{0x23d32b4,0x97d35281},{0x23d32bc,0xbd4003e1},{0x23d32c0,0x1e200820},
};
static int camera_sensitivity_word_matches(Module *m,uint64_t site,uint32_t expected){
    if(site+4>m->text_end)return 0;
    uint32_t word;memcpy(&word,m->base+site,4);return word==expected;
}
static void camera_sensitivity_install(Module *m){
    runtime_turn_sensitivity_available_set(0);
    if(getenv("TOTK_EXPORT_IOS"))return;
    for(unsigned i=0;i<sizeof camera_sensitivity_sites/sizeof*camera_sensitivity_sites;i++)
        if(!camera_sensitivity_word_matches(m,camera_sensitivity_sites[i].site,camera_sensitivity_sites[i].expected))return;
    for(unsigned i=0;i<sizeof camera_sensitivity_guards/sizeof*camera_sensitivity_guards;i++)
        if(!camera_sensitivity_word_matches(m,camera_sensitivity_guards[i].site,camera_sensitivity_guards[i].expected))return;
    const _Atomic uint32_t *words[RUNTIME_TURN_COUNT];
    for(unsigned i=0;i<RUNTIME_TURN_COUNT;i++){words[i]=runtime_turn_sensitivity_word((int)i);if(!words[i])return;}
    uint64_t arena=cheat_reserve_stub(m,sizeof camera_sensitivity_sites/sizeof*camera_sensitivity_sites*80);
    if(arena==UINT64_MAX)return;
    for(unsigned i=0;i<sizeof camera_sensitivity_sites/sizeof*camera_sensitivity_sites;i++){
        const CameraSensitivitySite *s=camera_sensitivity_sites+i;uint64_t stub=arena+i*80;
        /* Two aligned saves preserve x16/x17, all128 bits of q31, SP and NZCV. No native BL or shared data changes. */
        uint32_t code[20]={0xa9bf47f0,0x3c9f0fff,s->expected,0x580001b0,0x88dffe10,0x52a7f011,0x4a110211,0x34000071,
            0x1e27021f,0x1e3f0800u|(s->dest<<5)|s->dest,0x3cc107ff,0xa8c147f0,
            branch(stub+48,s->site+4),0xd503201f,0xd503201f,0xd503201f,0,0,0xd503201f,0xd503201f};
        uintptr_t pointer=(uintptr_t)words[s->source];memcpy(code+16,&pointer,8);
        memcpy(m->base+stub,code,sizeof code);uint32_t jump=branch(s->site,stub);memcpy(m->base+s->site,&jump,4);
    }
    runtime_turn_sensitivity_available_set(1);
    fprintf(stderr,"[totk-input] 1.4.3 native camera sensitivity: independent stick/gyro0.5x..5.0x\n");
}
#endif
