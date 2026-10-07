# Silent mode

Sound off for the whole watch, light instead of sound. Checked on the
watch on 2026-10-06.

## Usage

- **Long ✱ on the clock screen** switches the sound off/on. A short beep
  confirms that the sound is on again.
- While silent the **bell blinks on the clock screens** (only there; in
  the ALARM entry the bell still shows the alarm shown).
- All sounds are muted: alarms, event reminders, the level beep, any
  module.
- Alarms **blink the backlight** instead: ½ s on with each beep, until a
  button is pressed or 30 s pass. With the sound on, the backlight blinks
  together with the beeps.
- While an alarm rings the bell blinks on any screen. The alarm takes over
  the backlight even if it was switched on with BL, so the blinking is
  always visible; afterwards the backlight is off and BL switches it on.
- After a reset the sound is on again.

## How it works

- `drivers/buzzer.c`: `buzzer_set_silent()` / `buzzer_is_silent()`.
  `buzzer_play()` plays nothing while silent; `buzzer_play_light()` (used
  by the alarms) switches the backlight on while the notes play and keeps
  their timing without sound while silent, so the light follows the beep
  rhythm. While silent the CPU can stay in LPM3 (no tone, no SMCLK).
- The clock module draws the bell for the clock screens
  (`clock_bell_symbol()`): blinking while silent, otherwise on while any
  alarm is on.
- `backlight_off()` in `modules/backlight.c` lets an alarm take the
  backlight over.
- Built in, no `make config` option.

## Long press fix

Found with this feature: the button driver reported a long press on every
20 Hz tick while the button was held, so a toggle on a long press flipped
back and forth. Now a long press is reported once per press;
`ports_button_repeat()` reports held buttons on every tick for the edit
mode's fast UP/DOWN.
