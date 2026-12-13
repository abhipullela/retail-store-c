CC      = gcc
CFLAGS  = -Wall -Wextra -g $(shell mysql_config --cflags)
LDLIBS  = $(shell mysql_config --libs) -lcrypt
CGIDIR  = /usr/lib/cgi-bin

CGIS = hello dbtest
BINS = $(addprefix build/,$(addsuffix .cgi,$(CGIS)))

all: $(BINS)

build/%.cgi: cgi/%.c
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

install: all
	sudo cp build/*.cgi $(CGIDIR)/
	sudo chmod 755 $(CGIDIR)/*.cgi

clean:
	rm -rf build
