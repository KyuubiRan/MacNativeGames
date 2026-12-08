#pragma once

#include <stddef.h>
#include <stdint.h>

enum { GE_NAME = 96, GE_MAX_ITEMS = 2048, GE_MAX_INGREDIENTS = 5 };
typedef enum {
    GE_LIFE, GE_STAMINA, GE_ENERGY, GE_BUFF, GE_SLOTS, GE_STABLE, GE_RUPEES, GE_GROUP_COUNT
} GameEditorGroup;
typedef enum {
    GE_WEAPON, GE_BOW, GE_ARROW, GE_SHIELD, GE_ARMOR, GE_MATERIAL, GE_FOOD, GE_DEVICE, GE_KEY
} GameEditorCategory;
typedef enum {
    GE_OK, GE_UNAVAILABLE, GE_INVALID, GE_BUSY, GE_STALE, GE_FULL, GE_FAILED, GE_PROTECTED, GE_PENDING
} GameEditorStatus;
typedef enum {
    GE_PLAYER_APPLY, GE_ITEM_ADD, GE_ITEM_EDIT, GE_ITEM_DELETE, GE_ITEM_COPY
} GameEditorKind;

enum {
    GE_QUANTITY = 1u << 0, GE_DURABILITY = 1u << 1, GE_MODIFIER = 1u << 2,
    GE_FUSE = 1u << 3, GE_FUSE_DURABILITY = 1u << 4, GE_ARMOR_STARS = 1u << 5, GE_BOW_SHOTS = 1u << 6,
    GE_ITEM_PROTECTED = 1u << 8, GE_ITEM_EQUIPPED = 1u << 9, GE_ITEM_COPYABLE = 1u << 10,
};
enum { GE_EDITOR_CLOSED, GE_EDITOR_PLAYER, GE_EDITOR_ITEMS, GE_EDITOR_ESP };
enum { GE_READY_PLAYER = 1u << 0, GE_READY_ITEMS = 1u << 1 };
enum { GE_BOW_MAX_SHOTS = 9, GE_BOW_FIVE_WAY = 9 }; /* One primary arrow and eight additional arrows. */
enum { GE_BOW_DEFAULT_ANGLE = 3, GE_BOW_MAX_ANGLE = 180 };
enum { GE_BOW_ORIGINAL, GE_BOW_RAPID, GE_BOW_SPREAD };
typedef struct {
    int32_t mode, count, angle;
} GameEditorBow;

static inline int editor_bow_equal(GameEditorBow a,GameEditorBow b) {
    return a.mode==b.mode&&a.count==b.count&&a.angle==b.angle;
}

typedef enum {
    GE_EDIT_OPEN, GE_EDIT_LOADING, GE_EDIT_PAUSED, GE_EDIT_SAVING, GE_EDIT_HOLDING, GE_EDIT_EQUIPMENT
} GameEditorBlock;

typedef struct {
    uint32_t readable, writable;
    int32_t life, maxLife, extraLife, brokenLife;    /* quarter hearts */
    float stamina, maxStamina, extraStamina;       /* 1000 units per wheel */
    int32_t batteryCells, buffType, buffLevel;
    float buffSeconds;
    int32_t slots[3], slotMin[3], slotMax[3];       /* weapon, bow, shield */
    int32_t stablePoints, rupees;
} GameEditorPlayer;

typedef struct {
    char actor[GE_NAME], fuse[GE_NAME];
    int32_t category, slot, quantity, maximum;
    int32_t durability, durabilityMax, modifier, modifierValue, fuseDurability, armorStars;
    int32_t bowBaseShots;
    GameEditorBow bow;
    uint32_t fields;
    uint64_t identity;
} GameEditorItem;

typedef struct {
    GameEditorKind kind;
    GameEditorGroup group;
    uint64_t generation;
    uint32_t changed;
    GameEditorPlayer player;
    GameEditorItem item, replacement;
    char ingredients[GE_MAX_INGREDIENTS][GE_NAME];
} GameEditorCommand;

typedef struct {
    uint64_t generation, revision, resultID;
    GameEditorStatus result;
    uint32_t ready;
    GameEditorBlock blocked;
    size_t count;
    GameEditorPlayer player;
    GameEditorItem items[GE_MAX_ITEMS];
} GameEditorSnapshot;

/* UI threads pass owned values only. The 1.4.3 backend resolves game objects during its update. */
int runtime_editors_available(void);
void runtime_editors_open(int editor);
void runtime_editors_snapshot(GameEditorSnapshot *out);
GameEditorStatus runtime_editors_submit(const GameEditorCommand *command, uint64_t *requestID);
void runtime_editors_save_opened(void);
void runtime_game_language_code(char code[8]);
