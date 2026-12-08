#pragma once

static const uint8_t *liveActorImage;
static int (*liveActorTryLock)(void *);
static void (*liveActorUnlock)(void *);

static int live_actor_install(Module *m) {
    if (m->size<=0x3ad6d88||pickup_word(m->base,0x1f93a68)!=0xf9401e60||
        pickup_word(m->base,0x1f95378)!=0xf9401693||pickup_word(m->base,0x2bb81d0)!=0xf0006e90) return 0;
    liveActorImage=m->base;
    liveActorTryLock=(void *)(m->base+0x2bb81d0);
    liveActorUnlock=(void *)(m->base+0x2bb7a70);
    return 1;
}

/* The ActorMgr lock covers traversal and actor reads. A visitor may stop early by returning 0. */
static int live_actor_visit(int (*visit)(const uint8_t *,void *),void *context) {
    if (!liveActorTryLock||!liveActorUnlock) return 0;
    void *manager=(void *)pickup_ptr(liveActorImage,0x3ad6d80);
    if (!manager||!liveActorTryLock(manager)) return 0;
    uintptr_t pending[128];
    unsigned depth=0,budget=16384;
    int complete=1;
    uintptr_t node=pickup_ptr(manager,0x38);
    while (budget&&(node||depth)) {
        if (!node) node=pending[--depth];
        uintptr_t sibling=pickup_ptr((const void *)node,8);
        if (sibling) {
            if (depth<sizeof pending/sizeof *pending) pending[depth++]=sibling;
            else complete=0;
        }
        for (uintptr_t record=node-8;record&&budget;record=pickup_ptr((const void *)record,0x38)) {
            budget--;
            const uint8_t *actor=(const void *)pickup_ptr((const void *)record,0x28);
            if (!actor) continue;
            uint32_t state=pickup_word(actor,0x24);
            if (state<2||state>6) continue;
            uintptr_t link=pickup_ptr(actor,0x1a8);
            uint32_t generation=pickup_word(actor,0x10);
            if (!link||generation==UINT32_MAX||pickup_ptr((const void *)link,0x40)!=(uintptr_t)actor||
                pickup_word((const void *)link,0x48)!=generation) continue;
            if (!visit(actor,context)) {
                liveActorUnlock(manager);
                return 1;
            }
        }
        node=pickup_ptr((const void *)node,0);
    }
    liveActorUnlock(manager);
    return complete&&budget!=0;
}
