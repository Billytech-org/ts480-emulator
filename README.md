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
PTT (and CAT TX;) key both models in the firmware (transmit flag, meter); the HX needs two supply
readings that agree, which the emulator supplies (our values). Transmit audio: the worker takes
{t:'mic', pcm} into the DSP's mic input and sends {t:'txaudio', pcm} (12 kHz) while keyed; the firmware's
DSP program applies its own mic gain and transmit filter. The power meter follows the transmit level
(adjustment points ours); MTR shows ALC, COMP or SWR as text in transmit (ALC drive ours). SWR is the
firmware's own sum from forward and reflected readings; the antenna is ours: the page's Antenna select (SWR 1.0 to 5) sends {t:'swr', v}, default 1.0; readings saturate near SWR 4.5. All 34 keys
(MENU, PF included), the MULTI/CH and RIT/XIT knobs, the AF/SQL pots and the IF SHIFT ring are tied to
their panel codes (provisional; the keys' short and long functions match the manual's PF function list).
The squelch closes and opens on Kenwood's own decision (speaker mute ours). While the menu is open the face
shows the menu number, the value and a short label of our own (the firmware sends no menu text). Nothing here has been checked
against a real radio.

    make -C engine                      # command-line engine (ts480emu IMAGE [-hx] < script)
    make -C engine wasm                 # browser engine, needs zig 0.13 (pip install ziglang==0.13.0)
    python3 build.py                    # dist/ts480-emulator.html: one offline file (the emulator page)
    sh windows/build.sh; sh windows/test_wine.sh   # Windows installer (makensis 3, Pillow), checked under Wine
    python3 tests/boot_test.py IMAGE.bin; python3 tests/panel_test.py IMAGE.bin; python3 tests/cat_test.py IMAGE.bin
    python3 tests/web_test.py UPDATER.zip     # headless Chromium, from file://
    H8300_AS=.. H8300_OBJCOPY=.. H8300_RUN=.. python3 tests/h8s_diff.py [SEED] [N]   # our H8S core vs the GNU simulator (GPL, run only, not shipped); 248 forms, N = 1
    python3 tools/cat_table.py IMAGE.bin [-hx]   # PC-port command table: reads, read/write by read-back, set-only
    printf 'pcmap on\nrun 5\npcmap map.bin\n' | engine/ts480emu IMAGE.bin   # coverage: one byte per ROM halfword, 1 = an instruction started there
    TS480_ROMS=dir-with-your-images python3 tools/release_check.py   # before anything is published

IMAGE.bin is the 256 KB main image from your updater; `web/firmware.js` (importUpdater) finds it in
Kenwood's .zip or .exe, including the older LHA self-extracting .exe.
