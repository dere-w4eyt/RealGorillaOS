CC=gcc
CFLAGS=-O2 -Wall -I/usr/include/freetype2
LIBS=-lX11
LIBS2=-lX11 -lImlib2 -lXft
LIBS3=-lX11 -lXft

all: src/wm src/taskbar src/startmenu src/search src/login src/settings

src/wm: src/wm.c
	$(CC) $(CFLAGS) -o src/wm src/wm.c $(LIBS3)

src/taskbar: src/taskbar.c
	$(CC) $(CFLAGS) -o src/taskbar src/taskbar.c $(LIBS2)

src/startmenu: src/startmenu.c
	$(CC) $(CFLAGS) -o src/startmenu src/startmenu.c $(LIBS3)

src/search: src/search.c
	$(CC) $(CFLAGS) -o src/search src/search.c $(LIBS3)

src/login: src/login.c
	$(CC) $(CFLAGS) -o src/login src/login.c $(LIBS3)

clean:
	rm -f src/wm src/taskbar src/startmenu src/search src/login

src/settings: src/settings.c
	$(CC) $(CFLAGS) -o src/settings src/settings.c $(LIBS3)

src/appstore: src/appstore.c
	$(CC) $(CFLAGS) -o src/appstore src/appstore.c $(LIBS3)
