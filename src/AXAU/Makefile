
include ../rtsmakefile.def

#LDLIBS+= -lmosquitto

ARCH := $(shell uname -m)

.PHONY: save

BINS := eicroc 
#machine parser dam_test eicroc_old get_hit


all: $(BINS)

# also search here for sources:
vpath %.C ../ZCU106 ../ALEX

dam_test : dam_test.o dam_c.o rbv1.o

eicroc : eicroc.o eicroc_c.o dam_c.o regjson.o jparse.o rbv1.o zcu106lib.o alex_zcu.o

eicroc_arm : eicroc.o eicroc_c.o dam_c.o regjson.o jparse.o rbv1.o zcu106lib.o alex_zcu.o
	$(LINK.o) $^ -o $@

parser : parser.o

eicroc_old : eicroc_old.o dam_c.o rbv1.o 

get_hit : get_hit.o ../ZCU106/eicroc_decoder_c.o

depend:
	@$(MAKEDEPEND)

clean:
	@$(CLEAN) $(BINS)


save: /RTS/bin/eicroc

/RTS/bin/eicroc: eicroc 
	cp -a $< $@

save_arm:
	@if [ "$$(uname -m)" = "aarch64" ]; then \
		cp -a eicroc_arm /RTS/bin ; \
	else \
		cp -a eicroc /RTS/bin ; \
	fi

install:
	$(INSTALL) eicroc /RTS/bin


TARGET ?= petalinux@peta1
DEST ?= src/AXAU
PW ?= user

FILES := eicroc.C eicroc_c.C eicroc_c.h dam_c.C dam_c.h Makefile

# removed scp's -p
peta: $(FILES)
	@sshpass -p '$(PW)' scp  -o StrictHostKeyChecking=no $(FILES) $(TARGET):src/AXAU/
	@sshpass -p '$(PW)' scp  -o StrictHostKeyChecking=no ../ALEX/alex_zcu.C $(TARGET):src/ALEX/
	@sshpass -p '$(PW)' ssh $(TARGET) 'cd src/AXAU ; make eicroc ; make save'

# DO NOT DELETE

dam_c.o: ../LOG/rtsLog.h
dam_c.o: ../RESMEM/resmem.h
dam_c.o: dam_c.h
dam_test.o: ../LOG/rtsLog.h
dam_test.o: dam_c.h
eicroc.o: ../LOG/rtsLog.h
eicroc.o: ../AXAU/eicroc_c.h
eicroc_c.o: ../LOG/rtsLog.h
eicroc_c.o: ../AXAU/dam_c.h
eicroc_c.o: ../ZCU106/zcu106lib.h
eicroc_c.o: jparse.h
eicroc_c.o: regjson.h
eicroc_c.o: eicroc_c.h
eicroc_old.o: ../LOG/rtsLog.h
eicroc_old.o: dam_c.h
get_hit.o: ../LOG/rtsLog.h
get_hit.o: ../ZCU106/eicroc_decoder_c.h
jparse.o: jparse.h
parser.o: ../LOG/rtsLog.h
regjson.o: regjson.h
regjson.o: jparse.h
