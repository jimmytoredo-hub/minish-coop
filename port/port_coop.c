/*
 * Local co-op prototype.
 *
 * Player 2 is an extra PLAYER_CLONE object with its own position. It walks,
 * collides with walls and stays on Player 1's screen. It borrows Player 1's
 * current sprite frame, so it does not yet animate or face on its own, and it
 * has no sword, items, health or enemy interaction.
 */
#include "entity.h"
#include "object.h"
#include "physics.h"
#include "player.h"
#include "port_coop.h"
#include "port_netplay.h"

/* Player 2 comes from a second gamepad or from the other phone. */
static int P2Connected(void) {
    return Port_Net_Active() || Port_Config_CoopPadConnected();
}

#define P2_SPEED 0x140
#define P2_MAX_DX 104
#define P2_MAX_DY 68

static const Hitbox sP2Hitbox = { 0, -3, { 5, 3, 3, 5 }, 6, 6 };

static void SnapToPlayer1(Entity* this) {
    this->x.WORD = gPlayerEntity.base.x.WORD;
    this->y.WORD = gPlayerEntity.base.y.WORD;
    this->collisionLayer = gPlayerEntity.base.collisionLayer;
}

void Port_Coop_Spawn(void) {
    int i;
    Entity* e;

    if (!P2Connected() || gPlayerEntity.base.prev == NULL ||
        gPlayerState.controlMode != CONTROL_ENABLED) {
        return;
    }
    for (i = 0; i < MAX_ENTITIES; i++) {
        e = &gEntities[i].base;
        if (e->prev != NULL && e->kind == OBJECT && e->id == PLAYER_CLONE && e->type == PORT_COOP_CLONE_TYPE) {
            return; /* already there; room changes delete it and we respawn */
        }
    }
    e = CreateObject(PLAYER_CLONE, PORT_COOP_CLONE_TYPE, 0);
    if (e != NULL) {
        SnapToPlayer1(e);
    }
}

/* GBA d-pad bits: right 0x10, left 0x20, up 0x40, down 0x80. */
static int DirectionFromDpad(unsigned keys) {
    int dx = ((keys & 0x10) != 0) - ((keys & 0x20) != 0);
    int dy = ((keys & 0x80) != 0) - ((keys & 0x40) != 0);
    static const int dirs[3][3] = {
        { 0x1c, 0x00, 0x04 }, /* up */
        { 0x18, -1, 0x08 },
        { 0x14, 0x10, 0x0c }, /* down */
    };
    return dirs[dy + 1][dx + 1];
}

void Port_Coop_UpdatePlayer2(Entity* this) {
    const Entity* p1 = &gPlayerEntity.base;
    int dir, dx, dy;

    if (!P2Connected()) {
        DeleteThisEntity();
        return;
    }
    if (this->action == 0) {
        this->action = 1;
        this->hitbox = (Hitbox*)&sP2Hitbox;
    }

    /* Mirror Player 1's current look. */
    this->spriteIndex = p1->spriteIndex;
    this->spriteVramOffset = p1->spriteVramOffset;
    this->frameIndex = p1->frameIndex;
    this->frameSpriteSettings = p1->frameSpriteSettings;
    this->spriteSettings = p1->spriteSettings;
    this->spriteRendering = p1->spriteRendering;
    this->spritePriority = p1->spritePriority;
    this->spriteOrientation = p1->spriteOrientation;
    this->palette = p1->palette;
    this->animationState = p1->animationState;
    this->collisionMask = p1->collisionMask;

    if (gPlayerState.controlMode != CONTROL_ENABLED) {
        SnapToPlayer1(this); /* cutscenes, doors and dialogue */
        return;
    }

    dir = DirectionFromDpad(Port_Net_Active() ? Port_Net_P2Keys() : Port_Config_CoopDpad());
    if (dir >= 0) {
        this->direction = dir;
        this->speed = P2_SPEED;
        ProcessMovement2(this);
    }

    dx = this->x.HALF.HI - p1->x.HALF.HI;
    dy = this->y.HALF.HI - p1->y.HALF.HI;
    if (dx > P2_MAX_DX || dx < -P2_MAX_DX || dy > P2_MAX_DY || dy < -P2_MAX_DY) {
        SnapToPlayer1(this);
    }
}
