/* Included in gamepad.m after the common settings reader/writer. */
#include "pickup_assist.h"
static _Atomic int pickupAvailable;
static _Atomic int pickupValues[4] = {0, 100, 50, 0};
static pthread_once_t pickupSettingsOnce = PTHREAD_ONCE_INIT;
static const char *const pickupFiles[] = {"pickup-assist.txt", "pickup-hold-ms.txt", "pickup-interval-ms.txt", "pickup-auto.txt"};
static const int pickupMin[] = {0, 50, 20, 0}, pickupMax[] = {1, 300, 100, 1};
static void pickup_settings_load(void) {
    for (int i = 0; i < 4; i++) {
        char text[64], extra; int value;
        if (runtime_setting_word(pickupFiles[i], text, sizeof text) && sscanf(text, "%d %c", &value, &extra) == 1 &&
            value >= pickupMin[i] && value <= pickupMax[i]) atomic_store(&pickupValues[i], value);
    }
}
int runtime_pickup_available(void) { return atomic_load(&pickupAvailable); }
void runtime_pickup_available_set(int available) { atomic_store(&pickupAvailable, !!available); }
int runtime_pickup_setting(int index) {
    pthread_once(&pickupSettingsOnce, pickup_settings_load);
    return index >= 0 && index < 4 ? atomic_load(&pickupValues[index]) : 0;
}
void runtime_pickup_setting_set(int index, int value) {
    if (index < 0 || index >= 4 || value < pickupMin[index] || value > pickupMax[index]) return;
    pthread_once(&pickupSettingsOnce, pickup_settings_load);
    atomic_store(&pickupValues[index], value);
    char text[32]; snprintf(text, sizeof text, "%d", value);
    runtime_setting_save(pickupFiles[index], text, "pickup assist");
}
