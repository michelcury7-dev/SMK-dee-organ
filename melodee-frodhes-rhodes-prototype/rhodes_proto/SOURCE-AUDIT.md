# Source audit — Frodhes Rhodes to MeloDee

## Frodhes call boundary (from `firmware/src/engine.c`)

- `eng_note_on` / `eng_note_off` enqueue events in Frodhes' `eq[]` ring.
- `eng_pedal_level` updates `rh_hold` and queues pedal CC.
- `eng_render` dispatches events into the currently selected engine.
- For Rhodes, events are re-posted into `rhodes.c`'s own ring before `rh_render`.
- `eng_set_type` selects one of the Rhodes voicings; `rh_type` is global.

## Rhodes internals (from `firmware/src/rhodes.c`)

- `rh_note_on`, `rh_note_off`, `rh_pedal_level`, `rh_quiet`, `rh_lit`, `rh_render` are `static`.
- Voice pool `rv[]`, event ring and counters, pedal state, tuning/bend and filter/effect state are file-local globals.
- The file includes generated tables: `rhodes_tables.h`, `rhodes_phim.h`, `reed_tables.h`, `rh_pack.h`, `rh_tone_g.h`, `rh_drive_mk.h`, `rh_top.h`, plus pulse and velocity tables.
- `rh_render` produces the engine's mono stream and includes engine-side output conditioning; Frodhes' surrounding application handles additional routing/effects.

## MeloDee call boundary (from `firmware/src/core.h`)

`engine_t` is per-track and its callbacks receive `track_t *` and `voice_t *`. `engines.c` allocates optional state from the resource pool by engine ID. The natural fit is therefore a per-track Rhodes instance, not the original Frodhes singleton.

## Key incompatibility

The upstream Rhodes implementation is singleton/static while MeloDee's engines are per-track/per-voice. Simply including `rhodes.c` would share note queues, pedal state, tuning and voices across tracks. The prototype header defines the required instance API; the C file is deliberately a silent scaffold and is not registered.
