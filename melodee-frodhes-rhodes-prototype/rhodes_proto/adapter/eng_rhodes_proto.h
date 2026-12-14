/* SPDX-License-Identifier: GPL-3.0-only
 * Prototype boundary for the Frodhes Rhodes DSP inside MeloDee.
 * This header is an interface contract, not a working DSP implementation.
 */
#ifndef ENG_RHODES_PROTO_H
#define ENG_RHODES_PROTO_H
#include <stdint.h>

typedef struct rhodes_instance rhodes_instance_t;

/* One independent instance per MeloDee track. Allocation must be supplied by
 * MeloDee's resource pool; do not use a process-global singleton. */
uint32_t rhodes_instance_bytes(void);
int rhodes_instance_init(rhodes_instance_t *state, uint32_t sample_rate);
void rhodes_instance_reset(rhodes_instance_t *state);

void rhodes_instance_note_on(rhodes_instance_t *state,
                             uint32_t midi_note, uint32_t velocity);
void rhodes_instance_note_off(rhodes_instance_t *state,
                              uint32_t midi_note, uint32_t release_velocity);
void rhodes_instance_pedal(rhodes_instance_t *state, uint32_t cc64);
void rhodes_instance_pitch_bend(rhodes_instance_t *state, int32_t bend14);

/* Add mono Q15 samples into the caller's accumulator. The final adapter must
 * obey MeloDee's CTL block size and must not allocate or lock in the audio ISR. */
void rhodes_instance_render(rhodes_instance_t *state,
                            int32_t *out, uint32_t frames);
int rhodes_instance_quiet(const rhodes_instance_t *state);

#endif
