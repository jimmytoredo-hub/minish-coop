#ifndef PORT_COOP_H
#define PORT_COOP_H
/* Local co-op prototype: a second gamepad drives a second character. */
#ifdef __cplusplus
extern "C" {
#endif
struct Entity_;
#define PORT_COOP_CLONE_TYPE 7 /* PLAYER_CLONE types 0-2 belong to the game */

/* Player 2's pad, as GBA-style d-pad bits. Returns 0 if no second pad. */
int Port_Config_CoopPadConnected(void);
unsigned Port_Config_CoopDpad(void);

void Port_Coop_Spawn(void);
void Port_Coop_UpdatePlayer2(struct Entity_* this_);
#ifdef __cplusplus
}
#endif
#endif
