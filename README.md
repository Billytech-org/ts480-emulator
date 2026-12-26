# TS-480 emulator (work in progress)

Runs the main-processor firmware of the Kenwood TS-480 (SAT and HX share one firmware) on an emulated
H8S/2338. Nothing from Kenwood is in this repository: you supply your own updater.

State: the firmware boots with a blank EEPROM, loads its DSP program over the host port and drives the
front panel over its serial link. Kenwood's own DSP program runs on our TMS320C54x core with the codec link
(12 kHz) and DMA modelled, so the receive filters work and you hear them (practice signal in, audio out).
The page draws the remote control panel from measured proportions (our own drawing, no logo) with eight
themes; main dial, MULTI knob, AF volume and the keys whose panel codes are known work. Model SAT (100 W,
tuner) or HX (200 W) is chosen by the two strap inputs the firmware reads. The PC (CAT) port answers.
The S-meter runs the firmware's own meter code: the level of the signal you feed in stands in for the
analogue meter voltage, and the emulator supplies the factory adjustment points a real radio keeps in its
EEPROM (ours, plausible values). An I/Q stream ({t:'iq'}) is turned into one sideband of audio first.
PTT (and CAT TX;) key the TS-480SAT in the firmware (transmit flag, meter); the HX does not key yet and
there is no transmit audio yet. 31 of the 34 keys, the MULTI/CH and RIT/XIT knobs and the IF SHIFT ring
are tied to their panel codes (provisional). Not yet: PF and MENU keys, SQL knob, transmit audio, HX
transmit. Nothing here has been checked against a real radio.

    make -C engine                      # command-line engine (ts480emu IMAGE [-hx] < script)
    make -C engine wasm                 # browser engine, needs zig 0.13 (pip install ziglang==0.13.0)
    python3 build.py                    # dist/ts480-emulator.html: one offline file (the emulator page)
    sh windows/build.sh; sh windows/test_wine.sh   # Windows installer (makensis 3, Pillow), checked under Wine
    python3 tests/boot_test.py IMAGE.bin; python3 tests/panel_test.py IMAGE.bin; python3 tests/cat_test.py IMAGE.bin
    python3 tests/web_test.py UPDATER.zip     # headless Chromium, from file://
    TS480_ROMS=dir-with-your-images python3 tools/release_check.py   # before anything is published

IMAGE.bin is the 256 KB main image from your updater; `web/firmware.js` (importUpdater) finds it in
Kenwood's .zip or .exe, including the older LHA self-extracting .exe.
