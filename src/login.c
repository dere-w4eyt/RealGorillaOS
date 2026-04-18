#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xft/Xft.h>
#include <X11/keysym.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define COL_BG      0x0d0020
#define COL_BOX     0x1e0038
#define COL_INPUT   0x2d0057
#define COL_ACTIVE  0x6a0dad
#define COL_TEXT    0xffffff
#define COL_DIM     0xaaaaaa
#define COL_ERROR   0xff4444
#define WIDTH       400
#define HEIGHT      350

Display* dpy;
Window root, win;
GC gc;
int screen, sw, sh;
Visual* visual;
Colormap colormap;
XftFont* font;
XftFont* font_big;
XftDraw* xft_draw;

char password[256] = "";
int pass_len = 0;
int active = 1; /* 0=user 1=pass */
int error = 0;
char username[256] = "deen";

void draw_xft(int x, int y, const char* text, XftFont* f, int r, int g, int b) {
    XftColor col;
    XRenderColor rc = { r*257, g*257, b*257, 0xffff };
    XftColorAllocValue(dpy, visual, colormap, &rc, &col);
    XftDrawString8(xft_draw, &col, f, x, y, (XftChar8*)text, strlen(text));
    XftColorFree(dpy, visual, colormap, &col);
}

void fill_rect(int x, int y, int w, int h, unsigned long col) {
    XSetForeground(dpy, gc, col);
    XFillRectangle(dpy, win, gc, x, y, w, h);
}

void draw_rounded(int x, int y, int w, int h, unsigned long col) {
    XSetForeground(dpy, gc, col);
    XFillRectangle(dpy, win, gc, x+4, y,   w-8, h);
    XFillRectangle(dpy, win, gc, x,   y+4, w,   h-8);
    XFillArc(dpy, win, gc, x,     y,     8, 8, 90*64,  90*64);
    XFillArc(dpy, win, gc, x+w-8, y,     8, 8, 0,      90*64);
    XFillArc(dpy, win, gc, x,     y+h-8, 8, 8, 180*64, 90*64);
    XFillArc(dpy, win, gc, x+w-8, y+h-8, 8, 8, 270*64, 90*64);
}

void draw_login() {
    int cx = sw/2 - WIDTH/2; if(cx < 0) cx = 50;
    int cy = sh/2 - HEIGHT/2; if(cy < 0) cy = 50;

    /* Full screen purple background */
    fill_rect(0, 0, sw, sh, COL_BG);

    /* Gorilla head */
    XSetForeground(dpy, gc, 0x222222);
    XFillArc(dpy, win, gc, sw/2-40, cy-80, 80, 75, 0, 360*64);
    XSetForeground(dpy, gc, 0x888888);
    XFillArc(dpy, win, gc, sw/2-28, cy-55, 56, 45, 0, 360*64);
    XSetForeground(dpy, gc, 0xffffff);
    XFillArc(dpy, win, gc, sw/2-22, cy-48, 16, 16, 0, 360*64);
    XFillArc(dpy, win, gc, sw/2+6,  cy-48, 16, 16, 0, 360*64);
    XSetForeground(dpy, gc, 0x000000);
    XFillArc(dpy, win, gc, sw/2-18, cy-44, 8, 8, 0, 360*64);
    XFillArc(dpy, win, gc, sw/2+10, cy-44, 8, 8, 0, 360*64);

    /* OS name */
    draw_xft(sw/2-75, cy-5, "RealGorillaOS", font_big, 255, 255, 255);
    draw_xft(sw/2-30, cy+15, "v1.5", font, 106, 13, 173);

    /* Login box */
    draw_rounded(cx, cy+30, WIDTH, HEIGHT, COL_BOX);

    /* Username field */
    draw_xft(cx+20, cy+65, "Username", font, 170, 170, 170);
    draw_rounded(cx+15, cy+72, WIDTH-30, 38,
                 active==0 ? COL_ACTIVE : COL_INPUT);
    XSetForeground(dpy, gc, active==0 ? COL_ACTIVE : 0x444444);
    XDrawRectangle(dpy, win, gc, cx+15, cy+72, WIDTH-30, 38);
    draw_xft(cx+25, cy+98, username, font_big, 255, 255, 255);

    /* Password field */
    draw_xft(cx+20, cy+125, "Password", font, 170, 170, 170);
    draw_rounded(cx+15, cy+132, WIDTH-30, 38,
                 active==1 ? COL_ACTIVE : COL_INPUT);
    XSetForeground(dpy, gc, active==1 ? COL_ACTIVE : 0x444444);
    XDrawRectangle(dpy, win, gc, cx+15, cy+132, WIDTH-30, 38);

    /* Show dots for password */
    char dots[256] = "";
    for(int i=0; i<pass_len && i<32; i++) strcat(dots, "*");
    draw_xft(cx+25, cy+158, dots, font_big, 255, 255, 255);

    /* Login button */
    draw_rounded(cx+15, cy+190, WIDTH-30, 42, COL_ACTIVE);
    draw_xft(cx+WIDTH/2-20, cy+217, "Login", font_big, 255, 255, 255);

    /* Error message */
    if(error)
        draw_xft(cx+20, cy+245, "Wrong password! Try: gorilla", font, 255, 68, 68);

    /* Version */
    draw_xft(10, sh-20, "RealGorillaOS 1.5 - Press Enter to login", font, 80, 80, 80);

    XFlush(dpy);
}

int try_login() {
    /* Check password */
    if(strcmp(password, "gorilla") == 0) return 1;
    if(strcmp(password, "323232") == 0) return 1;
    return 0;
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
    font_big = XftFontOpenName(dpy, screen, "DejaVu Sans:size=13:antialias=true");
    if(!font)     font     = XftFontOpenName(dpy, screen, "sans:size=10");
    if(!font_big) font_big = XftFontOpenName(dpy, screen, "sans:size=13");

    /* Fullscreen window */
    win = XCreateSimpleWindow(dpy, root, 0, 0, sw, sh, 0, 0, COL_BG);
    xft_draw = XftDrawCreate(dpy, win, visual, colormap);

    XSetWindowAttributes swa;
    swa.override_redirect = True;
    XChangeWindowAttributes(dpy, win, CWOverrideRedirect, &swa);

    XSelectInput(dpy, win, ExposureMask|KeyPressMask|ButtonPressMask);
    XMapWindow(dpy, win);
    XRaiseWindow(dpy, win);
    XSetInputFocus(dpy, win, RevertToPointerRoot, CurrentTime);
    XFlush(dpy);
    XSync(dpy, False);
    usleep(100000);
    draw_login();

    XEvent e;
    while(1) {
        XNextEvent(dpy, &e);
        if(e.type==Expose) draw_login();
        else if(e.type==ButtonPress) {
            int cx = sw/2 - WIDTH/2; if(cx < 0) cx = 50;
            int cy = sh/2 - HEIGHT/2; if(cy < 0) cy = 50;
            /* Click username field */
            if(e.xbutton.x>=cx+15 && e.xbutton.x<=cx+WIDTH-15 &&
               e.xbutton.y>=cy+72 && e.xbutton.y<=cy+110) {
                active=0; draw_login();
            }
            /* Click password field */
            else if(e.xbutton.x>=cx+15 && e.xbutton.x<=cx+WIDTH-15 &&
                    e.xbutton.y>=cy+132 && e.xbutton.y<=cy+170) {
                active=1; draw_login();
            }
            /* Click login button */
            else if(e.xbutton.x>=cx+15 && e.xbutton.x<=cx+WIDTH-15 &&
                    e.xbutton.y>=cy+190 && e.xbutton.y<=cy+232) {
                if(try_login()) { XDestroyWindow(dpy,win); XCloseDisplay(dpy); exit(0); }
                else { error=1; pass_len=0; password[0]=0; draw_login(); }
            }
        }
        else if(e.type==KeyPress) {
            KeySym key;
            char buf[32];
            XLookupString(&e.xkey, buf, sizeof(buf), &key, NULL);
            if(key==XK_Tab) { active=!active; draw_login(); }
            else if(key==XK_Return) {
                if(try_login()) {
                    XDestroyWindow(dpy,win);
                    XCloseDisplay(dpy);
                    exit(0);
                } else {
                    error=1;
                    pass_len=0;
                    password[0]=0;
                    draw_login();
                }
            }
            else if(key==XK_BackSpace) {
                if(active==1 && pass_len>0) password[--pass_len]=0;
                error=0;
                draw_login();
            }
            else if(buf[0]>=32 && buf[0]<127) {
                if(active==1 && pass_len<255) {
                    password[pass_len++]=buf[0];
                    password[pass_len]=0;
                }
                error=0;
                draw_login();
            }
        }
    }
    return 0;
}
