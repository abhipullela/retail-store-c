.RECIPEPREFIX = >

CC      = gcc
CFLAGS  = -Wall -Wextra -g -Icommon $(shell mysql_config --cflags)
LDLIBS  = $(shell mysql_config --libs) -lcrypt
CGIDIR  = /usr/lib/cgi-bin
WEBDIR  = /var/www/html/retail

COMMON_SRC = $(wildcard common/*.c)
COMMON_OBJ = $(patsubst common/%.c,build/common/%.o,$(COMMON_SRC))
LIB        = build/libcommon.a

CGIS = hello dbtest ptest register login logout home admintest products admin_products cart checkout pay myorders admin_orders admin_reports
BINS = $(addprefix build/,$(addsuffix .cgi,$(CGIS)))

all: $(BINS)

build/common/%.o: common/%.c $(wildcard common/*.h)
> @mkdir -p build/common
> $(CC) $(CFLAGS) -c -o $@ $<

$(LIB): $(COMMON_OBJ)
> ar rcs $@ $^

build/%.cgi: cgi/%.c $(LIB)
> @mkdir -p build
> $(CC) $(CFLAGS) -o $@ $< $(LIB) $(LDLIBS)

install: all
> sudo cp build/*.cgi $(CGIDIR)/
> sudo chmod 755 $(CGIDIR)/*.cgi
> sudo mkdir -p $(WEBDIR)
> sudo cp www/* $(WEBDIR)/

clean:
> rm -rf build
