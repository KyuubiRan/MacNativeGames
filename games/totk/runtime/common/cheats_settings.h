/* Included in gamepad.m after the shared settings helpers. Each native hook marks its support before boot. */
#include "cheats.h"
static _Atomic int cheatAvailable[CHEAT_COUNT],cheatEffective[CHEAT_COUNT];
static _Atomic int cheatRequested[CHEAT_COUNT]={
    [CHEAT_NOCLIP_SPEED]=10,[CHEAT_KILL_AURA_RANGE]=KILL_AURA_DEFAULT_RANGE,
    [CHEAT_KILL_AURA_DAMAGE]=KILL_AURA_DEFAULT_DAMAGE,[CHEAT_KILL_AURA_INTERVAL]=KILL_AURA_DEFAULT_INTERVAL,
    [CHEAT_KILL_AURA_ENEMIES]=1,[CHEAT_AUTO_BREAK_RANGE]=AUTO_BREAK_DEFAULT_RANGE,
    [CHEAT_AUTO_BREAK_INTERVAL]=AUTO_BREAK_DEFAULT_INTERVAL,[CHEAT_AUTO_BREAK_MINERALS]=1,
    [CHEAT_AUTO_BREAK_TREES]=1,[CHEAT_AUTO_BREAK_WALLS]=1
};
static pthread_once_t cheatSettingsOnce=PTHREAD_ONCE_INIT;
static const char *const cheatFiles[CHEAT_COUNT]={"cheat-durability.txt","cheat-food.txt","cheat-arrows.txt",
    "cheat-items.txt","cheat-stealth.txt","cheat-temperature.txt","cheat-health.txt","cheat-stamina.txt",
    "cheat-ultrahand.txt","cheat-fast-bow.txt","cheat-energy.txt","cheat-device-lifetime.txt","cheat-buff-time.txt","cheat-autobuild-free.txt",
    "cheat-pickup-multiplier.txt","cheat-move-speed.txt","cheat-slip-proof.txt","cheat-swim-speed.txt","cheat-fast-charge.txt",
    "cheat-critical.txt","cheat-shrine-unlock.txt","cheat-noclip.txt","cheat-noclip-speed.txt",NULL,
    "cheat-one-hit.txt","cheat-fire-immunity.txt","cheat-freeze-immunity.txt","cheat-electric-immunity.txt","cheat-gloom-immunity.txt",
    "cheat-pickup-full.txt","cheat-stack-limit.txt","cheat-arrow-homing.txt","cheat-fall-immunity.txt","cheat-enemy-hp.txt",
    "cheat-master-sword-state.txt","cheat-kill-aura.txt","cheat-kill-aura-range.txt",
    "cheat-kill-aura-damage.txt","cheat-kill-aura-interval.txt","cheat-kill-aura-enemies.txt","cheat-kill-aura-animals.txt",
    "cheat-kill-aura-aggro.txt","cheat-auto-break.txt","cheat-auto-break-range.txt","cheat-auto-break-interval.txt",
    "cheat-auto-break-minerals.txt","cheat-auto-break-trees.txt","cheat-auto-break-walls.txt","cheat-auto-break-containers.txt",
    "cheat-no-aggro.txt","cheat-waterfall.txt",
    "cheat-buff-heat-resist.txt","cheat-buff-flame-guard.txt","cheat-buff-cold-resist.txt","cheat-buff-shock-resist.txt",
    "cheat-buff-attack.txt","cheat-buff-cold-attack.txt","cheat-buff-heat-attack.txt","cheat-buff-storm-attack.txt",
    "cheat-buff-quietness.txt","cheat-buff-defense.txt","cheat-buff-gloom-resist.txt","cheat-buff-slip-resist.txt","cheat-buff-glow.txt",
    "cheat-dragon-cooldown.txt","cheat-master-sword-recharge.txt"};
static int cheat_valid(int i){return i>=0&&i<CHEAT_COUNT&&cheatFiles[i]!=NULL;}
static int cheat_min_value(int i){
    return i==CHEAT_NOCLIP_SPEED||i==CHEAT_KILL_AURA_RANGE||i==CHEAT_KILL_AURA_DAMAGE||i==CHEAT_KILL_AURA_INTERVAL||
        i==CHEAT_AUTO_BREAK_RANGE||i==CHEAT_AUTO_BREAK_INTERVAL;
}
static int cheat_max_value(int i){
    if(i==CHEAT_NOCLIP_SPEED)return 50;
    if(i==CHEAT_KILL_AURA_RANGE)return KILL_AURA_MAX_RANGE;
    if(i==CHEAT_KILL_AURA_DAMAGE)return KILL_AURA_MAX_DAMAGE;
    if(i==CHEAT_KILL_AURA_INTERVAL)return KILL_AURA_MAX_INTERVAL;
    if(i==CHEAT_AUTO_BREAK_RANGE)return AUTO_BREAK_MAX_RANGE;
    if(i==CHEAT_AUTO_BREAK_INTERVAL)return AUTO_BREAK_MAX_INTERVAL;
    if(i==CHEAT_PICKUP_MULTIPLIER)return 5;
    int buffMax=cheat_buff_max_level(i);
    if(buffMax)return buffMax;
    if(i==CHEAT_STACK_LIMIT||i==CHEAT_MASTER_SWORD_STATE)return 3;
    return 1;
}
static void cheat_settings_load(void){
    for(int i=0;i<CHEAT_COUNT;i++){
        if(!cheatFiles[i]){atomic_store(&cheatAvailable[i],0);atomic_store(&cheatRequested[i],0);atomic_store(&cheatEffective[i],0);continue;}
        char word[32],extra;int v;
        if(runtime_setting_word(cheatFiles[i],word,sizeof word)&&sscanf(word,"%d %c",&v,&extra)==1&&v>=cheat_min_value(i)&&v<=cheat_max_value(i))
            atomic_store(&cheatRequested[i],v);
        atomic_store(&cheatEffective[i],atomic_load(&cheatAvailable[i])?atomic_load(&cheatRequested[i]):0);
    }
}
int runtime_cheat_available(int i){return cheat_valid(i)?atomic_load(&cheatAvailable[i]):0;}
void runtime_cheat_available_set(int i,int available){
    if(!cheat_valid(i))return;
    pthread_once(&cheatSettingsOnce,cheat_settings_load);
    atomic_store(&cheatAvailable[i],!!available);
    atomic_store(&cheatEffective[i],available?atomic_load(&cheatRequested[i]):0);
}
int runtime_cheat_value(int i){
    pthread_once(&cheatSettingsOnce,cheat_settings_load);
    return cheat_valid(i)?atomic_load(&cheatEffective[i]):0;
}
int runtime_cheat_enabled(int i){return runtime_cheat_value(i)>0;}
void runtime_cheat_set(int i,int value){
    if(!cheat_valid(i))return;
    pthread_once(&cheatSettingsOnce,cheat_settings_load);
    value=value<cheat_min_value(i)?cheat_min_value(i):value>cheat_max_value(i)?cheat_max_value(i):value;
    atomic_store(&cheatRequested[i],value);
    atomic_store(&cheatEffective[i],atomic_load(&cheatAvailable[i])?value:0);
    char word[16];snprintf(word,sizeof word,"%d",value);runtime_setting_save(cheatFiles[i],word,"cheat");
}
const _Atomic int *runtime_cheat_switch(int i){
    pthread_once(&cheatSettingsOnce,cheat_settings_load);
    return cheat_valid(i)?&cheatEffective[i]:NULL;
}
