/* Exercise the custom-radius selection and native send wrapper without starting the game. */
#include <assert.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../runtime/runtime.h"
#include "../../runtime/common/pickup_assist.h"

static uint64_t clockNs = 1000000000, resumeNs;
static int enabled = 1, gameInput = 1, range = 100, acceptRequest = 1;
static int worldReady=1,modalReady=1;
static int traversing, traversals, requests, sends, pins, unpins, borrowActor;
static const uint8_t *sentClient;
static const char *fullItem;
static const uint8_t *actors[5];
static uintptr_t *pickupInventoryRoot;

uint64_t runtime_now_ns(void) { return clockNs; }
uint64_t runtime_pickup_auto_resume_time(void) { return resumeNs; }
int runtime_gamepad_game_input(void) { return gameInput; }
int runtime_pickup_setting(int index) { return index == PICKUP_AUTO_ENABLED ? enabled : range; }

static void set_pointer(void *base, size_t offset, const void *value) {
    memcpy((uint8_t *)base + offset, &value, sizeof value);
}
static void set_word(void *base, size_t offset, uint32_t value) {
    memcpy((uint8_t *)base + offset, &value, sizeof value);
}
static uintptr_t pickup_ptr(const void *base, size_t offset) {
    uintptr_t value;
    memcpy(&value, (const uint8_t *)base + offset, sizeof value);
    return value;
}
static unsigned pickup_word(const void *base, size_t offset) {
    unsigned value;
    memcpy(&value, (const uint8_t *)base + offset, sizeof value);
    return value;
}
static unsigned pickup_half(const void *base, size_t offset) {
    uint16_t value;
    memcpy(&value, (const uint8_t *)base + offset, sizeof value);
    return value;
}
static int pickup_target_allowed(void *actor) { return pickup_word(actor, 0x200) == 1; }
static int pickup_name_has_room(const char *name) {
    assert(!traversing&&name);
    return !fullItem||strcmp(name,fullItem);
}
static int pickup_remote_world_ready(const void *actor) { return actor&&worldReady; }
static int pickup_modal_ready(uint64_t now) { return now&&modalReady; }
static int pickup_within_range(const void *actor, const void *target, int rangeM) {
    if (rangeM==PICKUP_AUTO_RANGE_NATIVE) return 1;
    float origin, position;
    memcpy(&origin, (const uint8_t *)actor + 0x2b4, sizeof origin);
    memcpy(&position, (const uint8_t *)target + 0x2b4, sizeof position);
    float difference = position - origin;
    const float metres = (float)rangeM;
    return difference * difference <= metres * metres;
}
static void pickupRequest(void *receiver, unsigned action, void *source) {
    assert(!traversing && !source && action == 9);
    requests++;
    if (!acceptRequest) return;
    set_word(receiver, 0x108, action);
    ((uint8_t *)receiver)[0x194] |= 0x80;
}
static int fixture_lock(void *context) { return context != NULL; }
static void fixture_unlock(void *context) { (void)context; }
static int (*liveActorTryLock)(void *) = fixture_lock;
static void (*liveActorUnlock)(void *) = fixture_unlock;
static int live_actor_visit(int (*visit)(const uint8_t *, void *), void *context) {
    traversals++;
    traversing = 1;
    for (unsigned index = 0; index < sizeof actors / sizeof *actors; index++) {
        if (actors[index] && !visit(actors[index], context)) break;
    }
    traversing = 0;
    return 1;
}
static int cheat_hook_call(Module *m, uint64_t site, uint32_t word, void *callback,
                           const uint32_t *prefix, unsigned count) {
    assert(site == 0x429358 && word == 0x945bf85c && callback && !prefix && !count);
    return pickup_word(m->base, site) == word;
}

#include "../../runtime/v143/pickup_state_v143.h"
#include "../../runtime/v143/pickup_remote_v143.h"

static void fixture_pin(PickupRemoteActor *scope, const void *actor) {
    assert(traversing && !scope->actor);
    *scope = (PickupRemoteActor){actor, !borrowActor};
    pins++;
}
static void fixture_unpin(PickupRemoteActor *scope) {
    assert(!traversing && scope->actor && scope->ownsReference==!borrowActor);
    *scope = (PickupRemoteActor){0};
    unpins++;
}
static void fixture_send(void *receiver, const uint8_t *const *slot) {
    assert(receiver && !traversing);
    sentClient = slot ? *slot : NULL;
    sends++;
}

typedef struct {
    uint8_t actor[0x5b0], parts[0x3e0], sender[0xb8], client[0x88];
} Item;

static void item_init(Item *item, float metres, unsigned action, int allowed) {
    set_pointer(item->actor, 0x1a8, item);
    set_word(item->actor, 0x10, 1);
    set_word(item->actor, 0x24, 2);
    set_word(item->actor, 0x200, (unsigned)allowed);
    set_word(item->actor, 0x5a8, 0x10);
    set_pointer(item->actor, 0x228, item->parts);
    memcpy(item->actor + 0x2b4, &metres, sizeof metres);
    set_pointer(item->parts, 0x130, item->sender);
    set_pointer(item->parts, 0x3d8, item->actor);
    set_pointer(item->sender, 0x18, item->actor);
    set_word(item->sender, 0x98, 1);
    set_pointer(item->sender, 0xa0, item->client);
    set_pointer(item->client, 8, item->actor);
    set_word(item->client, 0x20, 1);
    set_word(item->client, 0x34, action);
}

static void finish_native(uint8_t *receiver, const uint8_t *const *slot) {
    pickup_remote_send(receiver, slot);
    receiver[0x194] &= ~0x80;
    set_word(receiver, 0x108, 0x40);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    FILE *file = fopen(argv[1], "rb");
    assert(file && !fseek(file, 0, SEEK_END));
    size_t size = ftell(file);
    rewind(file);
    uint8_t *image = malloc(size);
    assert(image && fread(image, 1, size, file) == size);
    fclose(file);
    Module module = {.base = image, .text_end = size, .size = size};
    pickup_remote_install(&module);
    assert(pickupRemoteInstalled);
    set_word(image, 0x1b27590, 0);
    pickupRemoteInstalled = 0;
    pickup_remote_install(&module);
    assert(!pickupRemoteInstalled);
    free(image);
    pickupRemoteInstalled = 1;
    pickupRemotePin = fixture_pin;
    pickupRemoteUnpin = fixture_unpin;
    pickupRemoteSend = fixture_send;

    Item player = {0}, far = {0}, closest = {0}, excluded = {0}, equipment = {0}, outside = {0};
    item_init(&player, 0, 0, 0);
    uint8_t actions[0x200]={0},action[0x50]={0};
    set_pointer(player.parts,0x158,actions);
    set_pointer(actions,0x1f0,action);
    set_word(action,0x28,0x12);
    item_init(&far, 90, 9, 1);
    item_init(&closest, 75, 9, 1);
    item_init(&excluded, 3, 9, 0);
    item_init(&equipment, 2, 8, 1);
    item_init(&outside, 100.1f, 9, 1);
    set_pointer(far.actor,0x18,"FarItem");
    set_pointer(closest.actor,0x18,"CloseItem");
    actors[0] = far.actor;
    actors[1] = outside.actor;
    actors[2] = closest.actor;
    actors[3] = excluded.actor;
    actors[4] = equipment.actor;
    uint8_t receiver[0x198] = {0}, foreign[0x198] = {0}, inventory[0x1cec] = {0};
    uintptr_t inventorySlot = (uintptr_t)inventory;
    pickupInventoryRoot = &inventorySlot;
    set_pointer(receiver, 0x18, player.actor);
    const uint8_t *manual = equipment.client;

    assert(pickup_remote_queue(receiver, player.actor, range, clockNs));
    assert(!pickup_remote_queue(receiver, player.actor, range, clockNs));
    finish_native(foreign, &manual);
    assert(sends == 1 && sentClient == manual);
    finish_native(receiver, NULL);
    assert(requests == 1 && sends == 2 && sentClient == closest.client && pins == 1 && unpins == 1);
    assert(!pickup_remote_queue(receiver, player.actor, 70, clockNs));
    assert(!pickup_remote_queue(receiver, player.actor, 0, clockNs));
    worldReady=0;
    assert(!pickup_remote_queue(receiver, player.actor, range, clockNs));
    worldReady=1;

    fullItem="CloseItem";
    assert(pickup_remote_queue(receiver, player.actor, range, clockNs));
    PickupRemoteRequest skipped=pickupRemotePending;
    assert(skipped.target.holder==(uintptr_t)&far);
    fullItem="FarItem";
    finish_native(receiver,NULL);
    assert(sends==2&&pins==2&&unpins==2); /* stack reached capacity before deferred send */
    fullItem=NULL;

    assert(pickup_remote_queue(receiver, player.actor, range, clockNs));
    set_word(closest.actor, 0x10, 2);
    finish_native(receiver, NULL);
    assert(sends == 2 && pins == 2 && unpins == 2);

    assert(pickup_remote_queue(receiver, player.actor, range, clockNs));
    set_word(closest.client, 0x20, 0);
    finish_native(receiver, NULL);
    assert(sends == 2 && pins == 3 && unpins == 3);
    assert(pickup_remote_queue(receiver, player.actor, range, clockNs));
    borrowActor=1;
    finish_native(receiver, NULL);
    borrowActor=0;
    assert(sends == 3 && sentClient == far.client && pins == 4 && unpins == 4);

    for (int change = 0; change < 7; change++) {
        assert(pickup_remote_queue(receiver, player.actor, range, clockNs));
        if (change == 0) resumeNs = clockNs + 3000000000ULL;
        if (change == 1) gameInput = 0;
        if (change == 2) range = 30;
        if (change == 3) clockNs += pickupRemoteLifetime;
        if (change == 4) enabled = 0;
        if (change == 5) set_word(inventory, 0x1ce8, 1);
        if (change == 6) modalReady=0;
        finish_native(receiver, &manual);
        assert(sends == 3 && pins == unpins);
        resumeNs = 0;
        gameInput = enabled = modalReady = 1;
        range = 100;
        set_word(inventory, 0x1ce8, 0);
    }
    acceptRequest = 0;
    assert(!pickup_remote_queue(receiver, player.actor, range, clockNs));
    set_word(receiver, 0x108, 9);
    finish_native(receiver, &manual);
    assert(sends == 4 && sentClient == manual && !pickupRemotePending.receiver);
    acceptRequest=1;
    const uint8_t *ordinary=far.client;
    assert(pickup_assisted_request(receiver,player.actor,0,clockNs));
    modalReady=0;
    finish_native(receiver,&ordinary);
    assert(sends==4);
    modalReady=1;
    assert(pickup_assisted_request(receiver,player.actor,0,clockNs));
    finish_native(receiver,&ordinary);
    assert(sends==5&&sentClient==ordinary);
    /* A newly dropped item must not start its first-get event inside a sword attack.
       The gate precedes the registry scan, and is rechecked if an attack begins after queueing. */
    for (unsigned i=0;i<7;i++) {
        const unsigned suppressed[]={0x60,0x78,0x7a,0x81,0x83,0x84,0x94};
        set_word(action,0x28,suppressed[i]);
        int before=traversals;
        assert(!pickup_remote_queue(receiver,player.actor,range,clockNs));
        assert(!pickup_assisted_request(receiver,player.actor,0,clockNs));
        assert(traversals==before);
    }
    set_word(action,0x28,0x11c);set_word(action,0x4c,0x12);
    assert(pickup_remote_queue(receiver,player.actor,range,clockNs));
    set_word(action,0x4c,0x81);
    finish_native(receiver,&ordinary);
    assert(sends==5&&!pickupRemotePending.receiver);
    set_word(action,0x4c,0x12);
    assert(pickup_remote_queue(receiver,player.actor,range,clockNs));
    finish_native(receiver,&ordinary);
    assert(sends==6&&sentClient==far.client);
    puts("PASS: guarded remote Catch, 100 m selection, ordinary client filters, native forwarding, pin/recheck and action cancellation");
    return 0;
}
