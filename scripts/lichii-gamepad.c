/*
 * lichii-gamepad — Modern Translucent ARGB Multi-Touch Gamepad Overlay for Termux:X11
 *
 * Features:
 * - True 10-finger simultaneous multi-touch via XInput 2.2 (XI_TouchBegin/Update/End):
 *   run + jump + spin + camera simultaneously, plus smooth D-Pad slide-to-turn!
 * - True 32-bit ARGB Cairo vector glassmorphism UI (translucent circular buttons,
 *   neon accents, completely click-through empty space via XFixesSetWindowShapeRegion!)
 * - Automatic Portrait <-> Landscape responsiveness via XRRScreenChangeNotify / ConfigureNotify:
 *   never overlaps center video; clean translucent HUD floating at screen edges.
 * - Zero focus-steal (override_redirect=True, never takes keyboard focus).
 */

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#include <X11/extensions/XInput2.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/shape.h>
#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef enum {
    BTN_UP = 0,
    BTN_DOWN,
    BTN_LEFT,
    BTN_RIGHT,
    BTN_A,
    BTN_B,
    BTN_X,
    BTN_Y,
    BTN_L,
    BTN_R,
    BTN_ZL,
    BTN_ZR,
    BTN_MINUS,
    BTN_PLUS,
    BTN_TOGGLE,
    BTN_COUNT
} BtnId;

typedef struct {
    BtnId id;
    const char *label;
    int shape; /* 0 = circle, 1 = pill */
    double cx, cy;
    double r;      /* radius for circle */
    double w, h;   /* width/height for pill */
    double ar, ag, ab; /* accent RGB */
    KeySym keys_switch[2];
    KeySym keys_sdl[2];
    int active;
} PadButton;

typedef struct {
    int active;
    int touch_id; /* -1 for mouse pointer fallback, >=0 for XI2 touch detail */
    BtnId btn;
} ActiveTouch;

#define MAX_TOUCHES 32

static Display *dpy = NULL;
static int screen_num = 0;
static Window root_win = 0;
static Window overlay_win = 0;
static Visual *argb_visual = NULL;
static Colormap argb_cmap = 0;
static cairo_surface_t *surface = NULL;
static cairo_t *cr = NULL;

static int scr_w = 720;
static int scr_h = 1488;
static int xi_opcode = -1;
static int minimized = 0;
static int target_is_srb2 = 0;
static Window target_game_win = 0;
static time_t last_win_scan = 0;

static PadButton buttons[BTN_COUNT];
static ActiveTouch touches[MAX_TOUCHES];
static int key_refcount[256];

static int x_err_ignore(Display *d, XErrorEvent *e) {
    (void)d; (void)e;
    return 0;
}

static int str_contains_ci(const char *hay, const char *needle) {
    if (!hay || !needle) return 0;
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p; p++) {
        if (strncasecmp(p, needle, nlen) == 0) return 1;
    }
    return 0;
}

static void scan_tree_for_game(Window w, Window *found_srb2, Window *found_other) {
    if (w == overlay_win) return;
    XWindowAttributes attr;
    if (!XGetWindowAttributes(dpy, w, &attr) || attr.map_state != IsViewable)
        return;

    char *name = NULL;
    if (XFetchName(dpy, w, &name) && name) {
        if (str_contains_ci(name, "SRB2") || str_contains_ci(name, "Sonic Robo Blast")) {
            *found_srb2 = w;
        } else if (str_contains_ci(name, "Lichii") || str_contains_ci(name, "Handheld") ||
                   str_contains_ci(name, "Docked") || str_contains_ci(name, "2048") ||
                   str_contains_ci(name, "Tetris") || str_contains_ci(name, "Minesweeper") ||
                   str_contains_ci(name, "Meritous") || str_contains_ci(name, "2Planes") ||
                   str_contains_ci(name, "Pong") || str_contains_ci(name, "SIMON") ||
                   str_contains_ci(name, "dino") || str_contains_ci(name, "Space")) {
            *found_other = w;
        }
        XFree(name);
    }

    Window r, parent, *children = NULL;
    unsigned int nchildren = 0;
    if (XQueryTree(dpy, w, &r, &parent, &children, &nchildren)) {
        for (unsigned int i = 0; i < nchildren; i++) {
            scan_tree_for_game(children[i], found_srb2, found_other);
        }
        if (children) XFree(children);
    }
}

static void refresh_game_target(int force) {
    time_t now = time(NULL);
    if (!force && (now - last_win_scan < 2) && target_game_win != 0)
        return;
    last_win_scan = now;

    Window srb2_w = 0, other_w = 0;
    scan_tree_for_game(root_win, &srb2_w, &other_w);
    if (srb2_w) {
        target_game_win = srb2_w;
        target_is_srb2 = 1;
    } else if (other_w) {
        target_game_win = other_w;
        target_is_srb2 = 0;
    }
}

static void ensure_game_focus(void) {
    Window cur_focus = None;
    int revert = 0;
    XGetInputFocus(dpy, &cur_focus, &revert);
    if ((cur_focus == None || cur_focus == PointerRoot || cur_focus == root_win || cur_focus == overlay_win) && target_game_win) {
        XSetInputFocus(dpy, target_game_win, RevertToParent, CurrentTime);
    }
}

static void set_button_keys_state(BtnId b, int pressed) {
    if (b < 0 || b >= BTN_TOGGLE) return;
    refresh_game_target(0);
    ensure_game_focus();

    KeySym *syms = target_is_srb2 ? buttons[b].keys_sdl : buttons[b].keys_switch;
    for (int i = 0; i < 2; i++) {
        if (syms[i] == NoSymbol) continue;
        unsigned int kc = XKeysymToKeycode(dpy, syms[i]);
        if (kc == 0 || kc >= 256) continue;
        if (pressed) {
            if (key_refcount[kc] == 0) {
                XTestFakeKeyEvent(dpy, kc, True, CurrentTime);
            }
            key_refcount[kc]++;
        } else {
            if (key_refcount[kc] > 0) {
                key_refcount[kc]--;
                if (key_refcount[kc] == 0) {
                    XTestFakeKeyEvent(dpy, kc, False, CurrentTime);
                }
            }
        }
    }
    XFlush(dpy);
}

static void release_all_keys(void) {
    for (int kc = 0; kc < 256; kc++) {
        if (key_refcount[kc] > 0) {
            XTestFakeKeyEvent(dpy, kc, False, CurrentTime);
            key_refcount[kc] = 0;
        }
    }
    for (int i = 0; i < MAX_TOUCHES; i++) touches[i].active = 0;
    for (int b = 0; b < BTN_COUNT; b++) buttons[b].active = 0;
    XFlush(dpy);
}

static void init_button_defs(void) {
    memset(buttons, 0, sizeof(buttons));

    /* D-Pad */
    buttons[BTN_UP]    = (PadButton){BTN_UP,    "▲", 0, 0,0,0,0,0, 0.55, 0.78, 1.00, {XK_Up, XK_w},    {XK_Up, NoSymbol}, 0};
    buttons[BTN_DOWN]  = (PadButton){BTN_DOWN,  "▼", 0, 0,0,0,0,0, 0.55, 0.78, 1.00, {XK_Down, XK_s},  {XK_Down, NoSymbol}, 0};
    buttons[BTN_LEFT]  = (PadButton){BTN_LEFT,  "◀", 0, 0,0,0,0,0, 0.55, 0.78, 1.00, {XK_Left, XK_a},  {XK_Left, NoSymbol}, 0};
    buttons[BTN_RIGHT] = (PadButton){BTN_RIGHT, "▶", 0, 0,0,0,0,0, 0.55, 0.78, 1.00, {XK_Right, XK_d}, {XK_Right, NoSymbol}, 0};

    /* Action buttons (Switch colors, translucent glass) */
    buttons[BTN_A] = (PadButton){BTN_A, "A", 0, 0,0,0,0,0, 0.30, 0.92, 0.65, {XK_c, NoSymbol}, {XK_space, XK_Return}, 0};
    buttons[BTN_B] = (PadButton){BTN_B, "B", 0, 0,0,0,0,0, 1.00, 0.38, 0.52, {XK_x, NoSymbol}, {XK_Shift_L, NoSymbol}, 0};
    buttons[BTN_X] = (PadButton){BTN_X, "X", 0, 0,0,0,0,0, 0.38, 0.66, 1.00, {XK_v, NoSymbol}, {XK_Control_R, NoSymbol}, 0};
    buttons[BTN_Y] = (PadButton){BTN_Y, "Y", 0, 0,0,0,0,0, 0.98, 0.82, 0.32, {XK_z, NoSymbol}, {XK_v, NoSymbol}, 0};

    /* Shoulders & System */
    buttons[BTN_ZL]    = (PadButton){BTN_ZL,    "ZL", 1, 0,0,0,0,0, 0.70, 0.75, 0.92, {XK_r, NoSymbol}, {XK_r, NoSymbol}, 0};
    buttons[BTN_L]     = (PadButton){BTN_L,     "L",  1, 0,0,0,0,0, 0.70, 0.75, 0.92, {XK_q, NoSymbol}, {XK_a, NoSymbol}, 0};
    buttons[BTN_MINUS] = (PadButton){BTN_MINUS, "−",  1, 0,0,0,0,0, 0.85, 0.85, 0.95, {XK_n, NoSymbol}, {XK_Escape, NoSymbol}, 0};
    buttons[BTN_PLUS]  = (PadButton){BTN_PLUS,  "+",  1, 0,0,0,0,0, 0.85, 0.85, 0.95, {XK_m, NoSymbol}, {XK_Return, NoSymbol}, 0};
    buttons[BTN_R]     = (PadButton){BTN_R,     "R",  1, 0,0,0,0,0, 0.70, 0.75, 0.92, {XK_e, NoSymbol}, {XK_d, NoSymbol}, 0};
    buttons[BTN_ZR]    = (PadButton){BTN_ZR,    "ZR", 1, 0,0,0,0,0, 0.70, 0.75, 0.92, {XK_t, NoSymbol}, {XK_Tab, NoSymbol}, 0};

    /* HUD Toggle pill (top-right subtle pill to hide/show pad anytime) */
    buttons[BTN_TOGGLE] = (PadButton){BTN_TOGGLE, "PAD", 1, 0,0,0,0,0, 1.00, 0.48, 0.68, {NoSymbol, NoSymbol}, {NoSymbol, NoSymbol}, 0};
}

static void update_input_shape_mask(void) {
    /* Only intercept touches directly over the buttons! All empty video area is 100% click-through! */
    XRectangle rects[BTN_COUNT + 2];
    int n = 0;

    for (int i = 0; i < BTN_COUNT; i++) {
        if (minimized && i != BTN_TOGGLE) continue;
        PadButton *b = &buttons[i];
        int pad = 10; /* generous touch hit margin */
        if (b->shape == 0) {
            rects[n].x = (short)(b->cx - b->r - pad);
            rects[n].y = (short)(b->cy - b->r - pad);
            rects[n].width  = (unsigned short)(2 * (b->r + pad));
            rects[n].height = (unsigned short)(2 * (b->r + pad));
        } else {
            rects[n].x = (short)(b->cx - b->w / 2.0 - pad);
            rects[n].y = (short)(b->cy - b->h / 2.0 - pad);
            rects[n].width  = (unsigned short)(b->w + 2 * pad);
            rects[n].height = (unsigned short)(b->h + 2 * pad);
        }
        n++;
    }

    XserverRegion region = XFixesCreateRegion(dpy, rects, n);
    XFixesSetWindowShapeRegion(dpy, overlay_win, ShapeInput, 0, 0, region);
    XFixesDestroyRegion(dpy, region);
}

static void compute_layout(void) {
    int landscape = (scr_w > scr_h);
    double min_dim = landscape ? scr_h : scr_w;

    /* Button sizes scaled ergonomically for mobile thumbs */
    double r_main = landscape ? fmin(52.0, min_dim * 0.075) : fmin(54.0, min_dim * 0.076);
    double spread = r_main * 1.92;

    double dpad_cx, dpad_cy, abxy_cx, abxy_cy;

    if (landscape) {
        /* Landscape: ergonomic split translucent controls tucked into bottom-left & bottom-right corners */
        dpad_cx = 32.0 + spread + r_main;
        dpad_cy = scr_h - 32.0 - spread - r_main;

        abxy_cx = scr_w - 32.0 - spread - r_main;
        abxy_cy = scr_h - 32.0 - spread - r_main;

        /* Left shoulders above D-Pad */
        double sy = dpad_cy - spread - r_main - 42.0;
        buttons[BTN_ZL].cx = dpad_cx - 56.0; buttons[BTN_ZL].cy = sy; buttons[BTN_ZL].w = 86; buttons[BTN_ZL].h = 44;
        buttons[BTN_L].cx  = dpad_cx + 56.0; buttons[BTN_L].cy  = sy; buttons[BTN_L].w  = 86; buttons[BTN_L].h  = 44;

        /* Right shoulders above ABXY */
        buttons[BTN_R].cx  = abxy_cx - 56.0; buttons[BTN_R].cy  = sy; buttons[BTN_R].w  = 86; buttons[BTN_R].h  = 44;
        buttons[BTN_ZR].cx = abxy_cx + 56.0; buttons[BTN_ZR].cy = sy; buttons[BTN_ZR].w = 86; buttons[BTN_ZR].h = 44;

        /* Minus / Plus tucked near bottom inner edges */
        buttons[BTN_MINUS].cx = dpad_cx + spread + r_main + 48.0;
        buttons[BTN_MINUS].cy = scr_h - 52.0;
        buttons[BTN_MINUS].w = 64; buttons[BTN_MINUS].h = 42;

        buttons[BTN_PLUS].cx = abxy_cx - spread - r_main - 48.0;
        buttons[BTN_PLUS].cy = scr_h - 52.0;
        buttons[BTN_PLUS].w = 64; buttons[BTN_PLUS].h = 42;

        /* Toggle pill top-right corner */
        buttons[BTN_TOGGLE].cx = scr_w - 48.0;
        buttons[BTN_TOGGLE].cy = 30.0;
        buttons[BTN_TOGGLE].w = 68; buttons[BTN_TOGGLE].h = 34;
    } else {
        /* Portrait: clean bottom controller deck below the game viewport */
        double bottom_pad = 36.0;
        dpad_cx = 26.0 + spread + r_main;
        dpad_cy = scr_h - bottom_pad - spread - r_main;

        abxy_cx = scr_w - 26.0 - spread - r_main;
        abxy_cy = scr_h - bottom_pad - spread - r_main;

        double sy = dpad_cy - spread - r_main - 46.0;
        double row_w = scr_w - 32.0;
        double step = row_w / 6.0;
        BtnId order[6] = {BTN_ZL, BTN_L, BTN_MINUS, BTN_PLUS, BTN_R, BTN_ZR};
        for (int i = 0; i < 6; i++) {
            buttons[order[i]].cx = 16.0 + step * (i + 0.5);
            buttons[order[i]].cy = sy;
            buttons[order[i]].w  = step - 10.0;
            buttons[order[i]].h  = 46.0;
        }

        buttons[BTN_TOGGLE].cx = scr_w - 48.0;
        buttons[BTN_TOGGLE].cy = sy - 44.0;
        buttons[BTN_TOGGLE].w = 68; buttons[BTN_TOGGLE].h = 34;
    }

    buttons[BTN_UP].cx    = dpad_cx;          buttons[BTN_UP].cy    = dpad_cy - spread; buttons[BTN_UP].r    = r_main;
    buttons[BTN_DOWN].cx  = dpad_cx;          buttons[BTN_DOWN].cy  = dpad_cy + spread; buttons[BTN_DOWN].r  = r_main;
    buttons[BTN_LEFT].cx  = dpad_cx - spread; buttons[BTN_LEFT].cy  = dpad_cy;          buttons[BTN_LEFT].r  = r_main;
    buttons[BTN_RIGHT].cx = dpad_cx + spread; buttons[BTN_RIGHT].cy = dpad_cy;          buttons[BTN_RIGHT].r = r_main;

    buttons[BTN_X].cx = abxy_cx;          buttons[BTN_X].cy = abxy_cy - spread; buttons[BTN_X].r = r_main;
    buttons[BTN_B].cx = abxy_cx;          buttons[BTN_B].cy = abxy_cy + spread; buttons[BTN_B].r = r_main;
    buttons[BTN_Y].cx = abxy_cx - spread; buttons[BTN_Y].cy = abxy_cy;          buttons[BTN_Y].r = r_main;
    buttons[BTN_A].cx = abxy_cx + spread; buttons[BTN_A].cy = abxy_cy;          buttons[BTN_A].r = r_main;

    update_input_shape_mask();
}

static void rounded_rect(cairo_t *c, double x, double y, double w, double h, double radius) {
    double r = fmin(radius, fmin(w, h) / 2.0);
    cairo_new_sub_path(c);
    cairo_arc(c, x + w - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(c, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(c, x + r, y + h - r, r, M_PI / 2, M_PI);
    cairo_arc(c, x + r, y + r, r, M_PI, 3 * M_PI / 2);
    cairo_close_path(c);
}

static void draw_overlay(void) {
    if (!cr) return;

    cairo_save(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_restore(cr);

    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

    /* Subtle translucent center ring behind D-Pad and ABXY when visible */
    if (!minimized) {
        double dcx = buttons[BTN_LEFT].cx + (buttons[BTN_RIGHT].cx - buttons[BTN_LEFT].cx) / 2.0;
        double dcy = buttons[BTN_UP].cy + (buttons[BTN_DOWN].cy - buttons[BTN_UP].cy) / 2.0;
        double acx = buttons[BTN_Y].cx + (buttons[BTN_A].cx - buttons[BTN_Y].cx) / 2.0;
        double acy = buttons[BTN_X].cy + (buttons[BTN_B].cy - buttons[BTN_X].cy) / 2.0;
        double halo_r = (buttons[BTN_RIGHT].cx - dcx) + buttons[BTN_UP].r + 12.0;

        cairo_new_sub_path(cr);
        cairo_arc(cr, dcx, dcy, halo_r, 0, 2 * M_PI);
        cairo_set_source_rgba(cr, 0.08, 0.09, 0.14, 0.22);
        cairo_fill_preserve(cr);
        cairo_set_source_rgba(cr, 0.65, 0.78, 1.0, 0.14);
        cairo_set_line_width(cr, 1.5);
        cairo_stroke(cr);

        cairo_new_sub_path(cr);
        cairo_arc(cr, acx, acy, halo_r, 0, 2 * M_PI);
        cairo_set_source_rgba(cr, 0.08, 0.09, 0.14, 0.22);
        cairo_fill_preserve(cr);
        cairo_set_source_rgba(cr, 1.0, 0.65, 0.80, 0.14);
        cairo_set_line_width(cr, 1.5);
        cairo_stroke(cr);
    }

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);

    for (int i = 0; i < BTN_COUNT; i++) {
        if (minimized && i != BTN_TOGGLE) continue;
        PadButton *b = &buttons[i];
        int act = b->active;

        double fill_a   = act ? 0.62 : 0.26;
        double stroke_a = act ? 0.95 : 0.52;
        double text_a   = act ? 1.00 : 0.86;

        if (b->shape == 0) {
            double r = act ? (b->r * 0.95) : b->r;
            /* Outer glow when pressed */
            if (act) {
                cairo_new_sub_path(cr);
                cairo_arc(cr, b->cx, b->cy, b->r + 6.0, 0, 2 * M_PI);
                cairo_set_source_rgba(cr, b->ar, b->ag, b->ab, 0.28);
                cairo_fill(cr);
            }
            cairo_new_sub_path(cr);
            cairo_arc(cr, b->cx, b->cy, r, 0, 2 * M_PI);
            if (act)
                cairo_set_source_rgba(cr, b->ar * 0.85, b->ag * 0.85, b->ab * 0.85, fill_a);
            else
                cairo_set_source_rgba(cr, 0.12, 0.13, 0.20, fill_a);
            cairo_fill_preserve(cr);

            cairo_set_source_rgba(cr, b->ar, b->ag, b->ab, stroke_a);
            cairo_set_line_width(cr, act ? 3.0 : 2.0);
            cairo_stroke(cr);

            cairo_set_font_size(cr, r * 0.52);
        } else {
            double x = b->cx - b->w / 2.0;
            double y = b->cy - b->h / 2.0;
            rounded_rect(cr, x, y, b->w, b->h, b->h / 2.0);
            if (act || (i == BTN_TOGGLE && minimized))
                cairo_set_source_rgba(cr, b->ar * 0.8, b->ag * 0.8, b->ab * 0.8, 0.55);
            else
                cairo_set_source_rgba(cr, 0.12, 0.13, 0.20, 0.28);
            cairo_fill_preserve(cr);

            cairo_set_source_rgba(cr, b->ar, b->ag, b->ab, stroke_a);
            cairo_set_line_width(cr, act ? 2.6 : 1.8);
            cairo_stroke(cr);

            cairo_set_font_size(cr, b->h * 0.44);
        }

        cairo_text_extents_t ext;
        cairo_text_extents(cr, b->label, &ext);
        double tx = b->cx - (ext.width / 2.0 + ext.x_bearing);
        double ty = b->cy - (ext.height / 2.0 + ext.y_bearing);
        cairo_move_to(cr, tx, ty);
        cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, text_a);
        cairo_show_text(cr, b->label);
        cairo_new_path(cr);
    }

    cairo_surface_flush(surface);
    XFlush(dpy);
}

static BtnId hit_test_button(double x, double y) {
    for (int i = 0; i < BTN_COUNT; i++) {
        if (minimized && i != BTN_TOGGLE) continue;
        PadButton *b = &buttons[i];
        if (b->shape == 0) {
            double dx = x - b->cx;
            double dy = y - b->cy;
            double hit_r = b->r + 12.0;
            if (dx * dx + dy * dy <= hit_r * hit_r)
                return (BtnId)i;
        } else {
            double hw = b->w / 2.0 + 10.0;
            double hh = b->h / 2.0 + 10.0;
            if (x >= b->cx - hw && x <= b->cx + hw && y >= b->cy - hh && y <= b->cy + hh)
                return (BtnId)i;
        }
    }
    return (BtnId)-1;
}

static void recompute_button_Visuals_and_redraw(void) {
    int prev[BTN_COUNT];
    for (int b = 0; b < BTN_COUNT; b++) {
        prev[b] = buttons[b].active;
        buttons[b].active = 0;
    }
    for (int i = 0; i < MAX_TOUCHES; i++) {
        if (touches[i].active && touches[i].btn >= 0 && touches[i].btn < BTN_COUNT) {
            buttons[touches[i].btn].active = 1;
        }
    }
    int changed = 0;
    for (int b = 0; b < BTN_COUNT; b++) {
        if (prev[b] != buttons[b].active) {
            changed = 1;
            set_button_keys_state((BtnId)b, buttons[b].active);
        }
    }
    if (changed) draw_overlay();
}

static void handle_touch_begin(int touch_id, double x, double y) {
    BtnId hit = hit_test_button(x, y);
    if ((int)hit < 0) return;

    if (hit == BTN_TOGGLE) {
        release_all_keys();
        minimized = !minimized;
        update_input_shape_mask();
        draw_overlay();
        return;
    }

    int slot = -1;
    for (int i = 0; i < MAX_TOUCHES; i++) {
        if (touches[i].active && touches[i].touch_id == touch_id) {
            slot = i;
            break;
        }
        if (!touches[i].active && slot < 0) slot = i;
    }
    if (slot < 0) return;

    touches[slot].active = 1;
    touches[slot].touch_id = touch_id;
    touches[slot].btn = hit;
    recompute_button_Visuals_and_redraw();
}

static void handle_touch_update(int touch_id, double x, double y) {
    for (int i = 0; i < MAX_TOUCHES; i++) {
        if (touches[i].active && touches[i].touch_id == touch_id) {
            BtnId hit = hit_test_button(x, y);
            if (hit == BTN_TOGGLE) hit = (BtnId)-1;
            if (touches[i].btn != hit) {
                touches[i].btn = hit;
                recompute_button_Visuals_and_redraw();
            }
            return;
        }
    }
}

static void handle_touch_end(int touch_id) {
    for (int i = 0; i < MAX_TOUCHES; i++) {
        if (touches[i].active && touches[i].touch_id == touch_id) {
            touches[i].active = 0;
            recompute_button_Visuals_and_redraw();
            return;
        }
    }
}

static void resize_overlay_if_needed(void) {
    XWindowAttributes ra;
    if (!XGetWindowAttributes(dpy, root_win, &ra)) return;
    if (ra.width > 0 && ra.height > 0 && (ra.width != scr_w || ra.height != scr_h)) {
        scr_w = ra.width;
        scr_h = ra.height;
        release_all_keys();
        XMoveResizeWindow(dpy, overlay_win, 0, 0, (unsigned int)scr_w, (unsigned int)scr_h);
        XRaiseWindow(dpy, overlay_win);
        cairo_xlib_surface_set_size(surface, scr_w, scr_h);
        compute_layout();
        draw_overlay();
    }
}

int main(void) {
    XSetErrorHandler(x_err_ignore);
    const char *disp_env = getenv("DISPLAY");
    dpy = XOpenDisplay(disp_env ? disp_env : ":0");
    if (!dpy) {
        fprintf(stderr, "lichii-gamepad: cannot open DISPLAY\n");
        return 1;
    }

    screen_num = DefaultScreen(dpy);
    root_win = RootWindow(dpy, screen_num);

    XWindowAttributes ra;
    if (XGetWindowAttributes(dpy, root_win, &ra)) {
        scr_w = ra.width;
        scr_h = ra.height;
    }

    /* Select StructureNotifyMask on root so we detect screen rotation immediately! */
    XSelectInput(dpy, root_win, StructureNotifyMask);

    XVisualInfo vinfo;
    if (!XMatchVisualInfo(dpy, screen_num, 32, TrueColor, &vinfo)) {
        fprintf(stderr, "lichii-gamepad: 32-bit ARGB visual not found\n");
        return 1;
    }
    argb_visual = vinfo.visual;
    argb_cmap = XCreateColormap(dpy, root_win, argb_visual, AllocNone);

    XSetWindowAttributes swa;
    memset(&swa, 0, sizeof(swa));
    swa.colormap = argb_cmap;
    swa.background_pixel = 0;
    swa.border_pixel = 0;
    swa.override_redirect = True; /* Never managed, never steals focus! */
    swa.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | StructureNotifyMask;

    overlay_win = XCreateWindow(
        dpy, root_win,
        0, 0, (unsigned int)scr_w, (unsigned int)scr_h,
        0, 32, InputOutput, argb_visual,
        CWColormap | CWBackPixel | CWBorderPixel | CWOverrideRedirect | CWEventMask,
        &swa
    );

    XStoreName(dpy, overlay_win, "Gamepad Overlay");

    /* Register XInput 2.2 Direct Multi-Touch events on our overlay window */
    int ev_base, err_base;
    int has_xi2 = 0;
    if (XQueryExtension(dpy, "XInputExtension", &xi_opcode, &ev_base, &err_base)) {
        int major = 2, minor = 2;
        if (XIQueryVersion(dpy, &major, &minor) == Success && (major * 10 + minor >= 22)) {
            unsigned char mask_bytes[XIMaskLen(XI_LASTEVENT)];
            memset(mask_bytes, 0, sizeof(mask_bytes));
            XISetMask(mask_bytes, XI_TouchBegin);
            XISetMask(mask_bytes, XI_TouchUpdate);
            XISetMask(mask_bytes, XI_TouchEnd);

            XIEventMask evmask;
            evmask.deviceid = XIAllMasterDevices;
            evmask.mask_len = sizeof(mask_bytes);
            evmask.mask = mask_bytes;
            XISelectEvents(dpy, overlay_win, &evmask, 1);
            has_xi2 = 1;
        }
    }

    init_button_defs();
    compute_layout();

    XMapRaised(dpy, overlay_win);
    surface = cairo_xlib_surface_create(dpy, overlay_win, argb_visual, scr_w, scr_h);
    cr = cairo_create(surface);

    refresh_game_target(1);
    draw_overlay();

    int xfd = ConnectionNumber(dpy);
    time_t last_raise = 0;

    while (1) {
        while (XPending(dpy) > 0) {
            XEvent ev;
            XNextEvent(dpy, &ev);

            if (ev.type == Expose) {
                if (ev.xexpose.count == 0) draw_overlay();
            } else if (ev.type == ConfigureNotify) {
                if (ev.xconfigure.window == root_win) {
                    resize_overlay_if_needed();
                }
            } else if (ev.type == GenericEvent && ev.xcookie.extension == xi_opcode) {
                if (XGetEventData(dpy, &ev.xcookie)) {
                    XIDeviceEvent *dev = (XIDeviceEvent *)ev.xcookie.data;
                    if (dev->evtype == XI_TouchBegin) {
                        handle_touch_begin(dev->detail, dev->event_x, dev->event_y);
                    } else if (dev->evtype == XI_TouchUpdate) {
                        handle_touch_update(dev->detail, dev->event_x, dev->event_y);
                    } else if (dev->evtype == XI_TouchEnd) {
                        handle_touch_end(dev->detail);
                    }
                    XFreeEventData(dpy, &ev.xcookie);
                }
            } else if (!has_xi2) {
                /* Fallback mouse handling only if XI2 multitouch is unavailable */
                if (ev.type == ButtonPress && ev.xbutton.button == Button1) {
                    handle_touch_begin(-1, ev.xbutton.x, ev.xbutton.y);
                } else if (ev.type == MotionNotify && (ev.xmotion.state & Button1Mask)) {
                    handle_touch_update(-1, ev.xmotion.x, ev.xmotion.y);
                } else if (ev.type == ButtonRelease && ev.xbutton.button == Button1) {
                    handle_touch_end(-1);
                }
            }
        }

        /* Periodic housekeeping every 500ms: check screen rotation & keep overlay raised above borderless games */
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(xfd, &fds);
        struct timeval tv = {0, 450000};
        select(xfd + 1, &fds, NULL, NULL, &tv);

        resize_overlay_if_needed();
        time_t now = time(NULL);
        if (now - last_raise >= 1) {
            last_raise = now;
            XRaiseWindow(dpy, overlay_win);
            refresh_game_target(0);
            ensure_game_focus();
            XFlush(dpy);
        }
    }

    return 0;
}
