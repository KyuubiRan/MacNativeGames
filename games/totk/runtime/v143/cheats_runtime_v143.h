/* Native feature hooks included by the stock 1.4.3 patch entry point. */
#include "cheats_patch_v143.h"
#include "camera_sensitivity_v143.h"
#if !TARGET_OS_IPHONE && defined(TOTK_GAME_V143)
static void game_editors_tick(void *player);
#define TOTK_GAME_EDITORS_TICK game_editors_tick
static void esp_tick(void *player);
#define TOTK_ESP_TICK esp_tick
static void cheat_kill_aura_tick(void *player);
#define TOTK_KILL_AURA_TICK cheat_kill_aura_tick
static void cheat_auto_break_tick(void *player);
#define TOTK_AUTO_BREAK_TICK cheat_auto_break_tick
static int pickup_remote_queue(void *receiver,const void *actor,int rangeM,uint64_t now);
#define TOTK_PICKUP_REMOTE_QUEUE pickup_remote_queue
static int pickup_assisted_request(void *receiver,const void *actor,int rangeM,uint64_t now);
#define TOTK_PICKUP_ASSISTED_REQUEST pickup_assisted_request
static int pickup_event_item(const void *actor);
static int pickup_modal_ready(uint64_t now);
#define TOTK_PICKUP_EVENT_ITEM pickup_event_item
#define TOTK_PICKUP_MODAL_READY pickup_modal_ready
#endif
#include "pickup_assist_v143.h"
#include "cheats_items_v143.h"
#include "cheats_world_v143.h"
#include "cheats_vitals_v143.h"
#include "cheats_actions_v143.h"
#include "cheats_homing_v143.h"
#include "cheats_charge_v143.h"
#include "cheats_ultrahand_v143.h"
#include "cheats_energy_v143.h"
#include "cheats_devices_v143.h"
#include "cheats_buffs_v143.h"
#include "cheats_autobuild_v143.h"
#include "cheats_stack_limit_v143.h"
#include "cheats_pickup_multiplier_v143.h"
#include "cheats_pickup_full_v143.h"
#include "cheats_movement_v143.h"
#include "cheats_critical_v143.h"
#include "cheats_shrine_v143.h"
#if !TARGET_OS_IPHONE && defined(TOTK_GAME_V143)
static int cheat_kill_aura_result(const void *result);
#define TOTK_KILL_AURA_RESULT cheat_kill_aura_result
#endif
#include "cheats_one_hit_v143.h"
#include "cheats_enemy_hp_v143.h"
#include "cheats_noclip_v143.h"
#include "cheats_gloom_v143.h"
#include "cheats_master_sword_v143.h"
#include "cheats_cooldowns_v143.h"
#include "game_editors_v143.h"
#if !TARGET_OS_IPHONE && defined(TOTK_GAME_V143)
#include "entity_esp_v143.h"
#include "cheats_kill_aura_v143.h"
#include "cheats_auto_break_v143.h"
#include "cheats_no_aggro_v143.h"
#include "pickup_modal_v143.h"
static int pickup_remote_world_ready(const void *actor) {
    float position[3];
    memcpy(position,(const uint8_t *)actor+GAME_ACTOR_POS,sizeof position);
    char scene[80]={0};
    int stable;
    int map=esp_map(scene,sizeof scene,position,&stable);
    return stable&&*scene&&(map!=ESP_INTERIOR||!strncmp(scene,"Dungeon",7)||!strncmp(scene,"LargeDungeon",12));
}
#include "pickup_remote_v143.h"
#endif

#if !TARGET_OS_IPHONE
static void cheats_v143_install_early(Module *m) {
    patch_pickup_assist(m);
    if(!getenv("TOTK_EXPORT_IOS")){
        camera_sensitivity_install(m);
        cheats_items_install(m);cheats_world_install(m);cheats_vitals_install(m);cheats_actions_install(m);cheats_homing_install(m);
        cheats_charge_install(m);cheats_ultrahand_install(m);cheats_energy_install(m);cheats_devices_install(m);
        cheats_buffs_install(m);cheats_autobuild_install(m);cheats_pickup_multiplier_install(m);
        cheats_stack_limit_install(m);cheats_pickup_full_install(m);cheats_movement_install(m);
        if (runtime_pickup_available()&&runtime_cheat_available(CHEAT_PICKUP_FULL)) pickupCapacity=pickup_full_capacity;
        cheats_critical_install(m);cheats_shrine_install(m);cheats_one_hit_install(m);cheats_noclip_install(m);
        cheats_gloom_install(m);cheats_enemy_hp_install(m);
        cheats_master_sword_recharge_install(m);cheats_dragon_cooldown_install(m);
    }
}
#endif

#if !TARGET_OS_IPHONE && defined(TOTK_GAME_V143)
static void cheats_v143_install_late(Module *m) {
    if(!getenv("TOTK_EXPORT_IOS")){
        cheats_master_sword_install(m);
        game_editors_install(m);
        install_no_aggro(m);
        esp_install(m);
        if (runtime_esp_available()&&espReadScene&&espBancSlot&&espBancType) pickup_remote_install(m);
        if (runtime_pickup_available()) {
            pickup_modal_install(m);
            cheats_kill_aura_install(m);
            cheats_auto_break_install(m);
        }
    }
}
#endif
