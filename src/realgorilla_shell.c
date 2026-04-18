#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <time.h>

#define BAR_H       48
#define COL_BG      0x202020
#define COL_BTN     0x2d2d2d
#define COL_BTN_HOV 0x3d3d3d
#define COL_TEXT    0xffffff
#define COL_ACCENT  0x6a0dad

#define MENU_W 400
#define MENU_H 500

/* =========================
   GLOBAL X11
========================= */
Display *dpy;
Window root;

/* =========================
   START MENU STATE
========================= */
Window menu;
GC gc_menu;
int hovered = -1;

typedef struct {
    char *name;
    char *cmd;
} App;

App apps[] = {
    { "Terminal",     "xterm" },
    { "File Manager", "xterm -e 'ls -la'" },
    { "Text Editor",  "xterm -e nano" },
    { "System Info",  "xterm -e neofetch" }
};

int app_count = 4;

/* =========================
   TASKBAR STATE
========================= */
Window bar;
GC gc_bar;
int sw, sh;

/* =========================
   DRAW HELPERS
========================= */
void fill(Window w, GC gc, int x,int y,int wdt,int h,unsigned long c){
    XSetForeground(dpy, gc, c);
    XFillRectangle(dpy, w, gc, x,y,wdt,h);
}

void draw_text(Window w, GC gc, int x,int y,const char* t){
    XSetForeground(dpy, gc, COL_TEXT);
    XDrawString(dpy, w, gc, x,y,t,strlen(t));
}

/* =========================
   START MENU DRAW
========================= */
void draw_menu(){
    fill(menu, gc_menu, 0,0,MENU_W,MENU_H, COL_BG);

    draw_text(menu, gc_menu, 20,30,"RealGorillaOS");
    draw_text(menu, gc_menu, 20,55,"deen");

    draw_text(menu, gc_menu, 20,90,"Apps");

    for(int i=0;i<app_count;i++){
        int y = 110 + i*60;

        fill(menu, gc_menu, 15,y,MENU_W-30,45,
             (i==hovered)?COL_ACCENT:COL_BTN);

        draw_text(menu, gc_menu, 40,y+25,apps[i].name);
    }

    XFlush(dpy);
}

/* =========================
   OPEN MENU
========================= */
void open_menu(){
    int mx = sw/2 - MENU_W/2;
    int my = sh - MENU_H - BAR_H - 10;

    menu = XCreateSimpleWindow(
        dpy, root,
        mx,my,MENU_W,MENU_H,
        2, COL_ACCENT, COL_BG
    );

    gc_menu = XCreateGC(dpy, menu, 0, NULL);

    XSelectInput(dpy, menu,
        ExposureMask |
        ButtonPressMask |
        PointerMotionMask |
        LeaveWindowMask
    );

    XMapWindow(dpy, menu);
    draw_menu();

    XEvent e;
    while(1){
        XNextEvent(dpy,&e);

        if(e.type==Expose){
            draw_menu();
        }

        if(e.type==MotionNotify){
            int y = e.xmotion.y;
            int old = hovered;
            hovered = -1;

            for(int i=0;i<app_count;i++){
                int ay = 110 + i*60;
                if(y>=ay && y<=ay+45) hovered=i;
            }

            if(old!=hovered) draw_menu();
        }

        if(e.type==ButtonPress){
            for(int i=0;i<app_count;i++){
                int ay = 110 + i*60;

                if(e.xbutton.y>=ay && e.xbutton.y<=ay+45){
                    if(fork()==0){
                        execl("/bin/sh","sh","-c",apps[i].cmd,NULL);
                        exit(0);
                    }

                    XDestroyWindow(dpy, menu);
                    return;
                }
            }
        }

        if(e.type==LeaveNotify){
            hovered=-1;
            draw_menu();
        }
    }
}

/* =========================
   DRAW TASKBAR
========================= */
void draw_bar(int hover){
    fill(bar, gc_bar, 0,0,sw,BAR_H, COL_BG);

    int btn_x = sw/2 - 20;

    fill(bar, gc_bar,
         btn_x,6,40,36,
         hover?COL_BTN_HOV:COL_BTN);

    draw_text(bar,gc_bar,btn_x+8,28,"☰");

    time_t t=time(NULL);
    struct tm *tm=localtime(&t);
    char buf[64];
    strftime(buf,sizeof(buf),"%H:%M",tm);

    draw_text(bar,gc_bar,sw-80,28,buf);

    XFlush(dpy);
}

/* =========================
   MAIN
========================= */
int main(){
    dpy = XOpenDisplay(NULL);
    if(!dpy) return 1;

    root = DefaultRootWindow(dpy);
    sw = DisplayWidth(dpy,0);
    sh = DisplayHeight(dpy,0);

    gc_bar = XCreateGC(dpy,root,0,NULL);

    bar = XCreateSimpleWindow(
        dpy, root,
        0, sh-BAR_H,
        sw, BAR_H,
        0,0,COL_BG
    );

    XSelectInput(dpy, bar,
        ExposureMask |
        ButtonPressMask |
        PointerMotionMask |
        LeaveWindowMask
    );

    XMapWindow(dpy, bar);

    int hover=0;
    int btn_x = sw/2 - 20;

    XEvent e;

    draw_bar(0);

    while(1){
        while(XPending(dpy)){
            XNextEvent(dpy,&e);

            if(e.type==Expose){
                draw_bar(hover);
            }

            if(e.type==MotionNotify){
                int mx=e.xmotion.x;
                int my=e.xmotion.y;

                int h = (mx>=btn_x && mx<=btn_x+40 &&
                         my>=6 && my<=42);

                if(h!=hover){
                    hover=h;
                    draw_bar(hover);
                }
            }

            if(e.type==ButtonPress){
                int mx=e.xbutton.x;
                int my=e.xbutton.y;

                if(mx>=btn_x && mx<=btn_x+40){
                    open_menu();
                    draw_bar(0);
                }
            }

            if(e.type==LeaveNotify){
                hover=0;
                draw_bar(0);
            }
        }

        usleep(10000);
    }
}
