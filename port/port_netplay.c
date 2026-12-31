#include "port_netplay.h"

#ifdef __ANDROID__
#include <SDL3/SDL.h>
#include <jni.h>
#include <stdint.h>
#include <stdio.h>

#include "port_debug_menu.h"
#include "port_runtime_config.h"

#define DELAY 4 /* frames of input delay that absorb Bluetooth lag */
#define TIMEOUT_MS 10000
#define IDLE_KEYS 0x03FF

extern uint32_t gRand;
extern void DoSoftReset(void);
extern void Port_Save_Flush(void);
extern int Port_Save_SetActivePath(const char* path);
extern const char* Port_Save_GetActivePath(void);

static int sActive, sHost, sWide, sStopRequested;
static uint32_t sFrame;
static uint16_t sHistory[DELAY + 1];
static uint16_t sChecks[DELAY + 1];
static unsigned sP2;
static char sOwnSave[64];
static const char* sMessage = "Not connected";

static jlong Call(const char* name, const char* sig, jlong a, const char* text) {
    JNIEnv* env = (JNIEnv*)SDL_GetAndroidJNIEnv();
    jobject activity = (jobject)SDL_GetAndroidActivity();
    jlong result = 0;
    if (!env || !activity) {
        return 0;
    }
    jclass cls = (*env)->GetObjectClass(env, activity);
    jmethodID id = (*env)->GetMethodID(env, cls, name, sig);
    if (id) {
        if (text) {
            jstring s = (*env)->NewStringUTF(env, text);
            (*env)->CallVoidMethod(env, activity, id, (jboolean)a, s);
            (*env)->DeleteLocalRef(env, s);
        } else if (sig[1] == ')') {
            if (sig[2] == 'I') {
                result = (*env)->CallIntMethod(env, activity, id);
            } else {
                (*env)->CallVoidMethod(env, activity, id);
            }
        } else if (sig[1] == 'J') {
            (*env)->CallVoidMethod(env, activity, id, a);
        } else {
            result = (*env)->CallLongMethod(env, activity, id, (jint)a);
        }
    }
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, activity);
    return result;
}

int Port_Net_Available(void) {
    return 1;
}

void Port_Net_Start(int host) {
    Port_Net_Stop();
    Port_Save_Flush();
    snprintf(sOwnSave, sizeof(sOwnSave), "%s", Port_Save_GetActivePath());
    sMessage = host ? "Waiting for the other phone" : "Connecting";
    Call("coopStart", "(ZLjava/lang/String;)V", host, sOwnSave);
}

static void End(const char* why) {
    if (sActive) {
        sActive = 0;
        sP2 = 0;
        Port_Config_SetWidescreenEnabled(sWide);
        Port_Save_Flush();
        Port_Save_SetActivePath(sOwnSave);
        /* Return to the title so co-op progress cannot reach your own save. */
        sMessage = why;
        Call("coopStop", "()V", 0, NULL);
        DoSoftReset();
    }
}

void Port_Net_Stop(void) {
    if (sActive) {
        sStopRequested = 1; /* handled between frames, not mid-menu-draw */
    } else {
        Call("coopStop", "()V", 0, NULL);
        sMessage = "Not connected";
    }
}

const char* Port_Net_StatusText(void) {
    return sMessage;
}

int Port_Net_Active(void) {
    return sActive;
}

unsigned Port_Net_P2Keys(void) {
    return sP2;
}

static void Begin(int host) {
    int i;
    sHost = host;
    sActive = 1;
    sFrame = 0;
    sP2 = 0;
    sStopRequested = 0;
    if (Port_DebugMenu_IsOpen()) {
        Port_DebugMenu_Toggle();
    }
    for (i = 0; i <= DELAY; i++) {
        sHistory[i] = IDLE_KEYS;
    }
    /* Screen width changes what the game simulates, so both use 3:2. */
    sWide = Port_Config_WidescreenEnabled();
    Port_Config_SetWidescreenEnabled(false);
    Port_Save_SetActivePath("tmc_coop.sav");
    sMessage = host ? "Connected: you are Player 1" : "Connected: you are Player 2";
    DoSoftReset(); /* both games restart from the same state; does not return */
}

/* Packet: frame (32 bits) | random-number check (16) | keys (16). */
unsigned short Port_Net_Frame(unsigned short local) {
    uint16_t mine, theirs = IDLE_KEYS;
    uint16_t check;

    if (!sActive) {
        int status = (int)Call("coopStatus", "()I", 0, NULL);
        if (status == 2 || status == 3) {
            Begin(status == 2);
        } else if (status == 4) {
            sMessage = "Connection failed";
        }
        return local;
    }

    if (sStopRequested) {
        sStopRequested = 0;
        End("Disconnected");
        return local;
    }

    check = (uint16_t)(gRand ^ (gRand >> 16));
    Call("coopSend", "(J)V",
         (jlong)(((uint64_t)(sFrame + DELAY) << 32) | ((uint64_t)check << 16) | local), NULL);
    sHistory[(sFrame + DELAY) % (DELAY + 1)] = local;
    mine = sHistory[sFrame % (DELAY + 1)];

    if (sFrame >= DELAY) {
        jlong packet = Call("coopReceive", "(I)J", TIMEOUT_MS, NULL);
        if (packet == -1 || (uint32_t)((uint64_t)packet >> 32) != sFrame) {
            End("Connection lost");
            return local;
        }
        theirs = (uint16_t)packet;
        /* The packet carries the sender's check from frame sFrame - DELAY. */
        if ((uint16_t)((uint64_t)packet >> 16) != sChecks[(sFrame - DELAY) % (DELAY + 1)]) {
            End("Games went out of sync");
            return local;
        }
    }
    sChecks[sFrame % (DELAY + 1)] = check;
    sFrame++;

    sP2 = (unsigned)(~(sHost ? theirs : mine)) & IDLE_KEYS;
    return sHost ? mine : theirs;
}

#else /* desktop: not implemented */

int Port_Net_Available(void) { return 0; }
void Port_Net_Start(int host) { (void)host; }
void Port_Net_Stop(void) {}
const char* Port_Net_StatusText(void) { return "Android only"; }
int Port_Net_Active(void) { return 0; }
unsigned Port_Net_P2Keys(void) { return 0; }
unsigned short Port_Net_Frame(unsigned short localKeyinput) { return localKeyinput; }

#endif
