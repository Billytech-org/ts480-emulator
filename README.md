# TS-480 emulator (work in progress)

Runs the main-processor firmware of the Kenwood TS-480 (SAT and HX share one firmware) on an emulated
H8S/2338. Nothing from Kenwood is in this repository: you supply your own updater.

State: the firmware boots with a blank EEPROM, loads its DSP program over the host port and sends the
front-panel processor its first frequency (14.000.00). No front panel, sound or browser page yet.
Nothing here has been checked against a real radio.

    make -C engine
    python3 tests/boot_test.py IMAGE.bin      # IMAGE.bin: the 256 KB main image from your updater
