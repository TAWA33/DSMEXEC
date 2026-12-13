OBJS = $(patsubst %.c,%.o,$(wildcard *.c))

LIBNAME = dsmexec_services
LIB = lib$(LIBNAME).a

AR = ar

default: $(LIB)

spawn_management.o: spawn_management.c $(wildcard $(TOPDIR)/include/*.h) 
	@$(CC) $(CFLAGS) $(OPTFLAGS)  -DCONNECTION_METHOD=\"\ssh\" -o $@ -c $<

%.o: %.c $(wildcard $(TOPDIR)/include/*.h) 
	@-echo "=== Creating object file $@"
	@$(CC) $(CFLAGS) $(OPTFLAGS) -o $@ -c $< 

$(LIB): $(OBJS)
	@-echo "=== Creating $@ library"
	@-$(AR) -r $@ $^ $? 2> /dev/null

.PHONY: all clean distclean install

clean:
	@-/bin/rm -f $(OBJS) $(LIB) *~  *.out core* 

distclean: clean

install: default
	@-echo "=== Creating $(TOPDIR)/libs directory"
	@-/bin/mkdir -p $(TOPDIR)/libs
	@-echo "=== Copying $(LIB) library to $(TOPDIR)/libs directory"
	@-\cp $(LIB) $(TOPDIR)/libs/
