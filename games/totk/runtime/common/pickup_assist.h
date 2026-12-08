#pragma once
#include <stdint.h>

enum PickupSetting {
    PICKUP_HOLD_ENABLED, PICKUP_HOLD_MS, PICKUP_INTERVAL_MS, PICKUP_AUTO_ENABLED,
    PICKUP_AUTO_RANGE_M, PICKUP_SETTING_COUNT
};
enum { PICKUP_AUTO_RANGE_NATIVE=0, PICKUP_AUTO_RANGE_MAX_M=100 };

/* Native settings and the physical/logically mapped pickup hold. No buttons are injected into HID. */
int runtime_pickup_available(void);
void runtime_pickup_available_set(int available);
int runtime_pickup_setting(int index);                 /* PickupSetting */
void runtime_pickup_setting_set(int index, int value);
uint64_t runtime_pickup_hold_started(void);            /* monotonic ns, zero after release/capture */
void runtime_pickup_drop_committed(void);              /* held-material release: auto pickup pauses for 3 seconds */
uint64_t runtime_pickup_auto_resume_time(void);

static inline int pickup_repeat_due(uint64_t now, uint64_t since, uint64_t last, int hold_ms, int interval_ms) {
    return since && now >= since && now - since >= (uint64_t)hold_ms * 1000000 &&
           (!last || (now >= last && now - last >= (uint64_t)interval_ms * 1000000));
}
