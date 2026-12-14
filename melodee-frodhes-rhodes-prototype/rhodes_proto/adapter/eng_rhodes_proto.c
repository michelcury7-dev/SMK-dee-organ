/* SPDX-License-Identifier: GPL-3.0-only
 * INTENTIONALLY INCOMPLETE: adapter scaffold only; do not add to a firmware build.
 * The upstream Frodhes rhodes.c API is file-static and singleton-based. This
 * file records the MeloDee-side engine hooks that the refactor must implement.
 */
#include "core.h"
#include "eng_rhodes_proto.h"

/* The real state definition must be derived from a namespaced, per-instance
 * refactor of Frodhes rhodes.c. Opaque storage prevents accidental copying of
 * the current singleton implementation into a track. */
struct rhodes_instance { uint32_t not_implemented_yet; };

uint32_t rhodes_instance_bytes(void) { return sizeof(rhodes_instance_t); }
int rhodes_instance_init(rhodes_instance_t *s, uint32_t rate)
{ (void)s; (void)rate; return 0; }
void rhodes_instance_reset(rhodes_instance_t *s) { (void)s; }
void rhodes_instance_note_on(rhodes_instance_t *s, uint32_t n, uint32_t v)
{ (void)s; (void)n; (void)v; }
void rhodes_instance_note_off(rhodes_instance_t *s, uint32_t n, uint32_t v)
{ (void)s; (void)n; (void)v; }
void rhodes_instance_pedal(rhodes_instance_t *s, uint32_t cc)
{ (void)s; (void)cc; }
void rhodes_instance_pitch_bend(rhodes_instance_t *s, int32_t b)
{ (void)s; (void)b; }
void rhodes_instance_render(rhodes_instance_t *s, int32_t *out, uint32_t n)
{ (void)s; (void)out; (void)n; }
int rhodes_instance_quiet(const rhodes_instance_t *s) { (void)s; return 1; }

/* No engine_t registration is included yet: registering this stub would add
 * a silent engine and falsely imply that the Rhodes DSP had been ported. */
