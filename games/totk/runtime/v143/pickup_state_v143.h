/* Match the action suppression in Player's 1.4.3 interaction update (+0x4b3494).
   A distant item has no native prompt, so prompt==0 alone cannot distinguish an empty
   interaction from one suppressed by a melee/charged/jump attack. Starting a first-get
   event during that attack can leave its paused player action unable to finish. */
static int pickup_action_ready(const void *actor) {
    const void *parts=actor?(const void *)pickup_ptr(actor,0x228):NULL;
    const void *actions=parts?(const void *)pickup_ptr(parts,0x158):NULL;
    const void *current=actions?(const void *)pickup_ptr(actions,0x1f0):NULL;
    if (!current) return 0;
    unsigned action=pickup_word(current,0x28);
    if (action==0x11c) action=pickup_word(current,0x4c);
    if (action<0x60||action>0x94) return 1;
    return !(UINT64_C(0x0010001a05000001)>>(action-0x60)&1);
}
