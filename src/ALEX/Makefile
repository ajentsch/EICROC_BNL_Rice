
include ../rtsmakefile.def

AXAU = ../AXAU

.PHONY: all save clean peta

all save clean peta:
	$(MAKE) -C $(AXAU) $@

# Leave stuff below
depend:
	@$(MAKEDEPEND)

# DO NOT DELETE

alex_zcu.o: ../LOG/rtsLog.h
alex_zcu.o: ../ZCU106/zcu106.h
alex_zcu.o: ../AXAU/eicroc_c.h
