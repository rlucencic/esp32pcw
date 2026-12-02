# Amstrad PCW 8256, 8512, 9256, 9512 (platform independent; host build in host/)
idf_component_register(SRCS "pcw.c"
                            "video.c"
                            "sound.c"
                            "input.c"
                            "disk.c"
                            "daisy.c"
                            "matrix.c"
                       INCLUDE_DIRS "include"
                       PRIV_INCLUDE_DIRS "."
                       REQUIRES z80 upd765
                       PRIV_REQUIRES diskspace emudbg)

# Runs in the emulation loop. Jump tables for the switches (the IDF turns
# them off for code that may run with the flash cache disabled; the
# emulation task never does: flash writes stall it)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -fjump-tables -ftree-switch-conversion)
