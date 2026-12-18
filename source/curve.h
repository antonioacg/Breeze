#pragma once

#include <stdint.h>

#define FC_CURVE_MAX_POINTS 30
#define FC_TEMP_MIN_C 30
#define FC_TEMP_MAX_C 100
/* The console never runs the fan slower (its floor in the menus), so curve
 * points start here. */
#define FC_FAN_MIN_PCT 13
#define FC_DEFAULT_WEB_PORT 2878

/* ICC target used by the firmware's own curve (OnionHEN calls this the
 * automatic threshold). Writing it restores stock behavior. */

/* Past this temperature the controller is overridden regardless of points. */
#define FC_SAFETY_TEMP_C 88
#define FC_SAFETY_TARGET_C 33

/* Closed-loop target steering limits */
/* The ICC only adds fan while the temperature is above the target, so the
 * lowest target sets how much fan the curve can ask for at a given temp.
 * 33 C meant no extra fan at all at a 33 C idle; 20 C leaves room. */
#define FC_TARGET_MIN_C 20
#define FC_TARGET_MAX_C 90
#define FC_CTL_DEADBAND_PCT 2    /* fan over the curve by more -> less fan */
#define FC_CTL_DEADBAND_UP_PCT 2 /* fan under the curve by more -> more fan */
/* Fine steps (1/256 C): err% * 256 / DIV, clamped, then a short settle. */
#define FC_CTL_FINE_DIV 16
#define FC_CTL_FINE_MIN 8   /* ~0.03 C */
#define FC_CTL_FINE_MAX 512 /* 2 C */
#define FC_CTL_FINE_COOLDOWN_TICKS 3
/* Fan under the curve by this much with the target far above the temp: park
 * the target just above the temp. A no-op for the fan, but it undoes the
 * wind-up from an idle the console keeps louder than the curve (target up at
 * 88 C while gaming at 74 C, fan held at 23% with the curve at 27%). */
#define FC_CTL_PARK_PCT 3
/* A target this far over the temp is wound up, not steering: any shortfall
 * at all parks it (in game the curve sits 1-2% over the console's minimum,
 * which a 3% threshold never saw, so the fan read as stuck). */
#define FC_CTL_WOUND_C 4
/* Ticks (1 s) to hold after a target step before the next one: the ICC's
 * duty response lags a few seconds and the 7-sample median adds ~3 more, so
 * stepping sooner acts on a duty reading that predates the last step. */
#define FC_CTL_COOLDOWN_TICKS 5
/* Fan this far over the curve with the target at/below the temp triggers an
 * immediate jump of the target to just above the temp (see fan_loop). */
#define FC_CTL_ESCAPE_PCT 12
/* Raw temp this far under the EMA counts as a dip (loading screens drop the
 * CPU ~10-15 C for a second or two). After it ends, steps that lower the
 * target wait this many ticks for the ICC duty to recover on its own. */
#define FC_DIP_C 5
#define FC_DIP_HOLD_TICKS 10
/* Raw temp this far over the EMA counts as a fast rise (rise gate). */
#define FC_RISE_C 3

/* Steering: how the target is moved toward the curve. Classic steps it on
 * the duty error. Track sets it from the ICC's own channel-0 temperature:
 * the ICC integrates (its temp - target) at ~0.18-0.21 % of fan per s per C
 * (measured), so target = temp - gain * (desired - duty) moves the fan
 * toward the curve at that rate * gain * error per second, a first-order
 * follow of ~30 s at 0.18 C per %, whatever the load does. The ICC also
 * answers a move of its target at once, ~2.5 % of fan per C, but a move of
 * its own reading hardly at all: so the temperature term is averaged (its
 * reading scatters ~4.5 C under bursty load), and the gain keeps the fast
 * loop through that answer (gain * 2.5) under 1/2. */
#define FC_STEER_CLASSIC 0
#define FC_STEER_TRACK 1
#define FC_TRACK_GAIN_Q8 46 /* 0.18 C of target per % of fan short, 1/256 C */
#define FC_TRACK_AVG_DIV 5  /* each reading moves the average 1/5 of the way: ~10 s */
#define FC_TRACK_QUANT 64   /* targets rounded to 0.25 C */
#define FC_TRACK_HOLD 128   /* moves under 0.5 C aren't written (at gain 0.18: 2.8 points of fan short) */
#define FC_TRACK_STALE_TICKS 4 /* no channel-0 reading for this long: classic */

/* Web panel write token: hex chars, without the terminator. */
#define FC_TOKEN_LEN 32

typedef struct curve_point {
    int temp_c;  /* boundary */
    int fan_pct; /* desired fan duty at/above this boundary */
} curve_point;

#define FC_PRESET_NAME_MAX 40

typedef struct curve_config {
    int enabled;     /* custom curve active */
    int steering;    /* FC_STEER_CLASSIC or FC_STEER_TRACK */
    int web_enabled; /* embedded web panel */
    int web_port;
    int points_count;
    curve_point points[FC_CURVE_MAX_POINTS]; /* ascending by temp after sanitize */
    char token[FC_TOKEN_LEN + 1]; /* required on web panel POSTs */
    /* The active preset, the one an applied edit is saved into; "" for none. */
    char preset[FC_PRESET_NAME_MAX + 1];
} curve_config;

void fc_defaults(curve_config *c);

/* Clamp every field, sort points ascending, collapse duplicate boundaries. */
void fc_sanitize(curve_config *c);

/* Same point-level clamps for a bare count/array (used for presets). */
void fc_sanitize_points(int *count, curve_point *points);

/* Fan duty at a temperature, for sorted points with strictly increasing
 * temps: straight lines between the points, flat at the first/last point
 * outside their range. Integer math, truncated toward the left point; the
 * web panel and the Breeze app compute and draw the same values. */
int fc_eval_points(const curve_point *p, int n, int temp_c);

/* fc_eval_points with the config's points. */
int fc_evaluate(const curve_config *c, int temp_c);
