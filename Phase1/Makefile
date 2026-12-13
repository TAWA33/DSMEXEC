
export CC = gcc
CLINKER	= $(CC)
export TOPDIR = $(CURDIR)
export CFLAGS = -D_GNU_SOURCE -DREENTRANT -Wunused -Wall -Werror -Wvla -Og -g 
export OPTFLAGS  = -I$(TOPDIR)/include 

LIBS = -ldsmexec_services -ldsmexec_correction -lpthread -lm

default: dsmexec examples

dsmexec.o: dsmexec.c $(wildcard include/*.h) 
	@$(CC) $(CFLAGS) $(OPTFLAGS) -o $@ -c $<

dsmexec: dsmexec.o services
	@-echo "=== Copying libdsmexec_correction.a to $(TOPDIR)/libs/ directory"
	@-\cp $(TOPDIR)/binaries/libdsmexec_correction.a  $(TOPDIR)/libs/
	@-echo "=== Creating $@ command" 
	@$(CLINKER)  -o $@ $< -L$(TOPDIR)/libs $(LIBS)

SUBDIRS = services examples 

subdirs: $(SUBDIRS)

$(SUBDIRS):
	$(MAKE) -C $@ $(MAKECMDGOALS)

.PHONY: $(SUBDIRS) subdirs clean distclean install

install: dsmexec examples
	@-echo "=== Creating bin directory"	
	@-/bin/mkdir -p ./bin
	@-echo "=== Moving dsmexec to bin directory"
	@-/bin/mv dsmexec ./bin/
	@-echo "=== Copying data_exchange to bin directory"
	@-\cp $(TOPDIR)/binaries/data_exchange ./bin/

clean: subdirs
	@-\rm -rf *~ *.o  dsmexec

distclean: clean 
	@-/bin/rm -f $(TOPDIR)/bin/*
	@-/bin/rmdir $(TOPDIR)/bin/
	@-/bin/rm -f $(TOPDIR)/libs/*
	@-/bin/rmdir $(TOPDIR)/libs/

