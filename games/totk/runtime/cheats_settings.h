/* Included in gamepad.m after the shared settings helpers. Each native hook marks its support before boot. */
#include "cheats.h"
static _Atomic int cheatAvailable[CHEAT_COUNT], cheatRequested[CHEAT_COUNT], cheatEffective[CHEAT_COUNT];
static pthread_once_t cheatSettingsOnce=PTHREAD_ONCE_INIT;
static const char *const cheatFiles[CHEAT_COUNT]={"cheat-durability.txt","cheat-food.txt","cheat-arrows.txt",
    "cheat-items.txt","cheat-stealth.txt","cheat-temperature.txt","cheat-health.txt","cheat-stamina.txt",
    "cheat-ultrahand.txt","cheat-fast-bow.txt","cheat-energy.txt","cheat-device-lifetime.txt","cheat-buff-time.txt","cheat-autobuild-free.txt"};
static void cheat_settings_load(void){
    for(int i=0;i<CHEAT_COUNT;i++){
        char word[32],extra;int v;
        if(runtime_setting_word(cheatFiles[i],word,sizeof word)&&sscanf(word,"%d %c",&v,&extra)==1&&(v==0||v==1))
            atomic_store(&cheatRequested[i],v);
        atomic_store(&cheatEffective[i],atomic_load(&cheatAvailable[i])&&atomic_load(&cheatRequested[i]));
    }
}
int runtime_cheat_available(int i){return i>=0&&i<CHEAT_COUNT?atomic_load(&cheatAvailable[i]):0;}
void runtime_cheat_available_set(int i,int available){
    if(i<0||i>=CHEAT_COUNT)return;
    pthread_once(&cheatSettingsOnce,cheat_settings_load);
    atomic_store(&cheatAvailable[i],!!available);
    atomic_store(&cheatEffective[i],!!available&&atomic_load(&cheatRequested[i]));
}
int runtime_cheat_enabled(int i){
    pthread_once(&cheatSettingsOnce,cheat_settings_load);
    return i>=0&&i<CHEAT_COUNT?atomic_load(&cheatEffective[i]):0;
}
void runtime_cheat_set(int i,int on){
    if(i<0||i>=CHEAT_COUNT)return;
    pthread_once(&cheatSettingsOnce,cheat_settings_load);
    atomic_store(&cheatRequested[i],!!on);
    atomic_store(&cheatEffective[i],!!on&&atomic_load(&cheatAvailable[i]));
    runtime_setting_save(cheatFiles[i],on?"1":"0","cheat");
}
const _Atomic int *runtime_cheat_switch(int i){
    pthread_once(&cheatSettingsOnce,cheat_settings_load);
    return i>=0&&i<CHEAT_COUNT?&cheatEffective[i]:NULL;
}
