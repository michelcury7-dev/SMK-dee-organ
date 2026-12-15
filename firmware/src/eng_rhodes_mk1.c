/* SPDX-License-Identifier: GPL-3.0-only
 * EP-MK1 model port: Copyright (C) 2019 Miguel Moreno.
 * Native Melody adaptation: Copyright (C) 2026.
 *
 * This is a first native DSP implementation derived from the EP-MK1 patch
 * structure (hammer excitation -> tone-bar/tine resonators -> pickup stage).
 * It does not embed Pure Data or Camomile. Keep this file under GPL-3.0.
 *
 * Signal path:
 *   short cosine hammer pulse
 *   -> one tone-bar resonator + two tine resonators (7x / 20x)
 *   -> pickup low-pass / asymmetric saturation / high-pass
 *
 * Resonators are fixed-point, second-order band-pass sections. Coefficients
 * are rebuilt only when pitch or decay controls change, never per sample.
 */
#define RMK1_MODES 3u
#define RMK1_POLY NPOLY

typedef struct {
    int32_t x1[RMK1_MODES];
    int32_t y1[RMK1_MODES], y2[RMK1_MODES];
    int32_t a1[RMK1_MODES], a2[RMK1_MODES], b0[RMK1_MODES];
    uint32_t inc_key;
    int16_t decay_key, tine_key;
    uint32_t hammer_ph;
    int32_t hammer_env;
    int32_t damper;
    int32_t lp, hp;
    int32_t noise;
    uint8_t gate, valid, env_stage;
    int32_t env_q24;
} rmk1_voice_t;

typedef struct {
    rmk1_voice_t v[RMK1_POLY];
} rmk1_part_t;

static rmk1_part_t *rmk1_part(uint32_t part)
{
    return resource_get(RES_ENGINE0 + part % NPART, sizeof(rmk1_part_t));
}
static rmk1_voice_t *rmk1_voice(track_t *t, voice_t *v)
{
    return &rmk1_part((uint32_t)(t - trk) % NPART)->v[(uint32_t)(v - t->v) % RMK1_POLY];
}

/* Q15 pole radius: decay 0..127 maps from a short tine to a long tone bar. */
static int32_t rmk1_radius(int32_t decay, uint32_t tine)
{
    int32_t d = clamp(decay, 0, 127);
    int32_t lo = tine ? 31900 : 32400;
    int32_t hi = tine ? 32735 : 32760;
    return lo + (hi - lo) * d / 127;
}
static void rmk1_coeff(rmk1_voice_t *v, uint32_t base_inc, int32_t decay, int32_t tine)
{
    static const uint8_t ratio[RMK1_MODES] = {1, 7, 20};
    for (uint32_t k = 0; k < RMK1_MODES; ++k) {
        uint64_t wide = (uint64_t)base_inc * ratio[k];
        uint32_t inc = (uint32_t)(wide > 0x70000000ull ? 0x70000000ull : wide);
        int32_t radius = rmk1_radius(k ? tine : decay, k != 0u);
        int32_t c = sine_i(inc + 0x40000000u);
        int32_t r2 = (radius * radius) >> 15;
        v->a1[k] = (2 * radius * c) >> 15;
        v->a2[k] = r2;
        v->b0[k] = 32767 - r2;
    }
    v->inc_key = base_inc;
    v->decay_key = (int16_t)decay;
    v->tine_key = (int16_t)tine;
}

/* One stable resonator sample. The input difference gives a band-pass impulse
 * response; all states remain Q15-ish and are clamped against pathological
 * feedback at the lowest notes / longest decay settings. */
static inline int32_t rmk1_resonate(rmk1_voice_t *v, uint32_t k, int32_t x)
{
    int32_t y = (int32_t)(((int64_t)v->b0[k] * (x - v->x1[k])) >> 15)
              + (((int64_t)v->a1[k] * v->y1[k]) >> 15)
              - (((int64_t)v->a2[k] * v->y2[k]) >> 15);
    v->x1[k] = x;
    v->y2[k] = v->y1[k];
    /* Keep recursive state in Q15 range; 64-bit products above prevent
     * overflow before the shift, including the doubled pole coefficient. */
    v->y1[k] = clamp(y, -32768, 32767);
    return v->y1[k];
}

static void rmk1_note_on(track_t *t, voice_t *v)
{
    rmk1_voice_t *V = rmk1_voice(t, v);
    memset(V, 0, sizeof(*V));
    V->hammer_env = 32767;
    V->env_stage = 1;
    V->env_q24 = 0;
    V->damper = 32767;
    V->noise = (int32_t)(0x6D2B79F5u ^ ((uint32_t)v->note * 0x9E3779B9u) ^ (uint32_t)(t - trk));
    V->gate = 1;
}

static void rmk1_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    rmk1_voice_t *V = rmk1_voice(t, v);
    const int16_t *p = t->p;
    int32_t ham = clamp(p[P_E4], 0, 127);
    int32_t dec = 96;
    int32_t tine = 96;
    int32_t tone_level = clamp(p[P_E5], 0, 127);
    int32_t tine_level = 80;
    int32_t pickup = clamp(p[P_E6], 0, 127);
    int32_t symmetry = 64;
    int32_t buzz = clamp(p[P_E7], 0, 127);
    int32_t i;
    if (n > CTL) n = CTL;
    if (!V->valid || V->inc_key != m->inc || V->decay_key != dec || V->tine_key != tine) {
        rmk1_coeff(V, m->inc, dec, tine);
        V->valid = 1;
    }
    if (V->gate && !v->gate) V->gate = 0;
    for (i = 0; i < (int32_t)n; ++i) {
        int32_t hammer, tone, tine_a, tine_b, raw, shaped, hp, nz;
        /* EP-MK1 hammer: cosine-shaped, quickly decaying excitation. */
        V->hammer_ph += 0x01000000u + ((uint32_t)ham << 17);
        hammer = sine_i(V->hammer_ph + 0x40000000u);
        if (V->hammer_env > 0) {
            V->hammer_env -= (V->hammer_env >> 5) + 96;
            if (V->hammer_env < 0) V->hammer_env = 0;
        }
        hammer = mulq15(hammer, V->hammer_env);
        hammer = mulq15(hammer, ham * 258);
        tone = rmk1_resonate(V, 0, hammer);
        tine_a = rmk1_resonate(V, 1, hammer);
        tine_b = rmk1_resonate(V, 2, hammer);
        /* Damper closes after key-up: the resonant bars decay naturally,
         * but are progressively damped instead of ringing indefinitely. */
        if (!V->gate) {
            V->damper = (V->damper * 32100) >> 15;
            for (uint32_t k = 0; k < RMK1_MODES; ++k) {
                V->y1[k] = mulq15(V->y1[k], 32100);
                V->y2[k] = mulq15(V->y2[k], 32100);
            }
            tone = mulq15(tone, V->damper);
            tine_a = mulq15(tine_a, V->damper);
            tine_b = mulq15(tine_b, V->damper);
        }
        raw = mulq15(tone, tone_level * 258)
            + mulq15(tine_a, tine_level * 258)
            + mulq15(tine_b, tine_level * 180);
        /* Pickup stage: a one-pole low-pass followed by the EP-MK1-style
         * asymmetric soft saturation and a high-pass component. */
        V->lp += (raw - V->lp) >> 4;
        hp = raw - (V->lp >> 1);
        shaped = softclip(clamp((hp * (128 + pickup)) >> 7, -98304, 98304));
        shaped += (int32_t)(((int64_t)(symmetry - 64) * shaped * shaped) >> 20);
        if (buzz) {
            nz = (int32_t)(noise32(&V->noise) >> 17) - 16384;
            shaped += (nz * buzz) >> 9;
        }
        out[i] += voice_amp(clamp(shaped, -32768, 32767), m, (uint32_t)i);
    }
}

/* Rhodes-owned ADSR. The editor's first page controls this envelope independently
 * of the common track envelope; the second page controls the physical tone. */
static int rmk1_done(track_t *t, voice_t *v)
{
    rmk1_voice_t *V = rmk1_voice(t, v);
    const int16_t *p = t->p;
    int32_t sustain = clamp(p[P_E2], 0, 127) << 17;
    if (v->stage == 4u) { V->env_q24 = 0; V->env_stage = 0u; return 1; }
    if (!v->gate && V->env_stage > 0u && V->env_stage < 3u)
        V->env_stage = 3u;
    switch (V->env_stage) {
    case 1:
        V->env_q24 += ENV_LIN[clamp(p[P_E0], 0, 127)];
        if (V->env_q24 >= (1 << 24)) {
            V->env_q24 = 1 << 24;
            V->env_stage = 2u;
        }
        break;
    case 2:
        V->env_q24 += mulq16(sustain - V->env_q24, ENV_EXP[clamp(p[P_E1], 0, 127)]);
        break;
    case 3:
        V->env_q24 -= mulq16(V->env_q24, ENV_EXP[clamp(p[P_E3], 0, 127)]);
        if (V->env_q24 < (1 << 12)) {
            V->env_q24 = 0;
            V->env_stage = 0u;
        }
        break;
    default:
        V->env_q24 = 0;
        V->env_stage = 0u;
        return 1;
    }
    return 0;
}
static int32_t rmk1_amp(track_t *t, voice_t *v, int32_t unused)
{
    rmk1_voice_t *V = rmk1_voice(t, v);
    (void)t; (void)unused;
    return mulq15(clamp(V->env_q24 >> 9, 0, 32767), (int32_t)v->vel * 258);
}

static const preset_t RMK1_PRESETS[] = {
    {"MK1 INIT", {16, 72, 104, 56, 78, 84, 88, 12}, {0, 70, 127, 48}, 0, 0},
    {"MK1 SOFT", {30, 88, 82, 72, 64, 48, 78, 4}, {0, 80, 127, 56}, 0, 0},
    {"MK1 BELL", {4, 52, 118, 38, 72, 112, 94, 22}, {0, 60, 127, 42}, 0, 0},
    {"MK1 TINE", {12, 66, 100, 48, 58, 110, 90, 8}, {0, 72, 127, 46}, 0, 0},
    {"MK1 DARK", {22, 96, 92, 84, 112, 42, 70, 2}, {0, 90, 127, 60}, 0, 0},
};

static const engine_t ENG_RHODES_MK1 = {
    .name = "EP-MK1",
    .page_title = {"ENVELOPE", "TONE"},
    .edit = {
        {"ATTACK", F_TIME, 0, 127, 16, 0, 0},
        {"DECAY", F_TIME, 0, 127, 72, 0, 0},
        {"SUSTAIN", F_PCT, 0, 127, 104, 0, 0},
        {"RELEASE", F_TIME, 0, 127, 56, 0, 0},
        {"HAMMER", F_PCT, 0, 127, 92, 0, 0},
        {"TONE", F_PCT, 0, 127, 78, 0, 0},
        {"PICKUP", F_PCT, 0, 127, 88, 0, 0},
        {"BUZZ", F_PCT, 0, 127, 12, 0, 0},
    },
    .presets = RMK1_PRESETS,
    .npresets = NELEM(RMK1_PRESETS),
    .poly = RMK1_POLY,
    .note_on = rmk1_note_on,
    .render = rmk1_render,
    .amp = rmk1_amp,
    .ownenv = 1,
    .done = rmk1_done,
    .knob = {P_E0, P_E1, P_E5, P_E6},
};
