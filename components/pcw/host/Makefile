# Host build of the PCW core: make -C components/pcw/host
#   build/pcw_host <8256|8512> [frames] [out.ppm]   (see host_main.c)
# The Z80 core, the uPD765 and diskspace's CP/M counter are esp32emu's (the Z80's own test:
# make -C ../esp32emu/components/z80/test)
PCW       := ..
Z80       := ../../../../esp32emu/components/z80
EMUDBG    := ../../../../esp32emu/components/emudbg
FDC       := ../../../../esp32emu/components/upd765
SPACE     := ../../../../esp32emu/components/diskspace
BUILD     := build
CFLAGS    := -O2 -g -Wall -Wextra -Wno-unused-parameter -DZ80_HOST_HOOK \
             -I$(PCW)/include -I$(PCW) -I$(Z80)/include -I$(EMUDBG)/include -I$(FDC)/include -I$(SPACE)/include

PCW_SRCS  := $(wildcard $(PCW)/*.c)
PCW_OBJS  := $(patsubst $(PCW)/%.c,$(BUILD)/pcw/%.o,$(PCW_SRCS)) $(BUILD)/z80.o $(BUILD)/z80_dbg.o $(BUILD)/emudbg.o $(BUILD)/emudbg_posix.o $(BUILD)/upd765.o $(BUILD)/cpm.o

all: $(BUILD)/pcw_host

$(BUILD)/pcw_host: host_main.c $(PCW_OBJS)
	$(CC) $(CFLAGS) $^ -lm -lpthread -o $@

$(BUILD)/pcw/%.o: $(PCW)/%.c $(wildcard $(PCW)/*.h $(PCW)/include/*.h) $(Z80)/include/z80.h $(FDC)/include/upd765.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(Z80)/%.c $(Z80)/include/z80.h $(EMUDBG)/include/emudbg.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/%.o: $(EMUDBG)/%.c $(EMUDBG)/include/emudbg.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/upd765.o: $(FDC)/upd765.c $(FDC)/include/upd765.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/cpm.o: $(SPACE)/cpm.c $(SPACE)/include/diskspace.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean
