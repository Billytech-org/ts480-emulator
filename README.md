# TS-480 emulator (work in progress)

Runs the main-processor firmware of the Kenwood TS-480 (SAT and HX share one firmware) on an emulated
H8S/2338. Nothing from Kenwood is in this repository: you supply your own updater.

State: the firmware boots with a blank EEPROM, loads its DSP program over the host port and drives the
front panel over its serial link. A stand-in for the panel processor sends the main dial, the second knob
and the keys; the display is read back as fields (frequency, 8-character field, icon bytes). Model
SAT (100 W, tuner) or HX (200 W) is chosen by the two strap inputs the firmware reads. The PC (CAT) port
answers. There is no sound yet (the DSP is a stand-in) and the key letters are not yet tied to the names on
the real panel. Nothing here has been checked against a real radio.

    make -C engine                      # command-line engine (ts480emu IMAGE [-hx] < script)
    make -C engine wasm                 # browser engine, needs zig 0.13 (pip install ziglang==0.13.0)
    python3 build.py                    # dist/ts480-emulator-test.html: one offline file (engine test page)
    python3 tests/boot_test.py IMAGE.bin; python3 tests/panel_test.py IMAGE.bin; python3 tests/cat_test.py IMAGE.bin
    python3 tests/web_test.py UPDATER.zip     # headless Chromium, from file://
    TS480_ROMS=dir-with-your-images python3 tools/release_check.py   # before anything is published

IMAGE.bin is the 256 KB main image from your updater; `web/firmware.js` (importUpdater) finds it in
Kenwood's .zip or .exe, including the older LHA self-extracting .exe.
