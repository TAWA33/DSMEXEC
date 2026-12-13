
TOPDIR = $(CURDIR)

AR = ar
CC = gcc
CLINKER	= $(CC)

LIBNAME = dsm
LIB = lib$(LIBNAME).a

OBJS = $(patsubst %.c,%.o,$(wildcard *.c services/*.c)) 
EXECS = $(patsubst examples/%.c,examples/%,$(wildcard examples/*.c)) 

CFLAGS = -D_GNU_SOURCE  -DREENTRANT -Wunused -Wall -Werror -Wvla -Og -g 
LIBS = -l$(LIBNAME) -lpthread -latomic

default: $(EXECS) $(LIB) 

$(LIB): $(OBJS)
	@-echo "=== Creating library $(LIB)"
	@-$(AR) -r $@ $? 2> /dev/null

%.o: %.c  $(TOPDIR)/include/dsm_impl.h  
	@-echo "=== Creating object file $@" 
	@-$(CC) $(CFLAGS) -I$(TOPDIR)/include/ -o $@ -c $< 

examples/%: $(LIB)
	@-echo "=== Compiling program $@"
	@$(CC) $(CFLAGS) -I$(TOPDIR)/include/ -I$(TOPDIR) -L$(TOPDIR)  -o $@ $@.c $(LIBS)

install: default
	@-echo "=== Moving example programs to Phase1/bin directory"
	@/bin/mv $(EXECS) $(TOPDIR)/../Phase1/bin/
	@-echo "=== Copying dsmexec-gm executable to Phase1/bin directory"
	@-\cp $(TOPDIR)/../Phase1/binaries/dsmexec-gm $(TOPDIR)/../Phase1/bin 

.PHONY:  examples clean distclean install

clean:
	@-echo "=== Removing object files $(OBJS)"
	@-\rm -rf $(OBJS)
	@-echo "=== Removing executable $(EXECS)"
	@-\rm -rf $(EXECS)
	@-echo "=== Removing $(LIB) library"
	@-\rm -rf $(LIB)
	@-\rm -rf *~  examples/*~ include/*~ services/*~ services/*.o 

distclean: clean
