/* Implementation of the radio state machine. */
#include "radio.h"

#include "core/strings.h"

#include <string.h>

static uint32_t bandHome(BandId band, const BandPlanConfig *plan) {
  uint32_t lo = 0;
  uint32_t hi = 0;
  if (!bandLimits(band, plan, &lo, &hi)) {
    return 0;
  }
  /* The bottom of the band. Somewhere in the middle would be a guess about
   * what people listen to, and there is no measurement behind such a guess. */
  return lo;
}

/* The width a band starts on when it has none of its own stored. */
static uint16_t bandOwnBandwidth(BandId band) {
  /* Zero on FM is the tuner choosing the width itself, which is what an FM
   * band wants until told otherwise. There is no such mode on the AM side. */
  return bandModulation(band) == MODULATION_FM
             ? 0
             : (uint16_t)RADIO_AM_DEFAULT_BANDWIDTH_KHZ;
}

static void rememberBand(RadioSettings *s) {
  if (s->band >= BAND_COUNT) {
    return;
  }
  s->bandFreqKHz[s->band] = s->freqKHz;
  s->bandBandwidthKHz[s->band] = s->bandwidthKHz;
  s->bandStepKHz[s->band] = s->stepKHz;
}

/* The step `band` was left on, or its own default when it never was set or
 * the band plan no longer offers that step. */
static uint16_t keptStep(const RadioSettings *s, BandId band,
                         const BandPlanConfig *plan) {
  const uint16_t step = band < BAND_COUNT ? s->bandStepKHz[band] : 0;
  return bandStepAllowed(band, plan, step) ? step : bandDefaultStep(band, plan);
}

/*
 * Put the settings in order after the band has changed.
 *
 * The step size, the tuning mode and the bandwidth all mean different things
 * on different bands, so all three have to move with it. Leaving the
 * bandwidth alone is the worst of the three: FM's automatic setting is a
 * bandwidth of zero, and zero on the AM side is not a width at all, so the
 * tuner refuses it and the radio goes quiet.
 */
static void settleAfterBandChange(RadioSettings *s,
                                  const BandPlanConfig *plan) {
  /* Back to what this band was left set to, or to its own default when it has
   * never been set. The step belongs to a band the same way the frequency
   * does: 1 kHz steps chosen to pick between two crowded medium wave stations
   * are not what FM wants.
   *
   * It is checked against the band rather than trusted, because the band plan
   * can move under a stored value. A step that was legal before a medium wave
   * spacing change may not be one the band offers now. */
  s->stepKHz = keptStep(s, s->band, plan);

  /* The mode comes across with the radio rather than being looked up, since
   * it describes what the person at the knob is doing, not what is on air in
   * the band. The band still gets a veto: meter band stepping exists only on
   * shortwave, so leaving shortwave in it falls back to manual. There is
   * nothing to fall back to that is closer, and manual is the mode where the
   * knob does what the knob appears to do. */
  if (!radioTuneModeAllowed(s->tuneMode, s->band)) {
    s->tuneMode = TUNE_MODE_MANUAL;
  }

  /* The width. Carrying the old band's across is wrong each way: an FM
   * automatic setting of zero is not a width at all on the AM side, so the
   * tuner refuses it, and an AM width of 4 kHz on FM is a tenth of what the
   * signal needs, so the audio is muffled and stereo never locks.
   *
   * Going back to a fixed default instead is also wrong: a width chosen and
   * saved on medium wave would be thrown away by the next band change, while
   * the settings and the API both went on reporting it. So each band keeps
   * its own width, and it is checked against the band before it is used. */
  uint16_t width = s->band < BAND_COUNT ? s->bandBandwidthKHz[s->band] : 0;
  s->bandwidthKHz =
      bandBandwidthAllowed(s->band, width) ? width : bandOwnBandwidth(s->band);
}

const char *tuneModeName(TuneMode mode) {
  switch (mode) {
    case TUNE_MODE_MANUAL:
      return "Manual";
    case TUNE_MODE_AUTO:
      return "Auto";
    case TUNE_MODE_MEMORY:
      return "Presets";
    case TUNE_MODE_METER_BAND:
      return "Meter band";
    default:
      return "";
  }
}

/*
 * The same thing in the three or four letters a panel has room for.
 *
 * Separate from tuneModeName rather than reusing it, because those are mixed
 * case for the browser and one of them is "Meter band", which measures 66
 * pixels against a cell that holds 58. Capitals because on the panel these
 * sit in a cell with the other things the radio is set to, and those are all
 * capitals.
 */
const char *tuneModeShort(TuneMode mode) {
  /*
   * Three or four letters, because the cell this goes in is the narrow one.
   *
   * The wide cell holds stereo, the thing worth the room, and 35 pixels
   * holds AUTO at 29.8 and nothing longer: MANUAL is 47 and METER is 36.7.
   * Measured on the shipping font.
   */
  switch (mode) {
    case TUNE_MODE_MANUAL:
      return txt(STR_RADIO_TUNE_MANUAL);
    case TUNE_MODE_AUTO:
      return txt(STR_RADIO_TUNE_AUTO);
    case TUNE_MODE_MEMORY:
      return txt(STR_RADIO_TUNE_MEMORY);
    case TUNE_MODE_METER_BAND:
      return txt(STR_RADIO_TUNE_METER);
    default:
      return "";
  }
}

const char *radioErrorText(RadioError error) {
  switch (error) {
    case RADIO_OK:
      return "ok";
    case RADIO_ERR_BAND:
      return "not a band this radio has";
    case RADIO_ERR_FM_ONLY:
      return "that only works on FM";
    case RADIO_ERR_FREQUENCY:
      return "that frequency is in no band";
    case RADIO_ERR_STEP:
      return "that band does not offer that step";
    case RADIO_ERR_BANDWIDTH:
      return "that bandwidth is not allowed here";
    case RADIO_ERR_VOLUME:
      return "that volume is outside what the chip takes";
    case RADIO_ERR_RANGE:
      return "that value is outside what the setting takes";
    case RADIO_ERR_TUNE_MODE:
      return "that tuning mode is not available here";
    case RADIO_ERR_NO_CHANNEL:
      return "no stored channel to move to";
    case RADIO_ERR_CHANNEL_BAND:
      return "that channel is not on the band it says";
    case RADIO_ERR_BUSY:
      return "the radio was busy, nothing changed";
    case RADIO_ERR_TUNER:
      return "the tuner did not take it, and the radio is trying again";
    default:
      return "not a command";
  }
}

void radioDefaults(RadioSettings *settings, const BandPlanConfig *plan) {
  if (settings == NULL) {
    return;
  }
  memset(settings, 0, sizeof(*settings));
  settings->band = BAND_FM;
  settings->freqKHz = bandHome(BAND_FM, plan);
  settings->stepKHz = bandDefaultStep(BAND_FM, plan);
  settings->bandwidthKHz = 0; /* Let the tuner choose. */
  settings->volumeDb = 0;
  settings->muted = false;
  settings->tuneMode = TUNE_MODE_MANUAL;
  /* 50 us, which is right everywhere except the Americas. The driver writes
   * the same figure in its start up defaults, so a radio that is never told
   * otherwise sounds right rather than dull. */
  settings->deemphasisUs = 50;
}

/*
 * Whether a frequency lands on a channel of any step the band offers.
 */
static bool onAnyChannel(BandId band, const BandPlanConfig *plan,
                         uint32_t freqKHz) {
  size_t count = bandStepCount(band, plan);
  for (size_t i = 0; i < count; i++) {
    uint16_t step = bandStepAt(band, plan, i);
    if (step != 0 && bandNearestChannel(band, plan, freqKHz, step) == freqKHz) {
      return true;
    }
  }
  return false;
}

void radioPlanFromSettings(const Settings *settings, BandPlanConfig *out) {
  if (out == NULL) {
    return;
  }
  bandPlanDefaults(out);
  if (settings == NULL) {
    return;
  }
  if (settings->fmRegion < FM_REGION_COUNT) {
    out->fmRegion = (FmRegion)settings->fmRegion;
  }
  if (settings->mwSpacing <= (uint8_t)MW_SPACING_10K) {
    out->mwSpacing = (MwSpacing)settings->mwSpacing;
  }
}

void radioFromSettings(const Settings *settings, const BandPlanConfig *plan,
                       RadioSettings *out) {
  if (out == NULL || plan == NULL) {
    return;
  }
  radioDefaults(out, plan);
  if (settings == NULL) {
    return;
  }

  /* What each band was left set to, before the band is chosen, because
   * changing to a band is what reads these. Loading them afterwards would
   * leave the band the radio comes up on at its defaults while every other
   * band had its own settings, which is the confusing half of working. */
  for (size_t i = 0; i < BAND_COUNT; i++) {
    out->bandFreqKHz[i] = settings->bandFreqKHz[i];
    out->bandBandwidthKHz[i] = settings->bandBandwidthKHz[i];
    out->bandStepKHz[i] = settings->bandStepKHz[i];
  }
  out->tuneMode = settings->tuneMode < (uint8_t)TUNE_MODE_COUNT
                      ? (TuneMode)settings->tuneMode
                      : TUNE_MODE_MANUAL;

  /* The band first, then the frequency inside it, so the frequency is judged
   * against the band it belongs to.
   *
   * Settled directly rather than through a RADIO_SET_BAND command. That
   * command returns early when the radio is already on the band being asked
   * for, which is right in use and wrong here: radioDefaults leaves the
   * radio on FM, so a radio that comes up on FM would take that early return
   * and never pick up its stored step, width or mode. The symptom is mild
   * and permanent, an FM band that quietly ignores everything but its
   * frequency, and it also leaves what is stored disagreeing with what the
   * radio is set to from the first moment, which makes the automatic save
   * write once on every power cycle for nothing. */
  if (settings->startBand < BAND_COUNT) {
    out->band = (BandId)settings->startBand;
  }
  settleAfterBandChange(out, plan);
  /* Where this band was left, the same way RADIO_SET_BAND does it, and not
   * the bottom of the band. The stored frequency is applied below and
   * normally lands on the same place, but it can resolve to a different band
   * when the region or the medium wave spacing has moved under it, and that
   * is a band change, which puts this band away. Putting the bottom of the
   * band away is losing the station it was left on. */
  uint32_t home = out->band < BAND_COUNT ? out->bandFreqKHz[out->band] : 0;
  out->freqKHz = (home != 0 && bandContains(out->band, plan, home))
                     ? home
                     : bandHome(out->band, plan);
  if (settings->startFreqKHz != 0) {
    RadioCommand tune = {};
    tune.kind = RADIO_TUNE;
    /* Onto a channel, not merely inside the band. The two come apart when the
     * grid moves under a frequency stored earlier: 738 kHz is a real medium
     * wave channel at 9 kHz spacing and is not one at 10 kHz, and it is
     * inside the band either way. Coming up between channels is slightly off
     * every station until somebody moves it.
     *
     * Only when it is off every step the band offers. The small steps exist
     * so a station can be tuned off centre on purpose, against selective
     * fading on AM or a crowded FM band, and the step in use is not stored.
     * Snapping to the default step alone would quietly undo that: a medium
     * wave station left on 737 would come back on 738. */
    tune.freqKHz = settings->startFreqKHz;
    BandId band = out->band;
    if (bandForFrequency(plan, settings->startFreqKHz, &band) &&
        !onAnyChannel(band, plan, settings->startFreqKHz)) {
      tune.freqKHz = bandNearestChannel(band, plan, settings->startFreqKHz,
                                        bandDefaultStep(band, plan));
    }
    /* The frequency decides the band when the two disagree, because
     * radioApply moves to whichever band holds it. They are stored together
     * so they normally agree, and when a region change breaks that the
     * frequency is the more exact of the two. A frequency in no band at all
     * is refused and the band's own starting point is what is left. */
    radioApply(out, plan, &tune);
  }

  out->multipathSuppression = settings->fmMultipathSuppression != 0;
  out->equalizer = settings->fmEqualizer != 0;
  out->forcedMono = settings->fmForcedMono != 0;
  out->highCutStart = settings->fmHighCutStart;
  out->stereoBlendStart = settings->fmStereoBlendStart;
  out->stHiBlendStart = settings->fmStHiBlendStart;
  out->fmNoiseBlankerStart = settings->fmNoiseBlankerStart;
  out->amNoiseBlankerStart = settings->amNoiseBlankerStart;
  out->amHighCutStart = settings->amHighCutStart;
  out->lwHighCutStart = settings->lwHighCutStart;
  out->amSoftMuteStart = settings->amSoftMuteStart;
  out->lwSoftMuteStart = settings->lwSoftMuteStart;
  out->deemphasisUs = settings->fmDeemphasisUs;

  /* The single AM width that came before the per band ones, applied only to
   * a band that has none of its own.
   *
   * There has to be one owner. The per band array is it, and this is what a
   * blob written before that array existed carries instead. Writing it over
   * the array every time would make the old field quietly win, which is two
   * sources of truth for one value and the way they drift apart.
   *
   * It is written into the array as well, so from here on the array is the
   * only one being read. */
  if (bandModulation(out->band) != MODULATION_FM && out->band < BAND_COUNT &&
      out->bandBandwidthKHz[out->band] == 0 &&
      bandBandwidthAllowed(out->band, settings->amBandwidthKHz)) {
    out->bandwidthKHz = settings->amBandwidthKHz;
    out->bandBandwidthKHz[out->band] = settings->amBandwidthKHz;
  }
}

void radioToSettings(const RadioSettings *radio, Settings *settings) {
  if (radio == NULL || settings == NULL) {
    return;
  }
  settings->startBand = (uint8_t)radio->band;
  settings->startFreqKHz = radio->freqKHz;

  /* What each band was left set to. The band the radio is on right now has
   * not been put away yet, because that only happens when it is left, so its
   * live values are written in here rather than the stale ones from the last
   * time it was left. */
  for (size_t i = 0; i < BAND_COUNT; i++) {
    settings->bandFreqKHz[i] = radio->bandFreqKHz[i];
    settings->bandBandwidthKHz[i] = radio->bandBandwidthKHz[i];
    settings->bandStepKHz[i] = radio->bandStepKHz[i];
  }
  settings->tuneMode = (uint8_t)radio->tuneMode;
  if (radio->band < BAND_COUNT) {
    settings->bandFreqKHz[radio->band] = radio->freqKHz;
    settings->bandBandwidthKHz[radio->band] = radio->bandwidthKHz;
    settings->bandStepKHz[radio->band] = radio->stepKHz;
  }
  /* Kept for the one mode where the knob is not the volume. Clamped to what
   * the knob itself can ask for, because that is the range it is compared
   * against when the mode changes back. */
  settings->startVolumeDb = radio->volumeDb > 0 ? 0
                            : radio->volumeDb < RADIO_VOLUME_MIN
                                ? RADIO_VOLUME_MIN
                                : radio->volumeDb;
  settings->fmMultipathSuppression = radio->multipathSuppression ? 1 : 0;
  settings->fmEqualizer = radio->equalizer ? 1 : 0;
  settings->fmForcedMono = radio->forcedMono ? 1 : 0;
  settings->fmHighCutStart = radio->highCutStart;
  settings->fmStereoBlendStart = radio->stereoBlendStart;
  settings->fmStHiBlendStart = radio->stHiBlendStart;
  settings->fmNoiseBlankerStart = radio->fmNoiseBlankerStart;
  settings->amNoiseBlankerStart = radio->amNoiseBlankerStart;
  settings->amHighCutStart = radio->amHighCutStart;
  settings->lwHighCutStart = radio->lwHighCutStart;
  settings->amSoftMuteStart = radio->amSoftMuteStart;
  settings->lwSoftMuteStart = radio->lwSoftMuteStart;
  settings->fmDeemphasisUs = radio->deemphasisUs;
  /* The AM width, only when it was read off an AM band. On FM the width is
   * the tuner's own choice and 0 means adaptive, which is not a width any AM
   * band would take. */
  if (bandModulation(radio->band) != MODULATION_FM &&
      radio->bandwidthKHz != 0) {
    settings->amBandwidthKHz = (uint8_t)radio->bandwidthKHz;
  }
}

bool radioTuneModeAllowed(TuneMode mode, BandId band) {
  if (mode >= TUNE_MODE_COUNT) {
    return false;
  }
  if (mode == TUNE_MODE_METER_BAND) {
    return band == BAND_SW;
  }
  return true;
}

/* One channel from `freq`. The Meter band mode keeps to the metre bands and
 * every other mode walks the whole band. */
static uint32_t channelAfter(const RadioSettings *s, const BandPlanConfig *plan,
                             uint32_t freq, bool up) {
  if (s->tuneMode == TUNE_MODE_METER_BAND && s->band == BAND_SW) {
    return up ? swMeterStepUp(freq, s->stepKHz)
              : swMeterStepDown(freq, s->stepKHz);
  }
  return up ? bandStepUp(s->band, plan, freq, s->stepKHz)
            : bandStepDown(s->band, plan, freq, s->stepKHz);
}

static uint32_t stepBy(const RadioSettings *s, const BandPlanConfig *plan,
                       int16_t steps) {
  uint32_t freq = s->freqKHz;
  /* Widened on purpose: negating INT16_MIN overflows, and the loop then never
   * runs, so the command is silently ignored rather than refused. */
  int32_t remaining = steps < 0 ? -(int32_t)steps : (int32_t)steps;
  bool up = steps > 0;

  for (int32_t i = 0; i < remaining; i++) {
    freq = channelAfter(s, plan, freq, up);
  }
  return freq;
}

uint32_t radioChannelNext(const RadioSettings *s, const BandPlanConfig *plan,
                          bool up) {
  return s == NULL ? 0 : channelAfter(s, plan, s->freqKHz, up);
}

uint32_t radioChannelsRound(const RadioSettings *s,
                            const BandPlanConfig *plan) {
  if (s == NULL || s->stepKHz == 0) {
    return 0;
  }
  if (s->tuneMode == TUNE_MODE_METER_BAND && s->band == BAND_SW) {
    return swMeterChannels(s->stepKHz);
  }
  uint32_t lo = 0;
  uint32_t hi = 0;
  if (!bandLimits(s->band, plan, &lo, &hi)) {
    return 0;
  }
  return (hi - lo) / s->stepKHz + 1;
}

uint16_t radioBandStep(const RadioSettings *s, BandId band,
                       const BandPlanConfig *plan) {
  if (s == NULL || plan == NULL || band >= BAND_COUNT) {
    return 0;
  }
  return band == s->band ? s->stepKHz : keptStep(s, band, plan);
}

uint16_t radioBandWidth(const RadioSettings *s, BandId band) {
  if (s == NULL || band >= BAND_COUNT) {
    return 0;
  }
  if (band == s->band) {
    return s->bandwidthKHz;
  }
  /* What settleAfterBandChange gives the band when it is tuned next. */
  const uint16_t width = s->bandBandwidthKHz[band];
  return bandBandwidthAllowed(band, width) ? width : bandOwnBandwidth(band);
}

RadioError radioApply(RadioSettings *settings, const BandPlanConfig *plan,
                      const RadioCommand *command) {
  if (settings == NULL || command == NULL) {
    return RADIO_ERR_UNKNOWN;
  }

  switch (command->kind) {
    case RADIO_TUNE: {
      BandId band;
      if (!bandForFrequency(plan, command->freqKHz, &band)) {
        return RADIO_ERR_FREQUENCY;
      }
      /* Refused here and not left to the tuner. A frequency taken into the
       * settings that the tuner then refuses is shown on the screen while the
       * tuner stays where it was, and the push is sent again on every round. */
      if (!bandTunerReaches(band, command->freqKHz)) {
        return RADIO_ERR_FREQUENCY;
      }
      /* Tuning across a band edge changes band, and the step size has to
       * come with it or the next turn of the knob moves by something the new
       * band does not offer. */
      if (band != settings->band) {
        /* And the band being left has to be put away, exactly as it is when
         * the BAND button moves off it. Typing a frequency on the keypad is
         * the usual way to leave a band, so anything remembered only on the
         * button path is lost on the most common route out. The whole band
         * goes, not only the dial: the width, the step and the mode belong
         * to it just as much. */
        rememberBand(settings);
        settings->band = band;
        settleAfterBandChange(settings, plan);
      }
      settings->freqKHz = command->freqKHz;
      return RADIO_OK;
    }

    case RADIO_TUNE_IN_BAND:
      if (!bandContains(settings->band, plan, command->freqKHz) ||
          !bandTunerReaches(settings->band, command->freqKHz)) {
        return RADIO_ERR_FREQUENCY;
      }
      settings->freqKHz = command->freqKHz;
      return RADIO_OK;

    case RADIO_STEP:
      if (command->steps == 0) {
        return RADIO_OK;
      }
      settings->freqKHz = stepBy(settings, plan, command->steps);
      return RADIO_OK;

    case RADIO_SET_BAND: {
      uint32_t lo = 0;
      uint32_t hi = 0;
      if (!bandLimits(command->band, plan, &lo, &hi)) {
        return RADIO_ERR_BAND;
      }
      if (command->band == settings->band) {
        /* Already there. Doing the work anyway would throw away where the
         * band was left and go back to the bottom of it. */
        return RADIO_OK;
      }

      /* Remember how this band was left before leaving it. */
      rememberBand(settings);

      settings->band = command->band;
      uint32_t back = settings->bandFreqKHz[command->band];
      /* Clamped, because the band edges can move when the region or the
       * medium wave spacing changes, and a remembered frequency from before
       * that change can now be outside the band. */
      settings->freqKHz = (back != 0 && bandContains(command->band, plan, back))
                              ? back
                              : bandHome(command->band, plan);
      settleAfterBandChange(settings, plan);
      return RADIO_OK;
    }

    case RADIO_SET_STEP:
      if (!bandStepAllowed(settings->band, plan, command->stepKHz)) {
        return RADIO_ERR_STEP;
      }
      settings->stepKHz = command->stepKHz;
      return RADIO_OK;

    case RADIO_SET_BAND_STEP:
      if (command->band >= BAND_COUNT) {
        return RADIO_ERR_BAND;
      }
      if (!bandStepAllowed(command->band, plan, command->stepKHz)) {
        return RADIO_ERR_STEP;
      }
      settings->bandStepKHz[command->band] = command->stepKHz;
      if (command->band == settings->band) {
        settings->stepKHz = command->stepKHz;
      }
      return RADIO_OK;

    case RADIO_SET_BAND_BANDWIDTH:
      if (command->band >= BAND_COUNT) {
        return RADIO_ERR_BAND;
      }
      if (!bandBandwidthAllowed(command->band, command->bandwidthKHz)) {
        return RADIO_ERR_BANDWIDTH;
      }
      settings->bandBandwidthKHz[command->band] = command->bandwidthKHz;
      if (command->band == settings->band) {
        settings->bandwidthKHz = command->bandwidthKHz;
      }
      return RADIO_OK;

    case RADIO_SET_BANDWIDTH:
      /* It has to be one the band actually offers. A width from the other
       * side's list is not a near miss: 4 kHz on FM pins the filter far
       * narrower than a station, and the radio then reports no pilot and no
       * signal and reads as one with no aerial.
       *
       * Zero is the FM automatic setting, and it is in the FM list and not
       * in the AM one, so it is refused on AM by the same check. */
      if (!bandBandwidthAllowed(settings->band, command->bandwidthKHz)) {
        return RADIO_ERR_BANDWIDTH;
      }
      settings->bandwidthKHz = command->bandwidthKHz;
      return RADIO_OK;

    case RADIO_SET_DX_BANDWIDTH:
      /* A width from the FM list, never the automatic 0, which here means
       * DX mode is off. Refused on AM, where DX mode has nothing to do. */
      if (command->bandwidthKHz != 0 &&
          (bandModulation(settings->band) != MODULATION_FM ||
           !bandBandwidthAllowed(settings->band, command->bandwidthKHz))) {
        return RADIO_ERR_BANDWIDTH;
      }
      settings->dxBandwidthKHz = command->bandwidthKHz;
      return RADIO_OK;

    case RADIO_SET_VOLUME:
      if (command->volumeDb < RADIO_VOLUME_MIN ||
          command->volumeDb > RADIO_VOLUME_MAX) {
        return RADIO_ERR_VOLUME;
      }
      settings->volumeDb = command->volumeDb;
      return RADIO_OK;

    case RADIO_SET_MUTE:
      settings->muted = command->muted;
      return RADIO_OK;

    case RADIO_CYCLE_BAND: {
      RadioCommand next = *command;
      next.kind = RADIO_SET_BAND;
      next.band = (BandId)((settings->band + 1) % BAND_COUNT);
      return radioApply(settings, plan, &next);
    }

    case RADIO_CYCLE_BANDWIDTH: {
      RadioCommand next = *command;
      next.kind = RADIO_SET_BANDWIDTH;
      next.bandwidthKHz =
          bandBandwidthNext(settings->band, settings->bandwidthKHz);
      return radioApply(settings, plan, &next);
    }

    case RADIO_CYCLE_TUNE_MODE: {
      /* Skip the modes this band does not offer, so the button always does
       * something. Meter band is shortwave only, and without this the cycle
       * sticks on the mode before it everywhere else. */
      TuneMode next = settings->tuneMode;
      for (int i = 0; i < TUNE_MODE_COUNT; i++) {
        next = (TuneMode)((next + 1) % TUNE_MODE_COUNT);
        if (radioTuneModeAllowed(next, settings->band)) {
          break;
        }
      }
      settings->tuneMode = next;
      return RADIO_OK;
    }

    case RADIO_TOGGLE_MUTE:
      settings->muted = !settings->muted;
      return RADIO_OK;

    case RADIO_CYCLE_FM_FEATURES: {
      if (bandModulation(settings->band) != MODULATION_FM) {
        return RADIO_ERR_FM_ONLY;
      }
      /* Counted as a two bit number, iMS in the low bit and EQ in the high
       * one, so the four combinations come round in a fixed order and the
       * button always moves to a different one. */
      uint8_t state = (uint8_t)((settings->multipathSuppression ? 1 : 0) |
                                (settings->equalizer ? 2 : 0));
      state = (uint8_t)((state + 1) & 3);
      settings->multipathSuppression = (state & 1) != 0;
      settings->equalizer = (state & 2) != 0;
      return RADIO_OK;
    }

    case RADIO_SET_WEAK_SIGNAL:
      if (bandModulation(settings->band) != MODULATION_FM) {
        return RADIO_ERR_FM_ONLY;
      }
      /* Checked here rather than only in the caller that happens to exist
       * today, the same as the blankers below. Each is a level in dBuV: 0 to
       * switch it off, or 20 to 60. Below 20 the mechanism starts at a level
       * no signal reaches, so it is on and does nothing. */
      for (int i = 0; i < 3; i++) {
        if ((command->members & RADIO_MEMBER(i)) != 0 &&
            command->weak[i] != 0 &&
            (command->weak[i] < 20 || command->weak[i] > 60)) {
          return RADIO_ERR_RANGE;
        }
      }
      {
        uint8_t *const to[3] = {&settings->highCutStart,
                                &settings->stereoBlendStart,
                                &settings->stHiBlendStart};
        for (int i = 0; i < 3; i++) {
          if ((command->members & RADIO_MEMBER(i)) != 0) {
            *to[i] = command->weak[i];
          }
        }
      }
      return RADIO_OK;

    case RADIO_SET_NOISE_BLANKER:
      /* Both bands, and settable from either, because the AM one is the
       * useful half and refusing it while on FM would be awkward for no
       * reason.
       *
       * The range is checked here rather than only in the caller that
       * happens to exist today. These are percentages: 0 for off, and 50 to
       * 150 usable. Between the two is neither, and a value there switches
       * the blanker on to do nothing. */
      for (int i = 0; i < 2; i++) {
        if ((command->members & RADIO_MEMBER(i)) != 0 &&
            command->blanker[i] != 0 &&
            (command->blanker[i] < 50 || command->blanker[i] > 150)) {
          return RADIO_ERR_RANGE;
        }
      }
      if ((command->members & RADIO_MEMBER(0)) != 0) {
        settings->amNoiseBlankerStart = command->blanker[0];
      }
      if ((command->members & RADIO_MEMBER(1)) != 0) {
        settings->fmNoiseBlankerStart = command->blanker[1];
      }
      return RADIO_OK;

    case RADIO_SET_AM_WEAK_SIGNAL:
      /* The same ranges settingsValid holds the stored copy to, checked here
       * so a value the save would refuse never reaches the struct. */
      for (int i = 0; i < 2; i++) {
        if ((command->members & RADIO_MEMBER(i)) != 0 &&
            command->amWeak[i] != 0 &&
            (command->amWeak[i] < 20 || command->amWeak[i] > 60)) {
          return RADIO_ERR_RANGE;
        }
        if ((command->members & RADIO_MEMBER(2 + i)) != 0 &&
            command->amWeak[2 + i] > 50) {
          return RADIO_ERR_RANGE;
        }
      }
      {
        uint8_t *const to[4] = {
            &settings->amHighCutStart, &settings->lwHighCutStart,
            &settings->amSoftMuteStart, &settings->lwSoftMuteStart};
        for (int i = 0; i < 4; i++) {
          if ((command->members & RADIO_MEMBER(i)) != 0) {
            *to[i] = command->amWeak[i];
          }
        }
      }
      return RADIO_OK;

    case RADIO_CUE:
    case RADIO_BEEP:
      /* Nothing to apply, the same as a seek. A tone is something the radio
       * does for a moment, not a state this struct can hold. */
      return RADIO_OK;

    case RADIO_SEEK:
      /* Nothing to apply. Seeking is not a state this struct can hold: it is
       * something the radio does over the next few seconds, so the task owns
       * it. Accepted here so that a caller posting it is told the radio took
       * the command, which it did. */
      return RADIO_OK;

    case RADIO_RECALL:
      /* Nothing to apply either. The channel list is not in this struct, so
       * the task reads the slot and turns it into a tune. */
      return RADIO_OK;

    case RADIO_SET_DEEMPHASIS:
      /* Settable from either side, like the blankers. It only reaches the
       * chip on FM, but refusing it on AM would mean a person has to change
       * band before they can set a thing that belongs to their country.
       *
       * Only the two real standards and off. Anything else is a guess, and
       * the chip would take it and quietly sound wrong. */
      if (command->deemphasisUs != 0 && command->deemphasisUs != 50 &&
          command->deemphasisUs != 75) {
        return RADIO_ERR_RANGE;
      }
      settings->deemphasisUs = command->deemphasisUs;
      return RADIO_OK;

    case RADIO_SET_MPH_SUPPRESSION:
    case RADIO_SET_EQUALIZER:
    case RADIO_SET_MONO:
      /* All three are FM ideas. The chip has nowhere to put them on the AM
       * side, so asking there is a mistake worth reporting rather than a
       * write that quietly goes nowhere. */
      if (bandModulation(settings->band) != MODULATION_FM) {
        return RADIO_ERR_FM_ONLY;
      }
      if (command->kind == RADIO_SET_MPH_SUPPRESSION) {
        settings->multipathSuppression = command->on;
      } else if (command->kind == RADIO_SET_EQUALIZER) {
        settings->equalizer = command->on;
      } else {
        settings->forcedMono = command->on;
      }
      return RADIO_OK;

    case RADIO_SET_TUNE_MODE:
      if (!radioTuneModeAllowed(command->tuneMode, settings->band)) {
        return RADIO_ERR_TUNE_MODE;
      }
      settings->tuneMode = command->tuneMode;
      return RADIO_OK;

    default:
      return RADIO_ERR_UNKNOWN;
  }
}

int8_t radioFadeVolume(int8_t targetDb, uint32_t elapsedMs,
                       uint16_t durationMs) {
  if (durationMs == 0 || elapsedMs >= durationMs) {
    return targetDb;
  }

  /* From a fixed depth below the target up to it, in a straight line.
   * Straight is right here: the volume is already in dB, so a straight line
   * in dB is a curve to the ear, which is the shape a fade wants. */
  int32_t from = (int32_t)targetDb - RADIO_FADE_DEPTH_DB;
  if (from < RADIO_VOLUME_MIN) {
    from = RADIO_VOLUME_MIN;
  }

  int32_t span = (int32_t)targetDb - from;
  int32_t along = (span * (int32_t)elapsedMs) / durationMs;
  int32_t now = from + along;

  if (now > targetDb) {
    now = targetDb;
  }
  if (now < RADIO_VOLUME_MIN) {
    now = RADIO_VOLUME_MIN;
  }
  return (int8_t)now;
}

uint32_t radioFadeElapsedAt(int8_t targetDb, int8_t nowDb,
                            uint16_t durationMs) {
  if (durationMs == 0) {
    return 0;
  }
  /* The same floor and the same straight line radioFadeVolume uses, read the
   * other way round. */
  int32_t from = (int32_t)targetDb - RADIO_FADE_DEPTH_DB;
  if (from < RADIO_VOLUME_MIN) {
    from = RADIO_VOLUME_MIN;
  }
  int32_t span = (int32_t)targetDb - from;
  if (span <= 0) {
    return durationMs;
  }
  int32_t along = (int32_t)nowDb - from;
  if (along <= 0) {
    return 0;
  }
  if (along >= span) {
    return durationMs;
  }
  /* Rounded up, not down. radioFadeVolume truncates on the way out, so
   * truncating here as well would answer with a moment slightly earlier than
   * the one asked about, and a caller starting a fade there would step the
   * volume down a dB before walking it up. Rounding up guarantees the fade
   * at this moment is at least the volume given. */
  return (uint32_t)((along * (int32_t)durationMs + span - 1) / span);
}

int8_t radioRampVolume(int8_t fromDb, int8_t toDb, uint32_t elapsedMs,
                       uint16_t durationMs) {
  if (durationMs == 0 || elapsedMs >= durationMs) {
    return toDb;
  }
  int32_t along =
      ((int32_t)toDb - fromDb) * (int32_t)elapsedMs / (int32_t)durationMs;
  return (int8_t)(fromDb + along);
}

int8_t radioDuckVolume(int8_t fromDb, uint32_t elapsedMs, uint16_t durationMs) {
  if (durationMs == 0 || elapsedMs >= durationMs) {
    return RADIO_VOLUME_MIN;
  }

  /* Straight down in dB, for the same reason the fade up is straight: the
   * scale is already logarithmic, so a straight line here is a curve to the
   * ear. */
  int32_t span = (int32_t)fromDb - RADIO_VOLUME_MIN;
  int32_t along = (span * (int32_t)elapsedMs) / durationMs;
  int32_t now = (int32_t)fromDb - along;

  if (now > fromDb) {
    now = fromDb;
  }
  if (now < RADIO_VOLUME_MIN) {
    now = RADIO_VOLUME_MIN;
  }
  return (int8_t)now;
}

RadioPush radioPushNeeded(const RadioSettings *from, const RadioSettings *to) {
  RadioPush push;
  push.retune = true;
  push.bandwidth = true;
  push.volume = true;
  push.mute = true;
  push.features = true;
  if (from == NULL || to == NULL) {
    return push;
  }

  push.retune = from->band != to->band || from->freqKHz != to->freqKHz;
  /* A band change chooses a new bandwidth for the new band, so the width goes
   * with a retune whether or not the number happens to differ. */
  push.bandwidth = push.retune || from->bandwidthKHz != to->bandwidthKHz;
  /* The volume goes again when the band changes from FM to AM or back.
   *
   * Not because the number moved. Crossing between the two sides makes the
   * driver put the chip into its active mode again, and whether that resets
   * the output gain is not something the datasheet settles. Re-sending it
   * costs one write on a band change and removes the question. */
  bool sideChanged = bandModulation(from->band) != bandModulation(to->band);
  push.volume = sideChanged || from->volumeDb != to->volumeDb;
  push.mute = from->muted != to->muted;
  /* The reception features go together: the FM ones, the blankers and the
   * AM weak signal levels. A band change loses them, so a retune re-sends
   * them, and on AM the retune is also where LW and MW pick their own
   * weak signal values. */
  push.features =
      push.retune || from->multipathSuppression != to->multipathSuppression ||
      from->equalizer != to->equalizer || from->forcedMono != to->forcedMono ||
      from->highCutStart != to->highCutStart ||
      from->stereoBlendStart != to->stereoBlendStart ||
      from->stHiBlendStart != to->stHiBlendStart ||
      from->amNoiseBlankerStart != to->amNoiseBlankerStart ||
      from->fmNoiseBlankerStart != to->fmNoiseBlankerStart ||
      from->amHighCutStart != to->amHighCutStart ||
      from->lwHighCutStart != to->lwHighCutStart ||
      from->amSoftMuteStart != to->amSoftMuteStart ||
      from->lwSoftMuteStart != to->lwSoftMuteStart ||
      from->deemphasisUs != to->deemphasisUs;
  return push;
}

bool radioNeedsRetune(const RadioSettings *a, const RadioSettings *b) {
  /* The step size and the tuning mode never reach the chip. They decide what
   * the next command will be, not what the tuner is doing now. */
  RadioPush push = radioPushNeeded(a, b);
  return push.retune || push.bandwidth || push.volume || push.mute ||
         push.features;
}

AmWeakSignal radioAmWeakSignal(const RadioSettings *s) {
  AmWeakSignal w;
  if (s->band == BAND_LW) {
    w.highCutStart = s->lwHighCutStart;
    w.softMuteStart = s->lwSoftMuteStart;
    w.softMuteSlope = 30;
  } else {
    w.highCutStart = s->amHighCutStart;
    w.softMuteStart = s->amSoftMuteStart;
    w.softMuteSlope = 25;
  }
  return w;
}

bool radioDxWidthInForce(const RadioSettings *s) {
  return s != NULL && s->dxBandwidthKHz != 0 &&
         bandModulation(s->band) == MODULATION_FM;
}

TuneMode radioKnobMode(const RadioSettings *s) {
  if (s == NULL || radioDxWidthInForce(s)) {
    return TUNE_MODE_MANUAL;
  }
  /* The knob seeks in Meter band mode too. The seek keeps to the metre bands
   * because the walk asks radioChannelNext, which reads the mode itself. */
  return s->tuneMode == TUNE_MODE_METER_BAND ? TUNE_MODE_AUTO : s->tuneMode;
}

uint16_t radioTunerBandwidth(const RadioSettings *s) {
  if (s == NULL) {
    return 0;
  }
  return radioDxWidthInForce(s) ? s->dxBandwidthKHz : s->bandwidthKHz;
}
