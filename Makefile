# makefile for gemdropx

# Gem Drop X

# by Bill Kendrick
# nbs@sonic.net
# http://www.newbreedsoftware.com/

# Atari version: August 17, 1997 - September 24, 1997
# X Window version: November 5, 1997 - November 21, 1997
# X Window Updates: July 29, 1998- March 28, 1999


#---STUFF THE USER MIGHT WANT TO CHANGE---

X11_PREFIX=/usr/X11
SDL_PREFIX=/usr/local

INSTALLROOT=$(PWD)
GFX=$(INSTALLROOT)/gfx
SOUNDS=$(INSTALLROOT)/sounds


#---MACROS---

XLIB=$(RPATH) -L$(X11_PREFIX)/lib -lX11 -lm
SDL_LIB=-L$(SDL_PREFIX)/lib -lmixer -lpthread -lSDL -ldl
XINC=-I$(X11_PREFIX)/include
SDL_LIB_YES=$(SDL_LIB)
CFLAGS=$(XINC) -DSOUNDS=\"$(SOUNDS)\" -DGFX=\"$(GFX)\" \
	-DJOY_$(JOY) -DSOUND_$(SOUND) \
	-O2 -Wall

OBJS=	obj/gemdropx.o obj/connect.o obj/randnum.o obj/window.o obj/hints.o \
	obj/gc.o obj/color.o obj/visual.o


#---MAKE COMMANDS---

all:	obj gemdropx
	- mkdir $(GFX) $(SOUNDS)
	- cp gfx/* $(GFX)
	- cp sounds/* $(SOUNDS)
	- cp gemdropx $(INSTALLROOT)
	chmod 755 $(GFX) $(SOUNDS)
	chmod 644 $(GFX)/* $(SOUNDS)/*

clean:
	- rm obj/*.o gemdropx
	- rmdir obj


#---EXECUTABLE---

gemdropx: obj $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(XLIB) $(SDL_LIB_$(SOUND))


#---DIRECTORY---

obj:
	- mkdir obj


#---EXECUTABLE'S OBJECT---

obj/gemdropx.o:	src/gemdropx.c src/connect.h src/randnum.h src/window.h \
		src/hints.h src/gc.h src/color.h src/visual.h
	$(CC) $(CFLAGS) src/gemdropx.c -c -o obj/gemdropx.o


#---LIBRARIES' OBJECTS---

obj/connect.o:	src/connect.c src/connect.h
	$(CC) $(CFLAGS) src/connect.c -c -o obj/connect.o

obj/randnum.o:	src/randnum.c src/randnum.h
	$(CC) $(CFLAGS) src/randnum.c -c -o obj/randnum.o

obj/window.o:	src/window.c src/window.h
	$(CC) $(CFLAGS) src/window.c -c -o obj/window.o

obj/hints.o:	src/hints.c src/hints.h
	$(CC) $(CFLAGS) src/hints.c -c -o obj/hints.o

obj/gc.o:	src/gc.c src/gc.h
	$(CC) $(CFLAGS) src/gc.c -c -o obj/gc.o

obj/color.o:	src/color.c src/color.h
	$(CC) $(CFLAGS) src/color.c -c -o obj/color.o

obj/visual.o:	src/visual.c src/visual.h
	$(CC) $(CFLAGS) src/visual.c -c -o obj/visual.o

#---END---
