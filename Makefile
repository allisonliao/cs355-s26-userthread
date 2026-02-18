CC=g++
INCLUDES=-I/usr/include/valgrind -I.
LIBS=-L.
SOURCES=$(wildcard test/*.c)
FILES := $(subst .c,,$(SOURCES))

# By default, make runs the first target in the file
all: libuserthread.so $(FILES) 

libuserthread.so: userthread.c
	$(CC) -g -Wall -Wvla -Werror $(INCLUDES) -fPIC -c $< -o userthread.o 
	$(CC) -shared -o $@ userthread.o 

% :: %.c libuserthread.so
	$(CC) -g -Wall -Wvla -Werror $(INCLUDES) $(LIBS) -Wl,-rpath=. $< -o $@ -luserthread

clean: 
	rm -f $(FILES) libuserthread.so
