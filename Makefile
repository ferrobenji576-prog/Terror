EE_BIN  = terror.elf
EE_OBJS = main.o physics.o
EE_LIBS = -lgskit -ldmakit -lpng -lz -lpad -ldraw -ldma -lgraph -lpacket -lkernel -lm
EE_INCS = -I.

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
