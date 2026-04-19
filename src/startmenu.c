#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xft/Xft.h>
#include <X11/keysym.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <Imlib2.h>

#define WIDTH       360
#define HEIGHT      480
#define COL_BG      0x1e0038
#define COL_PANEL   0x150028
#define COL_BTN     0x2d0057
#define COL_HOV     0x6a0dad
#define COL_TEXT    0xffffff
#define COL_DIM     0xaaaaaa
#define COL_ACCENT  0x6a0dad
#define COL_SEARCH  0x2a0040
#define COL_POWER   0xaa3333

Display* dpy;
Window root, win;
GC gc;
int screen;
Visual* visual;
Colormap colormap;
XftFont* font;
XftFont* font_big;
XftFont* font_small;
XftDraw* xft_draw;

int hovered = -1;
int power_hovered = 0;
int search_hovered = 0;
Imlib_Image icon_cache[8] = {NULL};  // Cache for loaded icons

typedef struct {
    char* name;
    char* icon;
    char* cmd;
} App;

char* icon_paths[] = {
    "/home/deen/RealGorillaOS/icons/terminal.png",   // Terminal
    "/home/deen/RealGorillaOS/icons/files.png",      // Files
    "/home/deen/RealGorillaOS/icons/falkon.png",     // Firefox (using falkon icon?)
    "/home/deen/RealGorillaOS/icons/firefox.png",    // Falkon (using firefox icon?)
    "/home/deen/RealGorillaOS/icons/settings.png",   // Settings
    "/home/deen/RealGorillaOS/icons/appstore.png",   // App Store
    "/home/deen/RealGorillaOS/icons/doom.png",       // Doom
    "/home/deen/RealGorillaOS/icons/supertux.png"    // Supertux
};

App apps[] = {
    {"Terminal",    ">_",       "DISPLAY=:1 xterm"},
    {"Files",       "📁",       "DISPLAY=:1 pcmanfm --no-desktop /home/deen/"},
    {"Firefox",     "🌐",       "firefox-esr"},
    {"Falkon",      "🌐",       "falkon --disable-gpu"},
    {"Settings",    "⚙️",       "/home/deen/RealGorillaOS/src/settings"},
    {"App Store",   "🛍️",       "/home/deen/RealGorillaOS/src/appstore"},
    {"Doom",        "🎮",       "chocolate-doom"},
    {"Supertux",    "🐧",       "supertux2"},

};
int num_apps = 8;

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

void draw_menu() {
    fill_rect(0, 0, WIDTH, HEIGHT, COL_BG);

    /* Header - User info */
    fill_rect(0, 0, WIDTH, 70, COL_PANEL);
    draw_xft(50, 30, "RealGorillaOS", font_big, 255, 255, 255);
    draw_xft(50, 50, "deen", font_small, 180, 180, 180);
    
    /* User avatar circle */
    XSetForeground(dpy, gc, COL_ACCENT);
    XFillArc(dpy, win, gc, 12, 15, 30, 30, 0, 360*64);
    draw_xft(21, 36, "🦍", font, 255, 255, 255);

    /* Search bar */
    int search_y = 85;
    draw_rounded(15, search_y, WIDTH-30, 36, search_hovered ? COL_HOV : COL_SEARCH);
    draw_xft(35, search_y+23, "🔍", font_small, 150, 150, 150);
    draw_xft(55, search_y+23, "Search apps...", font, 150, 150, 150);

    /* App grid - 4 columns */
    int start_y = 140;
    int icon_size = 55;
    int col_width = (WIDTH - 40) / 4;
    
    for(int i = 0; i < num_apps; i++) {
        int col = i % 4;
        int row = i / 4;
        int x = 20 + col * col_width;
        int y = start_y + row * 85;
        
        /* Icon background */
        unsigned long bg_col = (i == hovered) ? COL_HOV : COL_BTN;
        draw_rounded(x, y, icon_size, icon_size, bg_col);
        
        /* Display cached PNG icon */
        if(icon_cache[i]) {
            imlib_context_set_image(icon_cache[i]);
            imlib_context_set_drawable(win);
            imlib_render_image_on_drawable_at_size(x + 8, y + 8, 40, 40);
        } else {
            /* Fallback to text icon */
            draw_xft(x + 12, y + 36, apps[i].icon, font_big, 255, 255, 255);
        }
        
        /* App name */
        draw_xft(x + 5, y + 72, apps[i].name, font_small, 200, 200, 200);
    }

    /* Power button */
    int power_y = HEIGHT - 45;
    unsigned long power_col = power_hovered ? 0xcc5555 : COL_POWER;
    draw_rounded(15, power_y, WIDTH-30, 32, power_col);
    draw_xft(WIDTH/2 - 35, power_y + 22, "⏻  Power Off", font, 255, 255, 255);

    XFlush(dpy);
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
    font_small = XftFontOpenName(dpy, screen, "DejaVu Sans:size=9:antialias=true");
    if(!font) font = XftFontOpenName(dpy, screen, "sans:size=10");
    if(!font_big) font_big = XftFontOpenName(dpy, screen, "sans:size=12");
    if(!font_small) font_small = XftFontOpenName(dpy, screen, "sans:size=9");

    /* Position above taskbar - get actual screen height */
    Screen* scr = ScreenOfDisplay(dpy, screen);
    int screen_height = scr->height;
    int taskbar_height = 40;
    int menu_x = 10;
    int menu_y = screen_height - taskbar_height - HEIGHT - 5;  /* 5px gap above taskbar */
    /* Initialize Imlib2 for PNG icons */
    imlib_context_set_display(dpy);
    imlib_context_set_visual(visual);
    imlib_context_set_colormap(colormap);
    
    win = XCreateSimpleWindow(dpy, root, menu_x, menu_y, WIDTH, HEIGHT, 2, COL_HOV, COL_BG);
    XStoreName(dpy, win, "StartMenu");
    xft_draw = XftDrawCreate(dpy, win, visual, colormap);

    XSelectInput(dpy, win, ExposureMask | KeyPressMask | ButtonPressMask | PointerMotionMask | LeaveWindowMask);
    XMapWindow(dpy, win);
    XFlush(dpy);
    
    /* Preload all icons once */
    for(int i = 0; i < num_apps; i++) {
        icon_cache[i] = imlib_load_image(icon_paths[i]);
    }
    
    draw_menu();

    XEvent e;
    while(1) {
        XNextEvent(dpy, &e);
        
        if(e.type == Expose) {
            draw_menu();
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
        /* LeaveNotify disabled - caused flickering */
        else if(e.type == MotionNotify) {
            int mx = e.xmotion.x;
            int my = e.xmotion.y;
            int old_hover = hovered;
            int old_power = power_hovered;
            int old_search = search_hovered;
            
            hovered = -1;
            power_hovered = 0;
            search_hovered = 0;
            
            /* Search bar hover */
            if(my >= 85 && my <= 121 && mx >= 15 && mx <= WIDTH-15) {
                search_hovered = 1;
            }
            
            /* Power button hover */
            if(my >= HEIGHT-45 && my <= HEIGHT-13 && mx >= 15 && mx <= WIDTH-15) {
                power_hovered = 1;
            }
            
            /* App grid hover */
            int start_y = 140;
            int icon_size = 60;
            int col_width = (WIDTH - 40) / 4;
            
            for(int i = 0; i < num_apps; i++) {
                int col = i % 4;
                int row = i / 4;
                int x = 20 + col * col_width;
                int y = start_y + row * 85;
                
                if(mx >= x && mx <= x+icon_size && my >= y && my <= y+icon_size) {
                    hovered = i;
                    break;
                }
            }
            
            if(hovered != old_hover || power_hovered != old_power || search_hovered != old_search) {
                draw_menu();
            }
        }
        else if(e.type == ButtonPress) {
            int bx = e.xbutton.x;
            int by = e.xbutton.y;
            
            /* Search bar click */
            if(by >= 85 && by <= 121 && bx >= 15 && bx <= WIDTH-15) {
                system("DISPLAY=:1 /home/deen/RealGorillaOS/src/search &");
                XDestroyWindow(dpy, win);
                XCloseDisplay(dpy);
                exit(0);
            }
            
            /* Power button click */
            if(by >= HEIGHT-45 && by <= HEIGHT-13 && bx >= 15 && bx <= WIDTH-15) {
                system("poweroff");
                XDestroyWindow(dpy, win);
                XCloseDisplay(dpy);
                exit(0);
            }
            
            /* App grid clicks */
            int start_y = 140;
            int icon_size = 60;
            int col_width = (WIDTH - 40) / 4;
            
            for(int i = 0; i < num_apps; i++) {
                int col = i % 4;
                int row = i / 4;
                int x = 20 + col * col_width;
                int y = start_y + row * 85;
                
                if(bx >= x && bx <= x+icon_size && by >= y && by <= y+icon_size) {
                    char cmd[256];
                    snprintf(cmd, sizeof(cmd), "DISPLAY=:1 %s &", apps[i].cmd);
                    system(cmd);
                    XDestroyWindow(dpy, win);
                    XCloseDisplay(dpy);
                    exit(0);
                }
            }
            
            /* Click outside does nothing - only Escape closes */
        }
    }
    return 0;
}
