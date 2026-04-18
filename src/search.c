#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xft/Xft.h>
#include <X11/keysym.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <dirent.h>
#include <unistd.h>

#define WIDTH    500
#define HEIGHT   400
#define COL_BG   0x1e0038
#define COL_BTN  0x2d0057
#define COL_HOV  0x6a0dad
#define COL_TEXT 0xffffff
#define COL_DIM  0xaaaaaa
#define COL_INPUT 0x3d0077
#define MAX_RESULTS 10

Display* dpy;
Window root, win;
GC gc;
int screen, sw, sh;
Visual* visual;
Colormap colormap;
XftFont* font;
XftFont* font_big;
XftDraw* xft_draw;

char query[256] = "";
int query_len = 0;
int hovered = -1;

typedef struct { char name[256]; char cmd[512]; } Result;
Result results[MAX_RESULTS];
int num_results = 0;

/* Built in apps */
typedef struct { char* name; char* cmd; } App;
App apps[] = {
    { "Terminal",    "DISPLAY=:1 xterm &" },
    { "Firefox",     "DISPLAY=:1 chromium-browser --no-sandbox 2>/dev/null &" },
    { "Text Editor", "DISPLAY=:1 xterm -e nano &" },
    { "System Info", "DISPLAY=:1 xterm -e 'neofetch; bash' &" },
    { "Monke Game",  "DISPLAY=:1 xterm -e 'cd ~/myos && qemu-system-i386 -kernel myos.bin' &" },
    { "File Manager","DISPLAY=:1 xterm -e 'ls -la; bash' &" },
};
int num_apps = 6;

void search(const char* q) {
    num_results = 0;
    if(strlen(q) == 0) return;

    /* Search apps */
    for(int i=0; i<num_apps && num_results<MAX_RESULTS; i++) {
        if(strcasestr(apps[i].name, q)) {
            strncpy(results[num_results].name, apps[i].name, 255);
            strncpy(results[num_results].cmd,  apps[i].cmd,  511);
            num_results++;
        }
    }

    /* Search home directory files */
    DIR* d = opendir("/home/deen");
    if(d) {
        struct dirent* entry;
        while((entry=readdir(d)) && num_results<MAX_RESULTS) {
            if(entry->d_name[0]=='.') continue;
            if(strcasestr(entry->d_name, q)) {
                strncpy(results[num_results].name, entry->d_name, 255);
                snprintf(results[num_results].cmd, 511,
                    "DISPLAY=:1 xterm -e 'cat /home/deen/%s; bash' &",
                    entry->d_name);
                num_results++;
            }
        }
        closedir(d);
    }
}

void draw_xft(Drawable d, XftDraw* xd, int x, int y, const char* text, XftFont* f, int r, int g, int b) {
    XftColor col;
    XRenderColor rc = { r*257, g*257, b*257, 0xffff };
    XftColorAllocValue(dpy, visual, colormap, &rc, &col);
    XftDrawString8(xd, &col, f, x, y, (XftChar8*)text, strlen(text));
    XftColorFree(dpy, visual, colormap, &col);
}

void draw_search() {
    XSetForeground(dpy, gc, COL_BG);
    XFillRectangle(dpy, win, gc, 0, 0, WIDTH, HEIGHT);

    /* Input box */
    XSetForeground(dpy, gc, COL_INPUT);
    XFillRectangle(dpy, win, gc, 15, 15, WIDTH-30, 40);
    XSetForeground(dpy, gc, COL_HOV);
    XDrawRectangle(dpy, win, gc, 15, 15, WIDTH-30, 40);

    /* Search icon */
    XSetForeground(dpy, gc, COL_DIM);
    XDrawArc(dpy, win, gc, 22, 25, 16, 16, 0, 360*64);
    XDrawLine(dpy, win, gc, 36, 39, 42, 45);

    /* Query text */
    if(query_len > 0)
        draw_xft(win, xft_draw, 50, 42, query, font_big, 255, 255, 255);
    else
        draw_xft(win, xft_draw, 50, 42, "Type to search apps and files...", font_big, 100, 100, 100);

    /* Cursor */
    if(query_len > 0) {
        XGlyphInfo ext;
        XftTextExtents8(dpy, font_big, (XftChar8*)query, query_len, &ext);
        XSetForeground(dpy, gc, COL_TEXT);
        XDrawLine(dpy, win, gc, 50+ext.xOff, 20, 50+ext.xOff, 52);
    }

    /* Divider */
    if(num_results > 0) {
        XSetForeground(dpy, gc, COL_BTN);
        XFillRectangle(dpy, win, gc, 15, 65, WIDTH-30, 1);
        draw_xft(win, xft_draw, 15, 85, "Results", font, 170, 170, 170);
    }

    /* Results */
    for(int i=0; i<num_results; i++) {
        int y = 95 + i*45;
        XSetForeground(dpy, gc, i==hovered ? COL_HOV : COL_BTN);
        XFillRectangle(dpy, win, gc, 15, y, WIDTH-30, 38);
        XSetForeground(dpy, gc, COL_HOV);
        XFillArc(dpy, win, gc, 20, y+9, 20, 20, 0, 360*64);
        char idx[2] = {'1'+i, 0};
        XSetForeground(dpy, gc, COL_TEXT);
        XDrawString(dpy, win, gc, 27, y+23, idx, 1);
        draw_xft(win, xft_draw, 50, y+24, results[i].name, font_big, 255, 255, 255);
    }

    if(num_results==0 && query_len>0) {
        draw_xft(win, xft_draw, 15, 100, "No results found", font, 100, 100, 100);
    }

    XFlush(dpy);
}

int main() {
    dpy      = XOpenDisplay(NULL);
    if(!dpy) return 1;
    screen   = DefaultScreen(dpy);
    root     = RootWindow(dpy, screen);
    visual   = DefaultVisual(dpy, screen);
    colormap = DefaultColormap(dpy, screen);
    sw       = DisplayWidth(dpy, screen);
    sh       = DisplayHeight(dpy, screen);
    gc       = XCreateGC(dpy, root, 0, NULL);

    font     = XftFontOpenName(dpy, screen, "DejaVu Sans:size=10:antialias=true");
    font_big = XftFontOpenName(dpy, screen, "DejaVu Sans:size=12:antialias=true");
    if(!font)     font     = XftFontOpenName(dpy, screen, "sans:size=10");
    if(!font_big) font_big = XftFontOpenName(dpy, screen, "sans:size=12");

    win = XCreateSimpleWindow(dpy, root,
        sw/2-WIDTH/2, sh/2-HEIGHT/2,
        WIDTH, HEIGHT, 2, COL_HOV, COL_BG);

    xft_draw = XftDrawCreate(dpy, win, visual, colormap);

    XSelectInput(dpy, win,
        ExposureMask|KeyPressMask|ButtonPressMask|
        PointerMotionMask|LeaveWindowMask|FocusChangeMask);
    XMapWindow(dpy, win);
    XRaiseWindow(dpy, win);
    XFlush(dpy);
    XSync(dpy, False);
    usleep(100000);
    XSetInputFocus(dpy, win, RevertToPointerRoot, CurrentTime);
    draw_search();

    XEvent e;
    while(1) {
        XNextEvent(dpy, &e);
        if(e.type==Expose) draw_search();
        else if(e.type==FocusOut) {
            XDestroyWindow(dpy, win);
            XCloseDisplay(dpy);
            exit(0);
        }
        else if(e.type==KeyPress) {
            KeySym key;
            char buf[32];
            XLookupString(&e.xkey, buf, sizeof(buf), &key, NULL);
            if(key==XK_Escape) { XDestroyWindow(dpy,win); XCloseDisplay(dpy); exit(0); }
            else if(key==XK_BackSpace) {
                if(query_len>0) query[--query_len]=0;
                search(query);
                hovered=-1;
                draw_search();
            }
            else if(key==XK_Return && hovered>=0) {
                system(results[hovered].cmd);
                XDestroyWindow(dpy,win);
                XCloseDisplay(dpy);
                exit(0);
            }
            else if(key==XK_Up) {
                if(hovered>0) hovered--;
                draw_search();
            }
            else if(key==XK_Down) {
                if(hovered<num_results-1) hovered++;
                draw_search();
            }
            else if(buf[0]>=32 && buf[0]<127 && query_len<255) {
                query[query_len++]=buf[0];
                query[query_len]=0;
                search(query);
                hovered=-1;
                draw_search();
            }
        }
        else if(e.type==MotionNotify) {
            int y=e.xmotion.y, old=hovered;
            hovered=-1;
            for(int i=0;i<num_results;i++)
                if(y>=95+i*45 && y<=133+i*45){ hovered=i; break; }
            if(old!=hovered) draw_search();
        }
        else if(e.type==ButtonPress) {
            int y=e.xbutton.y;
            for(int i=0;i<num_results;i++) {
                if(y>=95+i*45 && y<=133+i*45) {
                    system(results[i].cmd);
                    XDestroyWindow(dpy,win);
                    XCloseDisplay(dpy);
                    exit(0);
                }
            }
        }
    }
    return 0;
}
