#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xft/Xft.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#define MAX_WINDOWS   64
#define COL_TITLE_ACT 0x6a0dad
#define COL_TITLE_BG  0x2d0057
#define COL_CLOSE     0xe81123
#define COL_TEXT      0xffffff
#define TITLE_H       28
#define BORDER        2

Display* dpy;
Window   root;
int      screen;
GC       gc;
Visual*  visual;
Colormap colormap;
XftFont* font;

typedef struct { Window frame; Window child; } Client;
Client clients[MAX_WINDOWS];
int    num_clients = 0;

Client* find_by_frame(Window w) {
    for(int i=0;i<num_clients;i++)
        if(clients[i].frame==w) return &clients[i];
    return NULL;
}

void remove_client(Window frame) {
    for(int i=0;i<num_clients;i++) {
        if(clients[i].frame==frame) {
            clients[i]=clients[--num_clients];
            return;
        }
    }
}

void draw_xft_text(Drawable d, int x, int y, const char* text) {
    XftDraw* draw = XftDrawCreate(dpy, d, visual, colormap);
    XftColor col;
    XRenderColor rc = { 0xffff, 0xffff, 0xffff, 0xffff };
    XftColorAllocValue(dpy, visual, colormap, &rc, &col);
    XftDrawString8(draw, &col, font, x, y, (XftChar8*)text, strlen(text));
    XftColorFree(dpy, visual, colormap, &col);
    XftDrawDestroy(draw);
}

void draw_titlebar(Client* c) {
    XWindowAttributes a;
    XGetWindowAttributes(dpy, c->frame, &a);
    int w = a.width;

    /* Titlebar background */
    XSetForeground(dpy, gc, COL_TITLE_ACT);
    XFillRectangle(dpy, c->frame, gc, 0, 0, w, TITLE_H);

    /* Window title */
    char* name = NULL;
    XFetchName(dpy, c->child, &name);
    if(name){ draw_xft_text(c->frame, 12, 19, name); XFree(name); }

    /* Win11 style buttons - right side */
    /* Minimize button */
    XSetForeground(dpy, gc, 0x3d0077);
    XFillRectangle(dpy, c->frame, gc, w-90, 0, 30, TITLE_H);
    XSetForeground(dpy, gc, COL_TEXT);
    XFillRectangle(dpy, c->frame, gc, w-81, TITLE_H/2, 12, 1);

    /* Maximize button */
    XSetForeground(dpy, gc, 0x3d0077);
    XFillRectangle(dpy, c->frame, gc, w-60, 0, 30, TITLE_H);
    XSetForeground(dpy, gc, COL_TEXT);
    XDrawRectangle(dpy, c->frame, gc, w-51, 8, 11, 11);

    /* Close button - red on hover */
    XSetForeground(dpy, gc, 0x3d0077);
    XFillRectangle(dpy, c->frame, gc, w-30, 0, 30, TITLE_H);
    XSetForeground(dpy, gc, COL_TEXT);
    XDrawLine(dpy, c->frame, gc, w-22, 8, w-12, 18);
    XDrawLine(dpy, c->frame, gc, w-21, 8, w-12, 17);
    XDrawLine(dpy, c->frame, gc, w-12, 8, w-22, 18);
    XDrawLine(dpy, c->frame, gc, w-12, 8, w-21, 17);
}

void frame_window(Window w) {
    XWindowAttributes a;
    if(XGetWindowAttributes(dpy, w, &a) == 0) return;
    if(a.override_redirect) return;
    /* Don't frame already tracked windows */
    for(int i=0;i<num_clients;i++)
        if(clients[i].child==w || clients[i].frame==w) return;
    Window f = XCreateSimpleWindow(dpy, root,
        a.x, a.y > TITLE_H ? a.y-TITLE_H : 0,
        a.width, a.height+TITLE_H,
        BORDER, COL_TITLE_ACT, COL_TITLE_BG);
    XSelectInput(dpy, f,
        ExposureMask|ButtonPressMask|ButtonReleaseMask|
        PointerMotionMask|SubstructureNotifyMask);
    XReparentWindow(dpy, w, f, 0, TITLE_H);
    XMapWindow(dpy, f);
    /* Removed XGrabButton - it was blocking clicks to the child window */
    clients[num_clients].frame = f;
    clients[num_clients].child = w;
    num_clients++;
}

int error_handler(Display* d, XErrorEvent* e) { 
    /* Ignore BadWindow errors - window was already destroyed */
    if(e->error_code == BadWindow) return 0;
    /* Ignore BadMatch from focus issues */
    if(e->error_code == BadMatch) return 0;
    return 0;
}

int main() {
    dpy      = XOpenDisplay(NULL);
    if(!dpy){ printf("Cannot open display\n"); return 1; }
    screen   = DefaultScreen(dpy);
    root     = RootWindow(dpy, screen);
    visual   = DefaultVisual(dpy, screen);
    colormap = DefaultColormap(dpy, screen);
    gc       = XCreateGC(dpy, root, 0, NULL);

    font = XftFontOpenName(dpy, screen, "DejaVu Sans:size=10:antialias=true");
    if(!font) font = XftFontOpenName(dpy, screen, "sans:size=10");

    XSetErrorHandler(error_handler);
    XSelectInput(dpy, root,
        SubstructureRedirectMask|SubstructureNotifyMask);
    XSync(dpy, False);
    printf("RealGorilla WM running...\n");

    int drag_x=0, drag_y=0, drag_fx=0, drag_fy=0;
    Window drag_frame=0;

    XEvent e;
    while(1) {
        XNextEvent(dpy, &e);
        if(e.type==MapRequest) {
            frame_window(e.xmaprequest.window);
            XMapWindow(dpy, e.xmaprequest.window);
        }
        else if(e.type==Expose) {
            Client* c=find_by_frame(e.xexpose.window);
            if(c) draw_titlebar(c);
        }
        else if(e.type==ButtonPress) {
            Client* c=find_by_frame(e.xbutton.window);
            if(c) {
                /* Verify window still exists */
                XWindowAttributes test;
                if(!XGetWindowAttributes(dpy, c->frame, &test)) {
                    remove_client(c->frame);
                    return;
                }
                XWindowAttributes fa;
                XGetWindowAttributes(dpy, c->frame, &fa);
                int w=fa.width;
                /* Close button - rightmost 30px */
                if(e.xbutton.x>=w-30 && e.xbutton.y>=0 && e.xbutton.y<=TITLE_H) {
                    XDestroyWindow(dpy, c->frame);
                    remove_client(c->frame);
                /* Maximize button - 60 to 30px from right */
                } else if(e.xbutton.x>=w-60 && e.xbutton.x<w-30 && e.xbutton.y>=0 && e.xbutton.y<=TITLE_H) {
                    int sw = DisplayWidth(dpy, screen);
                    int sh = DisplayHeight(dpy, screen);
                    XMoveResizeWindow(dpy, c->frame, 0, 0, sw, sh-40);
                    XResizeWindow(dpy, c->child, sw, sh-40-TITLE_H);
                /* Minimize button - 90 to 60px from right */
                } else if(e.xbutton.x>=w-90 && e.xbutton.x<w-60 && e.xbutton.y>=0 && e.xbutton.y<=TITLE_H) {
                    XUnmapWindow(dpy, c->frame); XUnmapWindow(dpy, c->child);
                } else if(e.xbutton.y <= TITLE_H) {
                    /* Only drag when clicking titlebar area */
                    drag_frame=c->frame;
                    drag_x=e.xbutton.x_root;
                    drag_y=e.xbutton.y_root;
                    drag_fx=fa.x; drag_fy=fa.y;
                    XRaiseWindow(dpy, c->frame);
                }
            }
        }
        else if(e.type==MotionNotify && drag_frame) {
            XMoveWindow(dpy, drag_frame,
                drag_fx+e.xmotion.x_root-drag_x,
                drag_fy+e.xmotion.y_root-drag_y);
        }
        else if(e.type==ButtonRelease) { drag_frame=0; }
        else if(e.type==DestroyNotify) { remove_client(e.xdestroywindow.window); }
        else if(e.type==ConfigureRequest) {
            XConfigureRequestEvent* cr=&e.xconfigurerequest;
            XWindowChanges ch;
            ch.x=cr->x; ch.y=cr->y;
            ch.width=cr->width; ch.height=cr->height;
            ch.border_width=cr->border_width;
            ch.sibling=cr->above; ch.stack_mode=cr->detail;
            XConfigureWindow(dpy, cr->window, cr->value_mask, &ch);
        }
    }
    return 0;
}
