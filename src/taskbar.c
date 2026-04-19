#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/Xft/Xft.h>
#include <Imlib2.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <stdlib.h>

#define BAR_H       40
#define COL_BG      0x1a1a1a
#define COL_BTN     0x2d0057
#define COL_BTN_HOV 0x6a0dad
#define COL_TEXT    0xffffff
#define COL_ACCENT  0x6a0dad
#define MAX_WINS    32

Display* dpy;
Window   root, bar;
GC       gc;
int      screen, sw, sh;
Visual*  visual;
Colormap colormap;
XftFont* font;
XftFont* font_small;
XftDraw* xft_draw;
Imlib_Image gorilla_img;

typedef struct { Window win; char name[64]; } TrackedWin;
TrackedWin tracked[MAX_WINS];
int num_tracked = 0;

void set_color(unsigned long col) { XSetForeground(dpy, gc, col); }

void fill_rect(int x, int y, int w, int h, unsigned long col) {
    set_color(col);
    XFillRectangle(dpy, bar, gc, x, y, w, h);
}

void draw_xft(int x, int y, const char* text, XftFont* f, int r, int g, int b) {
    XftColor col;
    XRenderColor rc = { r*257, g*257, b*257, 0xffff };
    XftColorAllocValue(dpy, visual, colormap, &rc, &col);
    XftDrawString8(xft_draw, &col, f, x, y, (XftChar8*)text, strlen(text));
    XftColorFree(dpy, visual, colormap, &col);
}

void fill_rounded(int x, int y, int w, int h, unsigned long col) {
    set_color(col);
    XFillRectangle(dpy, bar, gc, x+3, y,   w-6, h);
    XFillRectangle(dpy, bar, gc, x,   y+3, w,   h-6);
    XFillArc(dpy, bar, gc, x,     y,     6, 6, 90*64,  90*64);
    XFillArc(dpy, bar, gc, x+w-6, y,     6, 6, 0,      90*64);
    XFillArc(dpy, bar, gc, x,     y+h-6, 6, 6, 180*64, 90*64);
    XFillArc(dpy, bar, gc, x+w-6, y+h-6, 6, 6, 270*64, 90*64);
}

void draw_gorilla(int x, int y, int size) {
    if(gorilla_img) {
        imlib_context_set_image(gorilla_img);
        imlib_context_set_display(dpy);
        imlib_context_set_visual(visual);
        imlib_context_set_colormap(colormap);
        imlib_context_set_drawable(bar);
        imlib_render_image_on_drawable_at_size(x, y, size, size);
        return;
    }
    set_color(0x222222);
    XFillArc(dpy, bar, gc, x, y, size, size, 0, 360*64);
}

void get_name_recursive(Window w, char* out, int depth) {
    if(depth > 3 || out[0]) return;
    char* name = NULL;
    XFetchName(dpy, w, &name);
    if(name && strlen(name)>0 &&
       !strstr(name,"picom") && !strstr(name,"feh") &&
       !strstr(name,"StartMenu") && !strstr(name,"Settings") &&
       !strstr(name,"search") && !strstr(name,"clipboard")) {
        strncpy(out, name, 63);
        XFree(name);
        return;
    }
    if(name) XFree(name);
    Window root_r, parent_r;
    Window* ch; unsigned int nc;
    if(XQueryTree(dpy, w, &root_r, &parent_r, &ch, &nc)) {
        for(unsigned int i=0; i<nc; i++)
            get_name_recursive(ch[i], out, depth+1);
        if(ch) XFree(ch);
    }
}

void update_windows() {
    num_tracked = 0;
    Window root_ret, parent;
    Window* children;
    unsigned int nchildren;
    if(!XQueryTree(dpy, root, &root_ret, &parent, &children, &nchildren)) return;
    for(unsigned int i=0; i<nchildren && num_tracked<MAX_WINS; i++) {
        XWindowAttributes a;
        if(!XGetWindowAttributes(dpy, children[i], &a)) continue;
        if(children[i] == bar) continue;
        if(a.width < 50 || a.height < 50) continue;
        char name[64] = "";
        get_name_recursive(children[i], name, 0);
        if(strlen(name) == 0) continue;
        strncpy(tracked[num_tracked].name, name, 63);
        tracked[num_tracked].win = children[i];
        num_tracked++;
    }
    if(children) XFree(children);
}

void draw_taskbar(int start_hovered) {
    /* Clean up dead windows first */
    for(int i = 0; i < num_tracked; i++) {
        XWindowAttributes attrs;
        if(!XGetWindowAttributes(dpy, tracked[i].win, &attrs) || attrs.map_state == IsUnmapped) {
            /* Window is dead - remove it */
            for(int j = i; j < num_tracked - 1; j++) {
                tracked[j] = tracked[j + 1];
            }
            num_tracked--;
            i--;
        }
    }
    fill_rect(0, 0, sw, BAR_H, COL_BG);
    set_color(0x333333);
    XDrawLine(dpy, bar, gc, 0, 0, sw, 0);

    int srch_x = sw/2 - 210;
    int srch_w = 150;
    int btn_y  = (BAR_H-28)/2;
    fill_rounded(srch_x, btn_y, srch_w, 28, 0x2a2a2a);
    set_color(0x888888);
    XDrawArc(dpy, bar, gc, srch_x+6, btn_y+7, 10, 10, 0, 360*64);
    XDrawLine(dpy, bar, gc, srch_x+15, btn_y+16, srch_x+18, btn_y+19);
    draw_xft(srch_x+24, btn_y+18, "Search", font_small, 136, 136, 136);

    int btn_w = 36;
    int btn_x = sw/2 - btn_w/2;
    fill_rounded(btn_x, btn_y, btn_w, 28, start_hovered ? COL_BTN_HOV : 0x2a2a2a);
    draw_gorilla(btn_x+2, btn_y+2, 24);

    update_windows();
    int app_start = sw/2 + 30;
    for(int i=0; i<num_tracked && i<8; i++) {
        int ax = app_start + i*42;
        fill_rounded(ax, btn_y, 36, 28, 0x2a2a2a);
        char letter[2] = {tracked[i].name[0], 0};
        set_color(COL_ACCENT);
        XFillArc(dpy, bar, gc, ax+8, btn_y+4, 20, 20, 0, 360*64);
        draw_xft(ax+13, btn_y+19, letter, font_small, 255, 255, 255);
        set_color(0xffffff);
        XFillArc(dpy, bar, gc, ax+15, BAR_H-4, 6, 3, 0, 360*64);
    }

    time_t t = time(NULL);
    struct tm* tm = localtime(&t);
    char timebuf[16], datebuf[16];
    strftime(timebuf, sizeof(timebuf), "%I:%M %p", tm);
    strftime(datebuf, sizeof(datebuf), "%m/%d/%Y", tm);
    draw_xft(sw-88, 16, timebuf, font, 255, 255, 255);
    draw_xft(sw-88, 30, datebuf, font_small, 170, 170, 170);

    XFlush(dpy);
}

int main() {
    dpy      = XOpenDisplay(NULL);
    if(!dpy){ printf("Cannot open display\n"); return 1; }
    screen   = DefaultScreen(dpy);
    root     = RootWindow(dpy, screen);
    visual   = DefaultVisual(dpy, screen);
    colormap = DefaultColormap(dpy, screen);
    sw       = DisplayWidth(dpy, screen);
    sh       = DisplayHeight(dpy, screen);
    gc       = XCreateGC(dpy, root, 0, NULL);

    font       = XftFontOpenName(dpy, screen, "DejaVu Sans:size=10:antialias=true");
    font_small = XftFontOpenName(dpy, screen, "DejaVu Sans:size=9:antialias=true");
    if(!font)       font       = XftFontOpenName(dpy, screen, "sans:size=10");
    if(!font_small) font_small = XftFontOpenName(dpy, screen, "sans:size=9");

    gorilla_img = imlib_load_image("/home/deen/RealGorillaOS/gorilla_icon_small.png");

    bar = XCreateSimpleWindow(dpy, root, 0, sh-BAR_H, sw, BAR_H, 0, 0, COL_BG);
    xft_draw = XftDrawCreate(dpy, bar, visual, colormap);

    XSetWindowAttributes swa;
    swa.override_redirect = True;
    XChangeWindowAttributes(dpy, bar, CWOverrideRedirect, &swa);

    Atom wtype = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", False);
    Atom dock  = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_DOCK", False);
    XChangeProperty(dpy, bar, wtype, XA_ATOM, 32,
        PropModeReplace, (unsigned char*)&dock, 1);
    Atom state = XInternAtom(dpy, "_NET_WM_STATE", False);
    Atom above = XInternAtom(dpy, "_NET_WM_STATE_ABOVE", False);
    XChangeProperty(dpy, bar, state, XA_ATOM, 32,
        PropModeReplace, (unsigned char*)&above, 1);

    XSelectInput(dpy, bar, ExposureMask|ButtonPressMask|PointerMotionMask|LeaveWindowMask);
    XMapWindow(dpy, bar);
    XMapRaised(dpy, bar);
    XSync(dpy, False);

    int start_hovered = 0;
    int btn_x = sw/2 - 18;

    XEvent e;
    while(1) {
        while(XPending(dpy)) {
            XNextEvent(dpy, &e);
            if(e.type==Expose) draw_taskbar(start_hovered);
            else if(e.type==MotionNotify) {
                int mx=e.xmotion.x, my=e.xmotion.y;
                int hov=(mx>=btn_x&&mx<=btn_x+36&&my>=4&&my<=36);
                if(hov!=start_hovered){ start_hovered=hov; draw_taskbar(start_hovered); }
            }
            else if(e.type==LeaveNotify){ start_hovered=0; draw_taskbar(0); }
            else if(e.type==ButtonPress) {
                int mx=e.xbutton.x;
                int sx=sw/2-210;
                if(mx>=sx && mx<=sx+150) {
                    system("DISPLAY=:1 /home/deen/RealGorillaOS/src/search &");
                } else if(mx>=btn_x && mx<=btn_x+36) {
                    usleep(100000);
                    system("DISPLAY=:1 /home/deen/RealGorillaOS/src/startmenu &");
                } else {
                    int app_start = sw/2 + 30;
                    for(int i=0; i<num_tracked && i<8; i++) {
                        int ax = app_start + i*42;
                        if(mx>=ax && mx<=ax+36) {
                            // Map the window first
                            XMapWindow(dpy, tracked[i].win);
                            XRaiseWindow(dpy, tracked[i].win);
                            
                            // Also map any child windows
                            Window root_ret, parent;
                            Window* children; unsigned int nchildren;
                            if(XQueryTree(dpy, tracked[i].win, &root_ret, &parent, &children, &nchildren)) {
                                if(nchildren > 0) XMapWindow(dpy, children[0]);
                                if(children) XFree(children);
                            }
                            
                            // Wait for window to be fully mapped
                            XSync(dpy, False);
                            
                            // Only set focus if window is viewable
                            XWindowAttributes attrs;
                            if(XGetWindowAttributes(dpy, tracked[i].win, &attrs)) {
                                if(attrs.map_state == IsViewable) {
                                    XSetInputFocus(dpy, tracked[i].win, RevertToPointerRoot, CurrentTime);
                                }
                            }
                            
                            // Force taskbar back on top
                            XRaiseWindow(dpy, bar);
                            XFlush(dpy);
                        }
                    }
                }
            }
        }
        draw_taskbar(start_hovered);
        XRaiseWindow(dpy, bar);
        XFlush(dpy);
        usleep(500000);
    }
    return 0;
}
