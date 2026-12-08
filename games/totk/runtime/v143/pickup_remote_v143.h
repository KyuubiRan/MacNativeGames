/* A custom automatic radius uses the stock Catch message with a loaded actor's own Attention client.
   Hook only the deferred Actor::calc send. Native prompt selection and the item's inventory handling stay in place. */

enum { PICKUP_REMOTE_CATCH = 9, PICKUP_REMOTE_PENDING = 0x80, PICKUP_REMOTE_CLIENT_SIZE = 0x88 };
static const uint64_t pickupRemoteLifetime = 200000000ULL;

typedef struct {
    uintptr_t holder;
    uint32_t generation;
} PickupRemoteIdentity;

typedef struct {
    void *receiver;
    PickupRemoteIdentity player, target;
    uint64_t time;
    int rangeM;
} PickupRemoteRequest;

typedef struct {
    const uint8_t *actor;
    uint8_t ownsReference;
} PickupRemoteActor;

_Static_assert(sizeof(PickupRemoteActor) == 0x10 && offsetof(PickupRemoteActor, ownsReference) == 8,
               "native 1.4.3 scoped actor layout");

static pthread_mutex_t pickupRemoteLock = PTHREAD_MUTEX_INITIALIZER;
static PickupRemoteRequest pickupRemotePending;
static int pickupRemoteInstalled,pickupRemoteTrace;
static void (*pickupRemoteSend)(void *, const uint8_t *const *);
static void (*pickupRemotePin)(PickupRemoteActor *, const void *);
static void (*pickupRemoteUnpin)(PickupRemoteActor *);

static PickupRemoteIdentity pickup_remote_identity(const void *actor) {
    return (PickupRemoteIdentity){pickup_ptr(actor, 0x1a8), pickup_word(actor, 0x10)};
}

static int pickup_remote_same_actor(const void *actor, PickupRemoteIdentity identity) {
    return identity.holder && identity.generation != UINT32_MAX &&
           identity.holder == pickup_ptr(actor, 0x1a8) && identity.generation == pickup_word(actor, 0x10);
}

static const uint8_t *pickup_remote_client(const uint8_t *actor) {
    unsigned state = pickup_word(actor, 0x24);
    if (state < 2 || state > 6 || (pickup_word(actor, 0x5ac) & 0x40) ||
        !(pickup_word(actor, 0x5a8) & 0x10)) return NULL;

    const uint8_t *parts = (const void *)pickup_ptr(actor, 0x228);
    if (!parts || !pickup_ptr(parts, 0x3d8)) return NULL;
    const uint8_t *sender = (const void *)pickup_ptr(parts, 0x130);
    if (!sender || pickup_ptr(sender, 0x18) != (uintptr_t)actor || pickup_word(sender, 0x20) ||
        sender[0x64] || sender[0xb4]) return NULL;

    /* QueryAttentionSenderHasClientByClientName uses this same count, base and stride. Bit zero is the
       native per-client enable flag, which is independent of the receiver's geometric prompt selection. */
    unsigned count = pickup_word(sender, 0x98);
    const uint8_t *client = (const void *)pickup_ptr(sender, 0xa0);
    if (!client || count > 64) return NULL;
    for (unsigned index = 0; index < count; index++, client += PICKUP_REMOTE_CLIENT_SIZE) {
        if (pickup_ptr(client, 8) == (uintptr_t)actor && pickup_word(client, 0x34) == PICKUP_REMOTE_CATCH &&
            (pickup_half(client, 0x20) & 1)) return client;
    }
    return NULL;
}

typedef struct {
    PickupRemoteIdentity target;
    float squared;
    char name[80];
} PickupRemoteCandidate;

typedef struct {
    PickupRemoteCandidate candidates[256];
    size_t count;
    float origin[3], rangeSquared;
} PickupRemoteSearch;

static int pickup_remote_find(const uint8_t *actor, void *opaque) {
    PickupRemoteSearch *search = opaque;
    float position[3];
    memcpy(position, actor + 0x2b4, sizeof position);
    float dx = position[0] - search->origin[0];
    float dy = position[1] - search->origin[1];
    float dz = position[2] - search->origin[2];
    float squared = dx * dx + dy * dy + dz * dz;
    if (!(squared<=search->rangeSquared)||!pickup_remote_client(actor)||!pickup_target_allowed((void *)actor)) return 1;
    const char *name=(const void *)pickup_ptr(actor,0x18);
    if (!name) return 1;
    size_t length=strnlen(name,sizeof search->candidates[0].name);
    if (!length||length==sizeof search->candidates[0].name) return 1;
    size_t i=0;
    while (i<search->count&&strcmp(search->candidates[i].name,name)) i++;
    if (i==search->count) {
        if (i==sizeof search->candidates/sizeof search->candidates[0]) return 1;
        search->count++;
    } else if (squared>=search->candidates[i].squared) {
        return 1;
    }
    PickupRemoteCandidate *candidate=search->candidates+i;
    candidate->target=pickup_remote_identity(actor);
    candidate->squared=squared;
    memcpy(candidate->name,name,length+1);
    return 1;
}

typedef struct {
    PickupRemoteIdentity target;
    PickupRemoteActor scoped;
} PickupRemoteResolve;

static int pickup_remote_resolve(const uint8_t *actor, void *opaque) {
    PickupRemoteResolve *resolve = opaque;
    if (!pickup_remote_same_actor(actor, resolve->target)) return 1;
    pickupRemotePin(&resolve->scoped, actor);
    return 0;
}

static int pickup_submit_request(PickupRemoteRequest request,const void *actor) {
    void *receiver=request.receiver;
    if (!request.player.holder||request.player.generation==UINT32_MAX||!pickup_action_ready(actor)) return 0;
    pthread_mutex_lock(&pickupRemoteLock);
    if ((pickup_half(receiver,0x194)&PICKUP_REMOTE_PENDING)||pickup_ptr(receiver,0x18)!=(uintptr_t)actor) {
        pthread_mutex_unlock(&pickupRemoteLock);
        return 0;
    }
    pickupRemotePending=request;
    pthread_mutex_unlock(&pickupRemoteLock);

    pickupRequest(receiver,PICKUP_REMOTE_CATCH,NULL);
    if ((pickup_half(receiver,0x194)&PICKUP_REMOTE_PENDING)&&pickup_word(receiver,0x108)==PICKUP_REMOTE_CATCH) return 1;

    pthread_mutex_lock(&pickupRemoteLock);
    if (pickupRemotePending.receiver==receiver&&pickupRemotePending.time==request.time)
        pickupRemotePending=(PickupRemoteRequest){0};
    pthread_mutex_unlock(&pickupRemoteLock);
    return 0;
}

static int pickup_assisted_request(void *receiver,const void *actor,int rangeM,uint64_t now) {
    if (!pickupRemoteInstalled) {
        pickupRequest(receiver,PICKUP_REMOTE_CATCH,NULL);
        return 1;
    }
    PickupRemoteRequest request={.receiver=receiver,.player=pickup_remote_identity(actor),.time=now,.rangeM=rangeM};
    return pickup_submit_request(request,actor);
}

static int pickup_remote_queue(void *receiver, const void *actor, int rangeM, uint64_t now) {
    if (!pickupRemoteInstalled || !now || rangeM <= 0 || rangeM > PICKUP_AUTO_RANGE_MAX_M ||
        !runtime_pickup_setting(PICKUP_AUTO_ENABLED) || !runtime_gamepad_game_input() ||
        now < runtime_pickup_auto_resume_time() || (pickup_half(receiver, 0x194) & PICKUP_REMOTE_PENDING) ||
        !pickup_action_ready(actor)||!pickup_remote_world_ready(actor)) return 0;

    float metres = (float)rangeM;
    PickupRemoteSearch search;
    search.count=0;
    search.rangeSquared=metres*metres;
    memcpy(search.origin, (const uint8_t *)actor + 0x2b4, sizeof search.origin);
    if (!live_actor_visit(pickup_remote_find,&search)) return 0;

    /* Query the pouch outside the actor registry lock, once per candidate item type. A
       full nearest stack must not hide the next eligible item. */
    const PickupRemoteCandidate *target=NULL;
    for (size_t i=0;i<search.count;i++) {
        const PickupRemoteCandidate *candidate=search.candidates+i;
        if ((!target||candidate->squared<target->squared)&&pickup_name_has_room(candidate->name)) target=candidate;
    }
    if (!target||!target->target.holder) return 0;

    PickupRemoteRequest request = {receiver, pickup_remote_identity(actor), target->target, now, rangeM};
    return pickup_submit_request(request,actor);
}

static void pickup_remote_send(void *receiver, const uint8_t *const *nativeSlot) {
    const uint8_t *actor = (const void *)pickup_ptr(receiver, 0x18);
    PickupRemoteRequest request = {0};
    pthread_mutex_lock(&pickupRemoteLock);
    if (pickupRemotePending.receiver == receiver) {
        if (actor && pickup_remote_same_actor(actor, pickupRemotePending.player) &&
            pickup_word(receiver, 0x108) == PICKUP_REMOTE_CATCH) request = pickupRemotePending;
        pickupRemotePending = (PickupRemoteRequest){0};
    }
    pthread_mutex_unlock(&pickupRemoteLock);
    if (!request.receiver) {
        pickupRemoteSend(receiver, nativeSlot);
        return;
    }

    uint64_t now = runtime_now_ns();
    if (now<request.time||now-request.time>=pickupRemoteLifetime||!pickup_modal_ready(now)||
        !runtime_gamepad_game_input()||!pickup_action_ready(actor)) return;
    if (!request.target.holder) {
        const uint8_t *client=nativeSlot?*nativeSlot:NULL;
        const uint8_t *target=client?(const void *)pickup_ptr(client,8):NULL;
        if (target&&(pickup_half(client,0x20)&1)&&pickup_word(client,0x34)==PICKUP_REMOTE_CATCH&&
            pickup_within_range(actor,target,request.rangeM)&&pickup_target_allowed((void *)target)&&
            pickup_name_has_room((const void *)pickup_ptr(target,0x18))) pickupRemoteSend(receiver,nativeSlot);
        return;
    }
    int rangeM = runtime_pickup_setting(PICKUP_AUTO_RANGE_M);
    const void *inventory = pickupInventoryRoot ? (const void *)*pickupInventoryRoot : NULL;
    if (now < runtime_pickup_auto_resume_time() ||
        !runtime_pickup_setting(PICKUP_AUTO_ENABLED) || rangeM <= 0 ||
        (pickup_word(actor, 0x5ac) & 0x40) ||
        (inventory && (pickup_word(inventory, 0x1ad8) || pickup_word(inventory, 0x1ce8))) ||
        !pickup_remote_world_ready(actor)) return;
    if (rangeM > request.rangeM) rangeM = request.rangeM;

    /* Use the same scoped actor acquisition as the native sender. A recognized actor worker may
       borrow the actor without a refcount increment. The scope never escapes this native callback. */
    PickupRemoteResolve resolve = {.target = request.target};
    live_actor_visit(pickup_remote_resolve, &resolve);
    const uint8_t *target = resolve.scoped.actor;
    if (!target) return;
    if (pickup_remote_same_actor(target, request.target) && pickup_within_range(actor, target, rangeM) &&
        pickup_target_allowed((void *)target)&&pickup_name_has_room((const void *)pickup_ptr(target,0x18))) {
        const uint8_t *client = pickup_remote_client(target);
        if (client) {
            pickupRemoteSend(receiver, &client);
            if (pickupRemoteTrace&&((const uint8_t *)receiver)[0x12c]) {
                float origin[3],position[3];
                memcpy(origin,actor+0x2b4,sizeof origin);
                memcpy(position,target+0x2b4,sizeof position);
                float dx=position[0]-origin[0],dy=position[1]-origin[1],dz=position[2]-origin[2];
                const char *name=(const void *)pickup_ptr(target,0x18);
                fprintf(stderr,"[pickup] remote Catch queued for %s at %.1f m\n",
                    name?name:"(unknown)",sqrtf(dx*dx+dy*dy+dz*dz));
            }
        }
    }
    pickupRemoteUnpin(&resolve.scoped);
}

static void pickup_remote_install(Module *m) {
    static const struct { uint64_t site; uint32_t word; } guards[] = {
        /* Native request bit, ordinary target lookup, deferred send and subsequent request reset. */
        {0x42101c,0x79432a68},{0x421020,0x36380048},{0x421028,0x12187908},
        {0x42934c,0x9406e682},{0x429350,0xaa0003e1},{0x429354,0xaa1303e0},
        {0x429358,0x945bf85c},{0x429360,0x17ffdf32},
        /* Scoped actor lifetime, real Attention client layout and target Catch message. */
        {0x26579c,0xf900001f},{0x2658cc,0x880a7ea9},{0xc7b9ec,0x39402008},
        {0x194f92c,0xf941ed00},{0x1952710,0xf9409900},
        {0x1b27e48,0xb940980a},{0x1b27e54,0xf9405009},{0x1b27e5c,0x5280110b},
        {0x1b274c8,0xb4000261},{0x1b274e8,0xf9400501},{0x1b2751c,0xb9403514},
        {0x1b27590,0x97f8c4e4},{0x1b28264,0xb900b808},{0x1b2837c,0x9402c6ea},
    };
    if (!liveActorTryLock || !liveActorUnlock || getenv("TOTK_EXPORT_IOS")) return;
    for (unsigned index = 0; index < sizeof guards / sizeof *guards; index++) {
        if (guards[index].site + 4 > m->text_end || pickup_word(m->base, guards[index].site) != guards[index].word) return;
    }
    pickupRemotePin = (void *)(m->base + 0x26579c);
    pickupRemoteUnpin = (void *)(m->base + 0xc7b9ec);
    pickupRemoteSend = (void *)(m->base + 0x1b274c8);
    pickupRemoteTrace = getenv("TOTK_PICKUP_TRACE")!=NULL;
    pickupRemoteInstalled = cheat_hook_call(m, 0x429358, 0x945bf85c, (void *)pickup_remote_send, NULL, 0);
    if (pickupRemoteInstalled)
        fprintf(stderr,"[pickup] 1.4.3 custom auto radius: native Catch requests for loaded items, up to 100 m\n");
}
