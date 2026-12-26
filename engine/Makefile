# make            native command-line engine (needs a C compiler)
# make wasm       browser engine (needs zig 0.13: pip install ziglang==0.13.0)
ZIG=python3 -m ziglang
CFLAGS=-O2 -Wall -Wno-misleading-indentation -Wno-parentheses -Wno-unused-function -Wno-unused-variable
ts480emu: cli.c machine.c h8s.c h8s.h machine.h
	$(CC) $(CFLAGS) -o $@ cli.c machine.c h8s.c
clean:
	rm -f ts480emu engine.wasm
.PHONY: clean
wasm: engine.wasm
engine.wasm: web.c machine.c h8s.c h8s.h machine.h
	$(ZIG) cc -target wasm32-wasi -mexec-model=reactor -DTS480_WEB $(CFLAGS) -flto -s -Wl,--export-memory -o $@ web.c machine.c h8s.c
.PHONY: wasm
