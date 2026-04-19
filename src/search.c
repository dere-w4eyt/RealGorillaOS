#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xft/Xft.h>
#include <X11/keysym.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <dirent.h>
#include <ctype.h>
#include <sys/stat.h>

#define WIDTH    500
#define HEIGHT   400
#define COL_BG   0x1e0038
#define COL_BTN  0x2d0057
#define COL_HOV  0x6a0dad
#define COL_TEXT 0xffffff
#define COL_DIM  0xaaaaaa
#define COL_INPUT 0x3d0077
#define MAX_RESULTS 50

Display* dpy;
Window root, win;
GC gc;
int screen;
Visual* visual;
Colormap colormap;
XftFont* font;
XftDraw* xft_draw;

char query[256] = "";
char results[MAX_RESULTS][512];
int num_results = 0;
int hovered = -1;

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

void add_result(const char* type, const char* name, const char* path) {
    if(num_results >= MAX_RESULTS) return;
    
    // Check for duplicates
    for(int i = 0; i < num_results; i++) {
        if(strstr(results[i], name) && strstr(results[i], path)) return;
    }
    
    snprintf(results[num_results], 512, "%s|%s|%s", type, name, path);
    num_results++;
}

void search_binaries(const char* q) {
    const char* paths[] = {"/usr/bin", "/usr/local/bin", "/bin", "/snap/bin", 
                           "/home/deen/.local/bin", "/usr/games"};
    
    for(int p = 0; p < 6 && num_results < MAX_RESULTS; p++) {
        DIR* dir = opendir(paths[p]);
        if(!dir) continue;
        
        struct dirent* entry;
        while((entry = readdir(dir)) && num_results < MAX_RESULTS) {
            if(entry->d_name[0] == '.') continue;
            
            char fullpath[512];
            snprintf(fullpath, sizeof(fullpath), "%s/%s", paths[p], entry->d_name);
            
            struct stat st;
            if(stat(fullpath, &st) == 0 && (st.st_mode & S_IXUSR)) {
                if(strcasestr(entry->d_name, q)) {
                    add_result("APP", entry->d_name, entry->d_name);
                }
            }
        }
        closedir(dir);
    }
}

void search_desktop_files(const char* q) {
    const char* desktop_dirs[] = {
        "/usr/share/applications",
        "/home/deen/.local/share/applications",
        "/var/lib/flatpak/exports/share/applications"
    };
    
    for(int d = 0; d < 3 && num_results < MAX_RESULTS; d++) {
        DIR* dir = opendir(desktop_dirs[d]);
        if(!dir) continue;
        
        struct dirent* entry;
        while((entry = readdir(dir)) && num_results < MAX_RESULTS) {
            if(!strstr(entry->d_name, ".desktop")) continue;
            
            char path[512];
            snprintf(path, sizeof(path), "%s/%s", desktop_dirs[d], entry->d_name);
            
            FILE* f = fopen(path, "r");
            if(!f) continue;
            
            char line[512];
            char name[256] = "";
            char exec[512] = "";
            
            while(fgets(line, sizeof(line), f)) {
                if(strncmp(line, "Name=", 5) == 0) {
                    strcpy(name, line + 5);
                    name[strcspn(name, "\n")] = 0;
                }
                if(strncmp(line, "Exec=", 5) == 0) {
                    strcpy(exec, line + 5);
                    exec[strcspn(exec, "\n%")] = 0;
                }
                if(strncmp(line, "NoDisplay=true", 14) == 0) {
                    name[0] = 0; // Skip hidden entries
                    break;
                }
            }
            fclose(f);
            
            if(name[0] && (strcasestr(name, q) || strcasestr(exec, q))) {
                add_result("APP", name, exec);
            }
        }
        closedir(dir);
    }
}

void search_steam_games(const char* q) {
    char steamapps[512];
    snprintf(steamapps, sizeof(steamapps), "%s/.steam/debian-installation/steamapps/common", getenv("HOME"));
    
    DIR* dir = opendir(steamapps);
    if(!dir) return;
    
    struct dirent* entry;
    while((entry = readdir(dir)) && num_results < MAX_RESULTS) {
        if(entry->d_name[0] == '.') continue;
        if(strcasestr(entry->d_name, q)) {
            char fullpath[1024];
            snprintf(fullpath, sizeof(fullpath), "Steam game: %s", entry->d_name);
            add_result("GAME", entry->d_name, fullpath);
        }
    }
    closedir(dir);
}

void perform_search(const char* q) {
    strcpy(query, q);
    num_results = 0;
    hovered = -1;
    
    if(strlen(q) >= 2) {
        search_desktop_files(q);
        search_binaries(q);
        search_steam_games(q);
    }
}

void launch_result(int index) {
    if(index >= num_results) return;
    
    char type[16], name[256], path[512];
    sscanf(results[index], "%[^|]|%[^|]|%[^\n]", type, name, path);
    
    char cmd[1024];
    if(strcmp(type, "APP") == 0) {
        snprintf(cmd, sizeof(cmd), "DISPLAY=:1 %s &", path);
    } else {
        // For Steam games, just show message for now
        snprintf(cmd, sizeof(cmd), "DISPLAY=:1 xterm -e 'echo %s installed in Steam; read' &", name);
    }
    system(cmd);
}

void draw_search() {
    fill_rect(0, 0, WIDTH, HEIGHT, COL_BG);
    
    draw_rounded(15, 15, WIDTH-30, 36, COL_INPUT);
    draw_xft(25, 38, "🔍", font, 150, 150, 150);
    
    char display_query[280];
    snprintf(display_query, sizeof(display_query), "%s%s", query, 
             (strlen(query) == 0) ? "Search apps and games..." : "");
    draw_xft(50, 38, display_query, font, strlen(query) ? 255 : 150, 255, 150);
    
    for(int i = 0; i < num_results; i++) {
        int y = 65 + i * 35;
        if(y > HEIGHT - 40) break;
        
        if(i == hovered) {
            fill_rect(10, y-2, WIDTH-20, 34, COL_HOV);
        }
        
        char type[16], name[256], path[512];
        sscanf(results[i], "%[^|]|%[^|]|%[^\n]", type, name, path);
        
        char* icon = "📱";
        if(strcmp(type, "GAME") == 0) icon = "🎮";
        
        draw_xft(15, y + 22, icon, font, 255, 255, 255);
        draw_xft(45, y + 22, name, font, 255, 255, 255);
    }
    
    XFlush(dpy);
}

int main() {
    dpy = XOpenDisplay(":1");
    if(!dpy) return 1;
    screen = DefaultScreen(dpy);
    root = RootWindow(dpy, screen);
    visual = DefaultVisual(dpy, screen);
    colormap = DefaultColormap(dpy, screen);
    gc = XCreateGC(dpy, root, 0, NULL);
    
    font = XftFontOpenName(dpy, screen, "DejaVu Sans:size=10:antialias=true");
    if(!font) font = XftFontOpenName(dpy, screen, "sans:size=10");
    
    win = XCreateSimpleWindow(dpy, root, 100, 100, WIDTH, HEIGHT, 2, COL_HOV, COL_BG);
    XStoreName(dpy, win, "Search");
    xft_draw = XftDrawCreate(dpy, win, visual, colormap);
    
    XSelectInput(dpy, win, ExposureMask | KeyPressMask | ButtonPressMask | PointerMotionMask);
    XMapWindow(dpy, win);
    XFlush(dpy);
    draw_search();
    
    XEvent e;
    while(1) {
        XNextEvent(dpy, &e);
        
        if(e.type == Expose) draw_search();
        else if(e.type == KeyPress) {
            KeySym key;
            char buf[32];
            int len = XLookupString(&e.xkey, buf, sizeof(buf)-1, &key, NULL);
            buf[len] = 0;
            
            if(key == XK_Escape) break;
            else if(key == XK_Return && hovered >= 0) {
                launch_result(hovered);
                break;
            }
            else if(key == XK_BackSpace) {
                if(strlen(query) > 0) {
                    query[strlen(query)-1] = 0;
                    perform_search(query);
                    draw_search();
                }
            }
            else if(len > 0 && buf[0] >= 32 && strlen(query) < 250) {
                strcat(query, buf);
                perform_search(query);
                draw_search();
            }
        }
        else if(e.type == ButtonPress) {
            int bx = e.xbutton.x, by = e.xbutton.y;
            
            for(int i = 0; i < num_results; i++) {
                int y = 65 + i * 35;
                if(by >= y-2 && by <= y+32 && bx >= 10 && bx <= WIDTH-10) {
                    launch_result(i);
                    XDestroyWindow(dpy, win);
                    XCloseDisplay(dpy);
                    exit(0);
                }
            }
            
            XDestroyWindow(dpy, win);
            XCloseDisplay(dpy);
            exit(0);
        }
        else if(e.type == MotionNotify) {
            int old = hovered;
            hovered = -1;
            for(int i = 0; i < num_results; i++) {
                int y = 65 + i * 35;
                if(e.xmotion.y >= y-2 && e.xmotion.y <= y+32) {
                    hovered = i;
                    break;
                }
            }
            if(old != hovered) draw_search();
        }
    }
    
    XDestroyWindow(dpy, win);
    XCloseDisplay(dpy);
    return 0;
}
