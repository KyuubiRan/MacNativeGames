#pragma once
#include <stdint.h>
#include <stdatomic.h>
enum { CHEAT_DURABILITY, CHEAT_FOOD, CHEAT_ARROWS, CHEAT_ITEMS, CHEAT_STEALTH, CHEAT_TEMPERATURE, CHEAT_HEALTH, CHEAT_STAMINA, CHEAT_ULTRAHAND, CHEAT_FAST_BOW, CHEAT_ENERGY, CHEAT_DEVICE_LIFETIME, CHEAT_BUFF_TIME, CHEAT_AUTOBUILD,
       CHEAT_PICKUP_MULTIPLIER=14, CHEAT_MOVE_SPEED=15, CHEAT_SLIP_PROOF=16, CHEAT_SWIM_SPEED=17, CHEAT_FAST_CHARGE=18,
       CHEAT_CRITICAL=19, CHEAT_SHRINE_UNLOCK=20, CHEAT_NOCLIP=21, CHEAT_NOCLIP_SPEED=22, CHEAT_UNUSED_23=23,
       CHEAT_ONE_HIT=24, CHEAT_FIRE_IMMUNITY=25, CHEAT_FREEZE_IMMUNITY=26, CHEAT_ELECTRIC_IMMUNITY=27, CHEAT_GLOOM_IMMUNITY=28,
       CHEAT_PICKUP_FULL=29, CHEAT_STACK_LIMIT=30, CHEAT_ARROW_HOMING=31, CHEAT_FALL_IMMUNITY=32,
       CHEAT_ENEMY_HP=33, CHEAT_MASTER_SWORD_STATE=34, CHEAT_COUNT=35 };
int runtime_cheat_available(int index);
void runtime_cheat_available_set(int index, int available);
int runtime_cheat_enabled(int index);
int runtime_cheat_value(int index); /* multiplier 0..5, move/swim/stack/sword state 0..3, noclip speed 1..50 (default 10), switches 0..1 */
void runtime_cheat_set(int index, int value);
const _Atomic int *runtime_cheat_switch(int index);
