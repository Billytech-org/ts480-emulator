# make            native command-line engine (needs a C compiler)
CFLAGS=-O2 -Wall -Wno-misleading-indentation -Wno-parentheses -Wno-unused-function -Wno-unused-variable
ts480emu: cli.c machine.c h8s.c h8s.h machine.h
	$(CC) $(CFLAGS) -o $@ cli.c machine.c h8s.c
clean:
	rm -f ts480emu
.PHONY: clean
