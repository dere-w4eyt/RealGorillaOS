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
#define COL_TEXT    0xffffff
#define COL_DIM     0xaaaaaa
#define COL_GREEN   0x00cc66
#define COL_ACCENT  0x6a0dad
#define WIDTH       700
#define HEIGHT      520

Display* dpy;
Window root, win;
GC gc;
int screen;
Visual* visual;
Colormap colormap;
XftFont* font;
XftFont* font_big;
XftDraw* xft_draw;

int current_cat = 0;
int hovered = -1;
char status[256] = "Browse and install apps";

typedef struct {
    char* name;
    char* desc;
    char* pkg;
    char* launch;
    char* cat;
} App;

App apps[] = {
    {"Doom",        "Classic FPS game",          "chocolate-doom",  "chocolate-doom",                       "Games"},
    {"Supertux",    "Jump and run platformer",   "supertux",        "supertux2",                            "Games"},
    {"Neverball",   "Tilt the floor ball game",  "neverball",       "neverball",                            "Games"},
    {"Chromium",    "Fast web browser",          "chromium",        "chromium-browser --no-sandbox --disable-gpu-sandbox", "Web"},
    {"Firefox ESR", "Mozilla web browser",       "firefox-esr",     "firefox-esr",                          "Web"},
    {"Lynx",        "Terminal web browser",      "lynx",            "xterm -e lynx",                        "Web"},
    {"VLC",         "Media player",              "vlc",             "vlc",                                  "Media"},
    {"GIMP",        "Image editor",              "gimp",            "gimp",                                 "Tools"},
    {"Htop",        "System monitor",            "htop",            "xterm -e htop",                        "Tools"},
    {"Nano",        "Text editor",               "nano",            "xterm -e nano",                        "Tools"},
    {"Neofetch",    "System info tool",          "neofetch",        "xterm -e neofetch",                    "Tools"},
    {"PCManFM",     "File manager",              "pcmanfm",         "pcmanfm",                              "Tools"},
    {"File Roller", "Archive manager",           "file-roller",     "file-roller",                          "Tools"},
    {"MPV",         "Lightweight media player",  "mpv",             "mpv",                                  "Media"},
    {"Audacity",    "Audio editor",              "audacity",        "audacity",                             "Media"},
};
int num_apps = 15;

char* cats[] = {"All", "Games", "Web", "Tools", "Media"};
int num_cats = 5;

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

void draw_store() {
    fill_rect(0, 0, WIDTH, HEIGHT, COL_BG);

    /* Header */
    fill_rect(0, 0, WIDTH, 50, COL_PANEL);
    draw_xft(15, 32, "RealGorillaOS App Store", font_big, 255, 255, 255);
    draw_xft(WIDTH-200, 32, status, font, 150, 150, 150);

    /* Category tabs */
    int tx = 10;
    for(int i = 0; i < num_cats; i++) {
        int tw = strlen(cats[i]) * 9 + 20;
        draw_rounded(tx, 58, tw, 28, i == current_cat ? COL_HOV : COL_BTN);
        draw_xft(tx+10, 77, cats[i], font, 255, 255, 255);
        tx += tw + 8;
    }

    /* App list */
    int row = 0;
    for(int i = 0; i < num_apps; i++) {
        if(current_cat > 0 && strcmp(apps[i].cat, cats[current_cat]) != 0) continue;
        
        int y = 95 + row * 70;
        if(y > HEIGHT - 80) break;

        draw_rounded(10, y, WIDTH-20, 60, i == hovered ? COL_HOV : COL_BTN);

        XSetForeground(dpy, gc, COL_ACCENT);
        XFillArc(dpy, win, gc, 20, y+15, 30, 30, 0, 360*64);
        char letter[2] = {apps[i].name[0], 0};
        draw_xft(30, y+35, letter, font_big, 255, 255, 255);

        draw_xft(62, y+22, apps[i].name, font_big, 255, 255, 255);
        draw_xft(62, y+40, apps[i].desc, font, 180, 180, 180);

        draw_rounded(WIDTH-130, y+15, 60, 22, COL_PANEL);
        draw_xft(WIDTH-122, y+30, apps[i].cat, font, 150, 150, 150);

        draw_rounded(WIDTH-65, y+12, 55, 28, COL_GREEN);
        draw_xft(WIDTH-55, y+30, "Install", font, 255, 255, 255);

        row++;
    }

    /* Bottom bar */
    fill_rect(0, HEIGHT-35, WIDTH, 35, COL_PANEL);
    draw_xft(15, HEIGHT-12, "RealGorillaOS App Store - powered by apt", font, 100, 100, 100);

    XFlush(dpy);
}

void install_app(const char* name, const char* pkg, const char* launch) {
    snprintf(status, sizeof(status), "Installing %s...", name);
    draw_store();
    
    char cmd[512];
    snprintf(cmd, sizeof(cmd),
        "DISPLAY=:1 xterm -title 'Installing %s' -e 'sudo apt install -y %s && echo Install complete! && %s; echo Press Enter to close; read'",
        name, pkg, launch);
    system(cmd);
    
    snprintf(status, sizeof(status), "%s installed!", name);
    draw_store();
}

int main() {
    dpy = XOpenDisplay(NULL);
    if(!dpy) return 1;
    screen = DefaultScreen(dpy);
    root = RootWindow(dpy, screen);
    visual = DefaultVisual(dpy, screen);
    colormap = DefaultColormap(dpy, screen);
    gc = XCreateGC(dpy, root, 0, NULL);

    font = XftFontOpenName(dpy, screen, "DejaVu Sans:size=10:antialias=true");
    font_big = XftFontOpenName(dpy, screen, "DejaVu Sans:size=12:antialias=true");
    if(!font) font = XftFontOpenName(dpy, screen, "sans:size=10");
    if(!font_big) font_big = XftFontOpenName(dpy, screen, "sans:size=12");

    win = XCreateSimpleWindow(dpy, root, 100, 50, WIDTH, HEIGHT, 2, COL_HOV, COL_BG);
    XStoreName(dpy, win, "App Store");
    xft_draw = XftDrawCreate(dpy, win, visual, colormap);

    XSelectInput(dpy, win, ExposureMask | KeyPressMask | ButtonPressMask | PointerMotionMask);
    XMapWindow(dpy, win);
    XFlush(dpy);
    XSync(dpy, False);
    usleep(100000);
    draw_store();

    XEvent e;
    int dragging = 0;
    int drag_start_x, drag_start_y;
    int win_start_x, win_start_y;
    while(1) {
        XNextEvent(dpy, &e);
        
        if(e.type == Expose) {
            draw_store();
        }
        else if(e.type == KeyPress) {
            KeySym key;
            XLookupString(&e.xkey, NULL, 0, &key, NULL);
            if(key == XK_Escape) {
                XDestroyWindow(dpy, win);
                XCloseDisplay(dpy);
                exit(0);
            }
        }
        else if(e.type == MotionNotify) {
            if(dragging) {
                int new_x = win_start_x + (e.xmotion.x_root - drag_start_x);
                int new_y = win_start_y + (e.xmotion.y_root - drag_start_y);
                printf("DRAG: moving to %d,%d
", new_x, new_y);
                fflush(stdout);
                XMoveWindow(dpy, win, new_x, new_y);
                return;
            }
            int old = hovered;
            hovered = -1;
            int row = 0;
            for(int i = 0; i < num_apps; i++) {
                if(current_cat > 0 && strcmp(apps[i].cat, cats[current_cat]) != 0) continue;
                int y = 95 + row * 70;
                if(e.xmotion.y >= y && e.xmotion.y <= y+60 && 
                   e.xmotion.x >= 10 && e.xmotion.x <= WIDTH-10) {
                    hovered = i;
                    break;
                }
                row++;
            }
            if(old != hovered) draw_store();
        }
        else if(e.type == ButtonPress) {
            int bx = e.xbutton.x;
            int by = e.xbutton.y;
            
            /* Category clicks */
            int tx = 10;
            for(int i = 0; i < num_cats; i++) {
                int tw = strlen(cats[i]) * 9 + 20;
                if(bx >= tx && bx <= tx+tw && by >= 58 && by <= 86) {
                    current_cat = i;
                    hovered = -1;
                    draw_store();
                    break;
                }
                tx += tw + 8;
            }
            
            /* Install button clicks */
            int row = 0;
            for(int i = 0; i < num_apps; i++) {
                if(current_cat > 0 && strcmp(apps[i].cat, cats[current_cat]) != 0) continue;
                int y = 95 + row * 70;
                if(bx >= WIDTH-65 && bx <= WIDTH-10 && by >= y+12 && by <= y+40) {
                    install_app(apps[i].name, apps[i].pkg, apps[i].launch);
                    break;
                }
                row++;
            }
        }
        else if(e.type == ButtonRelease) {
            dragging = 0;
        }
    }
    return 0;
}
