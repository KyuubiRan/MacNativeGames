#pragma once
#include <stddef.h>
#include <stdint.h>

enum EspKind {
    ESP_RESOURCE, ESP_ENEMY, ESP_BOSS, ESP_CHEST, ESP_SHRINE, ESP_LIGHTROOT,
    ESP_DISPENSER, ESP_KOROK, ESP_ANIMAL, ESP_NPC, ESP_KIND_COUNT
};

enum EspMap { ESP_FIELD, ESP_DEPTHS, ESP_INTERIOR };
enum EspProgress { ESP_PROGRESS_NONE, ESP_PROGRESS_ENUM, ESP_PROGRESS_BOOL, ESP_PROGRESS_GUID };
enum { ESP_LINE=1, ESP_BOX2D=2, ESP_BOX3D=4, ESP_LIMIT=1024, ESP_ACTOR_NAME=80, ESP_MAX_DISTANCE=5000 };

typedef struct {
    uint32_t actor, progressHash, crystalHash, sceneHash;
    uint64_t instance,liveInstance;
    float position[3], rotation[3], scale[3];
    float distance; /* 0 inherits the global range. */
    uint8_t kind, map, progress;
} EspPlacement;

typedef struct {
    char name[ESP_ACTOR_NAME];
    uint32_t actor;
    float distance; /* 0 inherits the global range. */
    uint8_t kind;
} EspWatchedActor;

typedef struct {
    uint32_t actor, placement;
    uint64_t instance;
    float position[3], basis[9], distance;
    uint8_t state,fromMap;
} EspTarget;

typedef struct {
    float view[12], projection[16];
    size_t count;
    EspTarget targets[ESP_LIMIT];
} EspFrame;

int runtime_esp_available(void);
int runtime_esp_progress_available(int kind);
void runtime_esp_configure(const EspPlacement *placements, size_t count,
                           const EspWatchedActor *actors, size_t actorCount, float distance, int enabled);
/* -1 means the producer is busy. The caller can keep drawing the previous frame. */
int runtime_esp_frame(EspFrame *out);

/* The view and projection from the game's view set are row-major. */
static inline void esp_transform(const EspFrame *frame, const float point[3], float clip[3]) {
    float eye[3];
    for (int i=0;i<3;i++) {
        const float *row=frame->view+4*i;
        eye[i]=row[0]*point[0]+row[1]*point[1]+row[2]*point[2]+row[3];
    }
    for (int i=0;i<3;i++) {
        const float *row=frame->projection+4*(i==2?3:i);
        clip[i]=row[0]*eye[0]+row[1]*eye[1]+row[2]*eye[2]+row[3];
    }
}
