# make            native command-line engine (needs a C compiler)
# make wasm       browser engine (needs zig 0.13: pip install ziglang==0.13.0)
ZIG=python3 -m ziglang
CFLAGS=-O2 -Wall -Wno-misleading-indentation -Wno-parentheses -Wno-unused-function -Wno-unused-variable
ts480emu: cli.c machine.c h8s.c c54x.c h8s.h machine.h c54x.h
	$(CC) $(CFLAGS) -o $@ cli.c machine.c h8s.c c54x.c -lm
clean:
	rm -f ts480emu engine.wasm dsp_run
.PHONY: clean
wasm: engine.wasm
engine.wasm: web.c machine.c h8s.c c54x.c h8s.h machine.h c54x.h
	$(ZIG) cc -target wasm32-wasi -mexec-model=reactor -DTS480_WEB $(CFLAGS) -flto -s -Wl,--export-memory -o $@ web.c machine.c h8s.c c54x.c
.PHONY: wasm

dsp_run: dsp_run.c c54x.c c54x.h
	$(CC) $(CFLAGS) -o $@ dsp_run.c c54x.c
