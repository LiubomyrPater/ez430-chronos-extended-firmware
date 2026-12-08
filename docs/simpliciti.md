# SimpliciTI (optional, not included)

The radio functions of the watch (RADIO menu) work over one of two
protocols, chosen in `make config`:

- **the radio flashing protocol** (default): part of this firmware, GPL;
- **TI's SimpliciTI** ("Over TI's SimpliciTI instead of the radio flashing
  protocol"): needed only for CLICK (the watch as a key remote for the
  computer) and for SYNC, INFO and RANGE over SimpliciTI.

## Why it is not in this repository

SimpliciTI is Texas Instruments' network stack. Its licence is TI's own,
not the GPL: it allows using, copying, modifying and distributing the
stack only embedded on a TI microcontroller or together with a TI radio
transceiver. That fits the watch (its CC430 is both), but the licence is
not compatible with the GPL under which this firmware is published, and
distributing the stack with it could go against TI's terms. This public
repository therefore does **not** include the stack. Whoever wants the
SimpliciTI protocol gets it themselves and keeps the resulting firmware
for their own use.

The default firmware contains no SimpliciTI code at all. Choosing
SimpliciTI in `make config` without the stack stops the build with
"SimpliciTI is not in simpliciti/".

## Using it anyway

1. Get the SimpliciTI 1.1 sources into a folder `simpliciti/` at the top
   of this repository, laid out as `simpliciti/Components/{bsp,mrfi,nwk,
   nwk_applications}` and `simpliciti/Applications/configuration`. TI
   offers SimpliciTI at <https://www.ti.com/tool/SIMPLICITI>; the
   openchronos projects used a port of it to the GNU compiler (CC430 end
   device, 868/915 MHz configuration), which the history of
   openchronos-ng-elf contains up to commit `f6780c7` (2016-02-21), so in
   a clone of this repository: `git checkout f6780c7^ -- simpliciti`.
   Check TI's licence before using it.
2. One change for the RANGE test (signal strength of the ping replies):
   in `simpliciti/Components/nwk/nwk_frame.c` add a global variable
   `int8_t nwk_last_rssi;` and in `nwk_retrieveFrame()`, where a frame for
   the requested port is copied out, store its RSSI for every frame, also
   without a connection:
   `nwk_last_rssi = fPtr->mrfiPkt.rxMetrics[MRFI_RX_METRICS_RSSI_OFS];`
   (the watch reads it in `drivers/rflink.h`). Without it the link fails
   with an undefined `nwk_last_rssi`.
3. `make config` → Radio functions → SimpliciTI, then `make`. The build
   picks the stack up when `simpliciti/Components/nwk/nwk.c` exists
   (`CMakeLists.txt`) and defines `READ_SR` for it, the only other change
   the stack needs for msp430-elf-gcc.

The computer side (`contrib/ChronosTool.py`) talks to the kit's USB
dongle with its stock firmware in both cases; nothing extra is needed
there.
