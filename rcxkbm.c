#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/time.h>
#include <math.h>
#include <ncurses.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>

#define MOUSE_SCALE 3  // Multiplier for mouse movement sensitivity

typedef enum {
    MODE_NORMAL,
    MODE_MENU
} Mode;

typedef enum {
    MOUSE_ABSOLUTE,  // Mouse position maps to screen position
    MOUSE_RELATIVE   // Mouse movement speed controls cursor (trackpad-like)
} MouseMode;

typedef struct {
    Display *display;
    Mode mode;
    Mode prev_mode;
    MouseMode mouse_mode;
    int menu_selected;
    int last_mouse_x;
    int last_mouse_y;
    int last_time_ms;  // For velocity calculation
    int screen_width;
    int screen_height;
    int running;
} AppState;

const char *menu_items[] = {
    "Alt+Tab",
    "Super key",
    "Ctrl+C",
    "Ctrl+D",
    "Ctrl+Z",
    "Right Click",
    "Middle Click"
};
const int menu_size = 7;

int get_time_ms() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

void send_key_combo(Display *display, const char *combo) {
    // Simple key combo sending - extend as needed
    if (strcmp(combo, "Alt+Tab") == 0) {
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Alt_L), True, CurrentTime);
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Tab), True, CurrentTime);
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Tab), False, CurrentTime);
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Alt_L), False, CurrentTime);
    } else if (strcmp(combo, "Super key") == 0) {
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Super_L), True, CurrentTime);
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Super_L), False, CurrentTime);
    } else if (strcmp(combo, "Ctrl+C") == 0) {
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Control_L), True, CurrentTime);
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_c), True, CurrentTime);
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_c), False, CurrentTime);
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Control_L), False, CurrentTime);
    } else if (strcmp(combo, "Ctrl+D") == 0) {
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Control_L), True, CurrentTime);
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_d), True, CurrentTime);
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_d), False, CurrentTime);
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Control_L), False, CurrentTime);
    } else if (strcmp(combo, "Ctrl+Z") == 0) {
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Control_L), True, CurrentTime);
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_z), True, CurrentTime);
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_z), False, CurrentTime);
        XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Control_L), False, CurrentTime);
    } else if (strcmp(combo, "Right Click") == 0) {
        XTestFakeButtonEvent(display, 3, True, CurrentTime);
        XTestFakeButtonEvent(display, 3, False, CurrentTime);
    } else if (strcmp(combo, "Middle Click") == 0) {
        XTestFakeButtonEvent(display, 2, True, CurrentTime);
        XTestFakeButtonEvent(display, 2, False, CurrentTime);
    }
    XFlush(display);
}

void draw_ui(AppState *state) {
    clear();
    
    switch (state->mode) {
        case MODE_NORMAL:
            attron(A_BOLD);
            mvprintw(0, 0, "[MOUSE: %s]", 
                    state->mouse_mode == MOUSE_ABSOLUTE ? "ABSOLUTE" : "RELATIVE");
            attroff(A_BOLD);
            printw(" (F3: MENU | F4: TOGGLE MODE | F10: QUIT)");
            mvprintw(2, 0, "Mouse and keyboard active - move mouse or type to control remote");
            break;
            
        case MODE_MENU:
            attron(A_BOLD);
            mvprintw(0, 0, "[MENU]");
            attroff(A_BOLD);
            printw(" (F3: CLOSE | F10: QUIT)");
            mvprintw(2, 0, "Use arrow keys to navigate, Enter to select:");
            
            for (int i = 0; i < menu_size; i++) {
                if (i == state->menu_selected) {
                    attron(A_REVERSE);
                    mvprintw(4 + i, 2, "> %s", menu_items[i]);
                    attroff(A_REVERSE);
                } else {
                    mvprintw(4 + i, 2, "  %s", menu_items[i]);
                }
            }
            break;
    }
    
    refresh();
}

void handle_mouse_event(AppState *state, MEVENT *event) {
    if (state->mode != MODE_NORMAL) return;
    
    int current_time = get_time_ms();
    int time_delta = current_time - state->last_time_ms;
    
    // Avoid division by zero and too small deltas
    if (time_delta < 1) time_delta = 1;
    
    if (state->mouse_mode == MOUSE_ABSOLUTE) {
        // Absolute mode: map terminal position to screen position
        int max_y, max_x;
        getmaxyx(stdscr, max_y, max_x);
        
        // Map terminal coordinates to screen coordinates
        int screen_x = (event->x * state->screen_width) / max_x;
        int screen_y = (event->y * state->screen_height) / max_y;
        
        // Move to absolute position
        XTestFakeMotionEvent(state->display, -1, screen_x, screen_y, CurrentTime);
        XFlush(state->display);
        
    } else {
        // Relative mode: mouse movement speed controls cursor (trackpad-like)
        int dx = event->x - state->last_mouse_x;
        int dy = event->y - state->last_mouse_y;
        
        // Calculate velocity (pixels per millisecond)
        float velocity = sqrtf(dx * dx + dy * dy) / (float)time_delta;
        
        // Apply velocity-based scaling: faster movement = larger multiplier
        // Base scale is MOUSE_SCALE, but increases with velocity
        float scale = MOUSE_SCALE * (1.0f + velocity * 2.0f);
        
        // Cap the scale to prevent runaway movement
        if (scale > MOUSE_SCALE * 10) scale = MOUSE_SCALE * 10;
        
        int scaled_dx = (int)(dx * scale);
        int scaled_dy = (int)(dy * scale);
        
        // Move mouse relatively
        if (scaled_dx != 0 || scaled_dy != 0) {
            XTestFakeRelativeMotionEvent(state->display, scaled_dx, scaled_dy, CurrentTime);
            XFlush(state->display);
        }
    }
    
    // Handle button presses (works for both modes)
    if (event->bstate & BUTTON1_PRESSED) {
        XTestFakeButtonEvent(state->display, 1, True, CurrentTime);
        XFlush(state->display);
    }
    if (event->bstate & BUTTON1_RELEASED) {
        XTestFakeButtonEvent(state->display, 1, False, CurrentTime);
        XFlush(state->display);
    }
    
    if (event->bstate & BUTTON2_PRESSED) {
        XTestFakeButtonEvent(state->display, 2, True, CurrentTime);
        XFlush(state->display);
    }
    if (event->bstate & BUTTON2_RELEASED) {
        XTestFakeButtonEvent(state->display, 2, False, CurrentTime);
        XFlush(state->display);
    }
    
    if (event->bstate & BUTTON3_PRESSED) {
        XTestFakeButtonEvent(state->display, 3, True, CurrentTime);
        XFlush(state->display);
    }
    if (event->bstate & BUTTON3_RELEASED) {
        XTestFakeButtonEvent(state->display, 3, False, CurrentTime);
        XFlush(state->display);
    }
    
    state->last_mouse_x = event->x;
    state->last_mouse_y = event->y;
    state->last_time_ms = current_time;
}

void send_key(Display *display, int ch) {
    KeySym keysym = 0;
    unsigned int modifiers = 0;
    
    // Map ncurses key codes to X11 keysyms
    switch (ch) {
        case KEY_BACKSPACE:
        case 127:
            keysym = XK_BackSpace;
            break;
        case KEY_ENTER:
        case '\n':
        case '\r':
            keysym = XK_Return;
            break;
        case KEY_UP:
            keysym = XK_Up;
            break;
        case KEY_DOWN:
            keysym = XK_Down;
            break;
        case KEY_LEFT:
            keysym = XK_Left;
            break;
        case KEY_RIGHT:
            keysym = XK_Right;
            break;
        case KEY_HOME:
            keysym = XK_Home;
            break;
        case KEY_END:
            keysym = XK_End;
            break;
        case KEY_DC:
            keysym = XK_Delete;
            break;
        case 1:  // Ctrl+A
            modifiers = ControlMask;
            keysym = XK_a;
            break;
        case 3:  // Ctrl+C
            modifiers = ControlMask;
            keysym = XK_c;
            break;
        case 22:  // Ctrl+V
            modifiers = ControlMask;
            keysym = XK_v;
            break;
        case 24:  // Ctrl+X
            modifiers = ControlMask;
            keysym = XK_x;
            break;
        case 26:  // Ctrl+Z
            modifiers = ControlMask;
            keysym = XK_z;
            break;
        default:
            if (ch >= 32 && ch < 127) {
                keysym = (KeySym)ch;
            }
            break;
    }
    
    if (keysym != 0) {
        KeyCode keycode = XKeysymToKeycode(display, keysym);
        
        if (modifiers & ControlMask) {
            XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Control_L), True, CurrentTime);
        }
        
        XTestFakeKeyEvent(display, keycode, True, CurrentTime);
        XTestFakeKeyEvent(display, keycode, False, CurrentTime);
        
        if (modifiers & ControlMask) {
            XTestFakeKeyEvent(display, XKeysymToKeycode(display, XK_Control_L), False, CurrentTime);
        }
        
        XFlush(display);
    }
}

int main(int argc, char *argv[]) {
    // Get display from environment or use :0
    const char *display_name = getenv("DISPLAY");
    if (!display_name) {
        display_name = ":0";
    }
    
    // Open X display
    Display *display = XOpenDisplay(display_name);
    if (!display) {
        fprintf(stderr, "Cannot open display %s\n", display_name);
        return 1;
    }
    
    // Check for XTest extension
    int event_base, error_base, major, minor;
    if (!XTestQueryExtension(display, &event_base, &error_base, &major, &minor)) {
        fprintf(stderr, "XTest extension not available\n");
        XCloseDisplay(display);
        return 1;
    }
    
    // Get screen dimensions
    int screen = DefaultScreen(display);
    int screen_width = DisplayWidth(display, screen);
    int screen_height = DisplayHeight(display, screen);
    
    // Initialize ncurses
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    nodelay(stdscr, TRUE);  // Non-blocking input
    
    // Enable mouse events - track all movement and button events
    mousemask(ALL_MOUSE_EVENTS | REPORT_MOUSE_POSITION, NULL);
    mouseinterval(0);  // No click delay
    
    // Print mouse enable sequence for terminals that support it
    printf("\033[?1003h\n");
    fflush(stdout);
    
    AppState state = {
        .display = display,
        .mode = MODE_NORMAL,
        .prev_mode = MODE_NORMAL,
        .mouse_mode = MOUSE_ABSOLUTE,
        .menu_selected = 0,
        .last_mouse_x = 0,
        .last_mouse_y = 0,
        .last_time_ms = get_time_ms(),
        .screen_width = screen_width,
        .screen_height = screen_height,
        .running = 1
    };
    
    draw_ui(&state);
    
    while (state.running) {
        int ch = getch();
        
        if (ch != ERR) {
            if (ch == KEY_F(10)) {
                // Quit
                state.running = 0;
            } else if (ch == KEY_F(3)) {
                // Toggle menu
                if (state.mode == MODE_MENU) {
                    state.mode = state.prev_mode;
                } else {
                    state.prev_mode = state.mode;
                    state.mode = MODE_MENU;
                    state.menu_selected = 0;
                }
                draw_ui(&state);
            } else if (ch == KEY_F(4)) {
                // Toggle mouse mode (absolute vs relative)
                if (state.mode == MODE_NORMAL) {
                    state.mouse_mode = (state.mouse_mode == MOUSE_ABSOLUTE) ? 
                                      MOUSE_RELATIVE : MOUSE_ABSOLUTE;
                    draw_ui(&state);
                }
            } else if (ch == KEY_MOUSE) {
                MEVENT event;
                if (getmouse(&event) == OK) {
                    handle_mouse_event(&state, &event);
                }
            } else {
                // Handle other keys based on mode
                if (state.mode == MODE_MENU) {
                    if (ch == KEY_UP) {
                        state.menu_selected = (state.menu_selected - 1 + menu_size) % menu_size;
                        draw_ui(&state);
                    } else if (ch == KEY_DOWN) {
                        state.menu_selected = (state.menu_selected + 1) % menu_size;
                        draw_ui(&state);
                    } else if (ch == '\n' || ch == KEY_ENTER) {
                        send_key_combo(display, menu_items[state.menu_selected]);
                    }
                } else if (state.mode == MODE_NORMAL) {
                    // In normal mode, send all keyboard input to remote
                    send_key(display, ch);
                }
            }
        }
        
        // Small delay to prevent CPU spinning
        usleep(10000);  // 10ms
    }
    
    // Cleanup
    printf("\033[?1003l\n");  // Disable mouse tracking
    endwin();
    XCloseDisplay(display);
    
    return 0;
}
