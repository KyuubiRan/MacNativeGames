#pragma once
#include <stdint.h>

/* Native settings and the physical/logically mapped pickup hold. No buttons are injected into HID. */
int runtime_pickup_available(void);
void runtime_pickup_available_set(int available);
int runtime_pickup_setting(int index);                 /* 0 hold enabled, 1 hold ms, 2 interval ms, 3 auto enabled */
void runtime_pickup_setting_set(int index, int value);
uint64_t runtime_pickup_hold_started(void);            /* monotonic ns, zero after release/capture */
void runtime_pickup_drop_committed(void);              /* held-material release: auto pickup pauses for 3 seconds */
uint64_t runtime_pickup_auto_resume_time(void);

/* PouchContentParam::Category, verified against 1.4.3's enum table at main+0x3663d88.
   Key items and special powers may open events; they are deliberately left to a manual press. */
static inline int pickup_category_allowed(unsigned category) {
    return category == 2 || category == 5 || category == 6 || category == 7 || category == 9 || category == 10;
}
static inline int pickup_repeat_due(uint64_t now, uint64_t since, uint64_t last, int hold_ms, int interval_ms) {
    return since && now >= since && now - since >= (uint64_t)hold_ms * 1000000 &&
           (!last || (now >= last && now - last >= (uint64_t)interval_ms * 1000000));
}
