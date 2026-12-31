#ifndef PORT_NETPLAY_H
#define PORT_NETPLAY_H
/* Experimental Bluetooth co-op (Android). Both phones run the same game and
 * exchange button presses in lockstep; the host is Player 1. */
#ifdef __cplusplus
extern "C" {
#endif
int Port_Net_Available(void);
void Port_Net_Start(int host);
void Port_Net_Stop(void);
const char* Port_Net_StatusText(void);
int Port_Net_Active(void);
unsigned Port_Net_P2Keys(void); /* pressed = 1 */
/* Takes this phone's KEYINPUT (pressed = 0), returns Player 1's. */
unsigned short Port_Net_Frame(unsigned short localKeyinput);
#ifdef __cplusplus
}
#endif
#endif
