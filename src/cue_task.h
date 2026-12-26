/*
 * The audio cues: watches what the radio and the menu show and asks for the
 * tones that tell of a change. See core/cue_watch.
 */

#ifndef CUE_TASK_H
#define CUE_TASK_H

#include <stdint.h>

/* The Audio Cues setting, a CueMode. Loop task only. */
void cueTaskSetMode(uint8_t mode);

/* A low buzz for a low battery, while the cues are on. Loop task only. */
void cueTaskBatteryLow(void);

/* Call from loop(). It costs nothing while the cues are off. */
void cueTaskPoll(void);

#endif
