#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xft/Xft.h>
#include <X11/keysym.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define COL_BG      0x1e0038
#define COL_PANEL   0x150028
#define COL_BTN     0x2d0057
#define COL_HOV     0x6a0dad
#define COL_ACTIVE  0x8800ff
#define COL_TEXT    0xffffff
#define COL_DIM     0xaaaaaa
#define COL_GREEN   0x00cc66
#define COL_RED     0xff4444
#define WIDTH       700
#define HEIGHT      500

Display* dpy;
Window root, win;
GC gc;
int screen, sw, sh;
Visual* visual;
Colormap colormap;
XftFont* font;
XftFont* font_big;
XftDraw* xft_draw;

int current_tab = 0; /* 0=wallpaper 1=display 2=sound 3=user */
int hovered_item = -1;

/* Wallpaper options */
char* wallpapers[] = {
    "Current",
    "Dark Purple",
    "Black",
    "Dark Blue",
};
char* wallpaper_cmds[] = {
    "feh --bg-fill /home/deen/RealGorillaOS/wallpaper.jpg",
    "xsetroot -solid '#1e0038'",
    "xsetroot -solid '#000000'",
    "xsetroot -solid '#000033'",
};
int num_wallpapers = 4;

/* Display options */
char* resolutions[] = {
    "1280x720",
    "1024x768",
    "800x600",
    "1920x1080",
};
int num_res = 4;

void fill_rect(int x, int y, int w, int h, unsigned long col) {
    XSetForeground(dpy, gc, col);
    XFillRectangle(dpy, win, gc, x, y, w, h);
}

void draw_xft(int x, int y, const char* text, XftFont* f, int r, int g, int b) {
    XftColor col;
    XRenderColor rc = { r*257, g*257, b*257, 0xffff };
    XftColorAllocValue(dpy, visual, colormap, &rc, &col);
    XftDrawString8(xft_draw, &col, f, x, y, (XftChar8*)text, strlen(text));
    XftColorFree(dpy, visual, colormap, &col);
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

void draw_settings() {
    /* Background */
    fill_rect(0, 0, WIDTH, HEIGHT, COL_BG);

    /* Left panel */
    fill_rect(0, 0, 160, HEIGHT, COL_PANEL);

    /* Title */
    draw_xft(10, 30, "Settings", font_big, 255, 255, 255);
    XSetForeground(dpy, gc, COL_HOV);
    XDrawLine(dpy, win, gc, 10, 40, 150, 40);

    /* Tabs */
    char* tabs[] = {"Wallpaper", "Display", "Sound", "User"};
    char* icons[] = {"🖼", "🖥", "🔊", "👤"};
    for(int i=0; i<4; i++) {
        int ty = 60 + i*55;
        draw_rounded(5, ty, 150, 42,
                     i==current_tab ? COL_HOV : (i==hovered_item ? COL_BTN : COL_PANEL));
        draw_xft(20, ty+26, tabs[i], font_big,
                 i==current_tab ? 255 : 170,
                 i==current_tab ? 255 : 170,
                 i==current_tab ? 255 : 170);
    }

    /* Content area */
    int cx = 175;
    int cy = 20;

    if(current_tab == 0) {
        /* Wallpaper */
        draw_xft(cx, cy+25, "Wallpaper", font_big, 255, 255, 255);
        draw_xft(cx, cy+45, "Choose your desktop background", font, 150, 150, 150);

        for(int i=0; i<num_wallpapers; i++) {
            int wy = cy + 70 + i*55;
            draw_rounded(cx, wy, WIDTH-cx-15, 42, COL_BTN);
            draw_xft(cx+15, wy+26, wallpapers[i], font_big, 255, 255, 255);
            /* Apply button */
            draw_rounded(WIDTH-80, wy+8, 60, 26, COL_HOV);
            draw_xft(WIDTH-68, wy+25, "Apply", font, 255, 255, 255);
        }

        /* Custom wallpaper */
        int wy = cy + 70 + num_wallpapers*55;
        draw_rounded(cx, wy, WIDTH-cx-15, 42, COL_BTN);
        draw_xft(cx+15, wy+26, "Custom image path...", font_big, 100, 100, 100);
    }
    else if(current_tab == 1) {
        /* Display */
        draw_xft(cx, cy+25, "Display", font_big, 255, 255, 255);
        draw_xft(cx, cy+45, "Screen resolution settings", font, 150, 150, 150);

        for(int i=0; i<num_res; i++) {
            int ry = cy + 70 + i*55;
            draw_rounded(cx, ry, WIDTH-cx-15, 42, COL_BTN);
            draw_xft(cx+15, ry+26, resolutions[i], font_big, 255, 255, 255);
            draw_rounded(WIDTH-80, ry+8, 60, 26, COL_HOV);
            draw_xft(WIDTH-65, ry+25, "Set", font, 255, 255, 255);
        }
    }
    else if(current_tab == 2) {
        /* Sound */
        draw_xft(cx, cy+25, "Sound", font_big, 255, 255, 255);
        draw_xft(cx, cy+45, "Audio settings", font, 150, 150, 150);

        /* Volume slider */
        draw_xft(cx, cy+80, "Master Volume", font, 200, 200, 200);
        fill_rect(cx, cy+95, WIDTH-cx-15, 8, COL_BTN);
        fill_rect(cx, cy+95, (WIDTH-cx-15)*3/4, 8, COL_HOV);
        XSetForeground(dpy, gc, COL_ACTIVE);
        XFillArc(dpy, win, gc, cx+(WIDTH-cx-15)*3/4-8, cy+91, 16, 16, 0, 360*64);
        draw_xft(cx, cy+125, "75%", font, 200, 200, 200);

        /* Mute button */
        draw_rounded(cx, cy+150, 100, 36, COL_BTN);
        draw_xft(cx+15, cy+173, "Mute", font_big, 255, 255, 255);

        draw_xft(cx, cy+210, "Output Device", font, 200, 200, 200);
        draw_rounded(cx, cy+225, WIDTH-cx-15, 42, COL_BTN);
        draw_xft(cx+15, cy+251, "Default Audio Output", font_big, 255, 255, 255);
    }
    else if(current_tab == 3) {
        /* User */
        draw_xft(cx, cy+25, "User Settings", font_big, 255, 255, 255);
        draw_xft(cx, cy+45, "Manage your account", font, 150, 150, 150);

        /* Avatar */
        XSetForeground(dpy, gc, COL_HOV);
        XFillArc(dpy, win, gc, cx, cy+65, 60, 60, 0, 360*64);
        draw_xft(cx+18, cy+103, "DE", font_big, 255, 255, 255);

        draw_xft(cx+75, cy+80, "deen", font_big, 255, 255, 255);
        draw_xft(cx+75, cy+100, "Administrator", font, 150, 150, 150);

        /* Change password */
        draw_xft(cx, cy+145, "Change Password", font, 200, 200, 200);
        draw_rounded(cx, cy+160, WIDTH-cx-15, 38, COL_BTN);
        draw_xft(cx+15, cy+184, "New password...", font_big, 100, 100, 100);

        draw_rounded(cx, cy+210, 140, 36, COL_HOV);
        draw_xft(cx+15, cy+233, "Update Password", font, 255, 255, 255);

        /* About */
        XSetForeground(dpy, gc, COL_BTN);
        XFillRectangle(dpy, win, gc, cx, cy+270, WIDTH-cx-15, 1);
        draw_xft(cx, cy+290, "RealGorillaOS v1.5", font, 150, 150, 150);
        draw_xft(cx, cy+310, "Built with love and gorillas", font, 100, 100, 100);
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
    sw       = WIDTH;
    sh       = HEIGHT;
    gc       = XCreateGC(dpy, root, 0, NULL);

    font     = XftFontOpenName(dpy, screen, "DejaVu Sans:size=10:antialias=true");
    font_big = XftFontOpenName(dpy, screen, "DejaVu Sans:size=12:antialias=true");
    if(!font)     font     = XftFontOpenName(dpy, screen, "sans:size=10");
    if(!font_big) font_big = XftFontOpenName(dpy, screen, "sans:size=12");

    win = XCreateSimpleWindow(dpy, root,
        100, 100, WIDTH, HEIGHT, 2, COL_HOV, COL_BG);
    XStoreName(dpy, win, "Settings");

    xft_draw = XftDrawCreate(dpy, win, visual, colormap);

    XSelectInput(dpy, win,
        ExposureMask|KeyPressMask|ButtonPressMask|PointerMotionMask);
    XMapWindow(dpy, win);
    XFlush(dpy);
    XSync(dpy, False);
    usleep(100000);
    draw_settings();

    XEvent e;
    while(1) {
        XNextEvent(dpy, &e);
        if(e.type==Expose) draw_settings();
        else if(e.type==KeyPress) {
            KeySym key;
            char buf[32];
            XLookupString(&e.xkey, buf, sizeof(buf), &key, NULL);
            if(key==XK_Escape) { XDestroyWindow(dpy,win); XCloseDisplay(dpy); exit(0); }
        }
        else if(e.type==MotionNotify) {
            int old = hovered_item;
            hovered_item = -1;
            for(int i=0; i<4; i++) {
                int ty = 60 + i*55;
                if(e.xmotion.x>=5 && e.xmotion.x<=155 &&
                   e.xmotion.y>=ty && e.xmotion.y<=ty+42)
                    hovered_item = i;
            }
            if(old != hovered_item) draw_settings();
        }
        else if(e.type==ButtonPress) {
            /* Tab clicks */
            for(int i=0; i<4; i++) {
                int ty = 60 + i*55;
                if(e.xbutton.x>=5 && e.xbutton.x<=155 &&
                   e.xbutton.y>=ty && e.xbutton.y<=ty+42) {
                    current_tab = i;
                    draw_settings();
                }
            }
            /* Wallpaper apply buttons */
            if(current_tab == 0) {
                for(int i=0; i<num_wallpapers; i++) {
                    int wy = 20 + 70 + i*55;
                    if(e.xbutton.x>=WIDTH-85 && e.xbutton.x<=WIDTH-15 &&
                       e.xbutton.y>=wy+5 && e.xbutton.y<=wy+40) {
                        char cmd[512];
                        snprintf(cmd, sizeof(cmd), "DISPLAY=:1 %s", wallpaper_cmds[i]);
                        system(cmd);
                    }
                }
            }
        }
    }
    return 0;
}
