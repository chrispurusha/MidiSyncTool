/*
 * MidiSyncTool - the editor panel's contents.
 *
 * Copyright (C) 2026 Chris Turner <chris_purusha@icloud.com>
 * Licensed under the GNU General Public License v3 - see LICENSE.
 */
// Notes: Docs/code-notes/msDraw.c.md - "// notes §k" refers there.

// THIS DRAWS THROUGH SYNTHLIB'S RENDERER, not through AppKit - render_text(), render_rectangle()
// and draw_button(), the same calls the three sibling applications draw with. GenBridge's gbDraw.c
// is the model and the two should stay recognisably related.

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "msDraw.h"
#include "msStatus.h"

#include "synthlibDefs.h"
#include "synthlibGlobals.h"
#include "geometry.h"
#include "synthlibHost.h"
#include "synthlibTypes.h"
#include "utilsGraphics.h"
#include "contextMenu.h"
#include "menuBar.h"
#include "alertDialog.h"
#include "synthlibUpdate.h"
#include "inputState.h"
#include "prefs.h"
#include "tooltip.h"
#include "msHelp.h"
#include "synthlibVersion.h"
#include "msMidi.h"
#include "msStats.h"

#if defined (__linux__)
#include "synthlibFontLinux.h"
#define FONT_PATH            (synthlib_linux_font_path())
#else
#define FONT_PATH            "/System/Library/Fonts/Supplemental/Arial.ttf"
#endif
#define FONT_PRELOAD_SIZE    (16.0)

#define TEXT_H               (12.0)
#define STAT_VALUE_DX        (150.0)

// The three text tiers, taken from GenBridge where the contrast against RGB_BACKGROUND_GREY was
// actually measured: figures at 0.70, captions at 0.60 (~3.3:1, still reading as secondary), and
// headings brighter again.
#define MS_HEADING         {0.86, 0.86, 0.90}
#define MS_CAPTION_GREY    {0.60, 0.60, 0.63}
#define MS_FIGURE_GREY     {0.78, 0.78, 0.81}

// notes §1
#define MS_HELD_CAPTION    {0.42, 0.42, 0.45}
#define MS_HELD_FIGURE     {0.50, 0.50, 0.53}

// COLOUR IS NEVER THE ONLY CUE. Two greys a tier apart is a weak signal on a poor monitor and no
// signal at all to some viewers, so every held section says so in words as well - the heading takes
// a suffix, and a line underneath names the mode that would make it live again.
#define MS_HELD_SUFFIX    "   -   HELD FROM THE LAST RUN"

static int          gStatusSlot = -1;
static bool         gFontReady;
static tCoord       gMouse;
static bool         gPointed;           // the pointer is over this editor, not another
static const char * gSection    = "";   // the heading last drawn, which msHelp.h's rows go by

// The host's values, pushed in before every frame.
static double       gMidiDest;
static double       gAudioSource;
static double       gCompensate;

// What a menu selection produced, picked up by ms_draw_click() on the click that made it. The action
// callback carries only an index, so the menu that is open has to be recorded alongside it - the
// "keep it in your own app-local struct" arrangement contextMenu.h describes.
static tMsEdit      gMenuFor    = eMsEditNone;
static int          gMenuChoice = -1;

// Labels must outlive the click that opens the menu: tMenuItem holds a const char *, it does not
// copy. One buffer per slot, filled when the menu is built.
#define MS_MENU_MAX      (MS_MIDI_MAX_DEST + 2)
#define MS_MENU_LABEL    (64)
#define MS_MENU_BG       {0.22, 0.22, 0.25}

static char         gMenuLabels[MS_MENU_MAX][MS_MENU_LABEL];
static tMenuItem    gMenuItems[MS_MENU_MAX];

static void ms_menu_action(int index) {
    gMenuChoice = index;
}

// notes §2
#define ROW_X             (28.0)
#define ROW_VALUE_X       (178.0)
#define ROW_VALUE_W       (330.0)
#define ROW_H             (20.0)
#define ROW_GAP           (24.0)
#define ROW_ARROW_W       (24.0)
#define MS_ROWS           (5)

// notes §3
#define ROW_STEP_W        (186.0)

// notes §4
#define MS_STEP_COARSE    (1.0)
#define MS_STEP_FINE      (0.1)

static const double gRowWidth[MS_ROWS] = {
    ROW_VALUE_W, ROW_VALUE_W, ROW_STEP_W, ROW_VALUE_W,
    ROW_VALUE_W
};

static double row_w(int row) {
    return ((row < 0) || (row >= MS_ROWS)) ? ROW_VALUE_W : gRowWidth[row];
}

// notes §5
static tRectangle button_face(tRectangle box) {
    box.size.w -= (2.0 * DRAW_BUTTON_MARGIN);
    box.size.h -= (2.0 * DRAW_BUTTON_MARGIN);
    return box;
}

// THE "USE MEASURED" BUTTON, laid out by the frame because it sits on a row whose y follows
// everything above it. Same arrangement as gControlTop: the frame decides where it is and what it
// would set, the click only reads that back.
static tRectangle   gApplyBox;
static tRectangle   gClearBox;
static bool         gClearLive   = false; // false until a frame has placed the rect
static double       gApplyMs     = 0.0;   // what it would dial in, in milliseconds
static bool         gApplyLive   = false; // whether there is a measurement behind it at all

static double       gMode        = 0.0;   // normalised tMsMode - see ms_mode_from_normalized()
static double       gClockSource = 0.0;   // normalised MIDI SOURCE slot, 0 = none
static double       gControlTop  = 0.0;   // set by the frame, since it follows the sections above it

static tRectangle row_value(int row) {
    return (tRectangle){{
                            ROW_VALUE_X, gControlTop + ((double)row * ROW_GAP)
                        },
                        {
                            row_w(row), ROW_H
                        }
    };
}

// notes §6
static tRectangle row_arrow(int row, int slot) {
    double left = ROW_VALUE_X;
    double x    = (slot < 2) ? (left + ((double)slot * ROW_ARROW_W))
                             : (left + row_w(row) - ((double)(4 - slot) * ROW_ARROW_W));

    return (tRectangle){{
                            x, gControlTop + ((double)row * ROW_GAP)
                        }, {
                            ROW_ARROW_W, ROW_H
                        }
    };
}

#ifndef MST_VERSION_STRING
#define MST_VERSION_STRING    "0.1.0"
#endif

// ---- the menu bar ----
static void action_check_for_updates(int index) {
    (void)index;
    synthlib_update_check_now();
}

static void action_about(int index) {
    (void)index;
    synthlib_set_app_info(MST_VERSION_STRING, __DATE__ " " __TIME__);
    show_alert("About", synthlib_about_text("MidiSyncTool"));
}

static void action_tooltips(int index) {
    (void)index;
    tooltip_turn(!tooltip_on());
    prefs_set_int("tooltips", tooltip_on() ? 1 : 0);
}

bool ms_draw_key(void * user, int glfwKey, unsigned int codepoint, bool isRepeat) {
    (void)user;
    (void)glfwKey;

    if (isRepeat || cmd_modifier_held() || ctrl_modifier_held() || gContextMenu.active || alert_dialog_active() || !tooltip_key(codepoint)) {
        return false;
    }
    prefs_set_int("tooltips", tooltip_on() ? 1 : 0);
    return true;
}

static void open_help_menu(tCoord anchor) {
    static tMenuItem items[4];

    items[0] = (tMenuItem){
        tooltip_menu_label(), (tRgb)RGB_GREY_3, action_tooltips, 0, NULL, 0, 0.0, NULL
    };
    items[1] = (tMenuItem){
        "Check for Updates...", (tRgb)RGB_GREY_3, action_check_for_updates, 0, NULL, 0, 0.0, NULL
    };
    items[2] = (tMenuItem){
        "About MidiSyncTool...", (tRgb)RGB_GREY_3, action_about, 0, NULL, 0, 0.0, NULL
    };
    items[3] = (tMenuItem){
        NULL, (tRgb)RGB_BLACK, NULL, 0, NULL, 0, 0.0, NULL
    };
    open_context_menu(anchor, items, 0, 0.0);
}

static const tMenuBarItem gMenuBar[] = {
    {"Help", open_help_menu},
    {NULL,   NULL          },
};

static tRectangle menu_bar_rect(void) {
    return (tRectangle){{
                            0.0, 0.0
                        }, {
                            MS_CANVAS_W, MS_MENU_BAR_H
                        }
    };
}

// LAST, so they draw over everything - and the hover updates go here rather than in the click path
// because the highlight has to follow the pointer while no button is down.
static void draw_menu_and_dialogs(void) {
    if (!gContextMenu.active && !alert_dialog_active()) {
        tooltip_draw(MS_CANVAS_W, MS_CANVAS_H, 0.0);
    }
    render_menu_bar(gMenuBar, menu_bar_rect());
    update_menu_bar_hover(gMenuBar, menu_bar_rect());
    update_context_menu_hover();
    render_context_menu();
    render_alert_dialog();
}

static bool hit(tRectangle box, double x, double y) {
    return (x >= box.coord.x) && (x <= (box.coord.x + box.size.w))
           && (y >= box.coord.y) && (y <= (box.coord.y + box.size.h));
}

// SLOT 0 IS NONE. A plug-in that picks a destination on your behalf ends up driving hardware nobody
// asked it to, so the list always starts with an explicit refusal to.
static int dest_slot(double normalized) {
    int slot = (int)(normalized * (double)MS_MIDI_MAX_DEST + 0.5);

    return (slot < 0) ? 0 : ((slot > MS_MIDI_MAX_DEST) ? MS_MIDI_MAX_DEST : slot);
}

static void dest_label(int slot, char * out, unsigned long len) {
    if (slot <= 0) {
        snprintf(out, len, "none");
    } else if ((slot - 1) < ms_midi_count()) {
        ms_midi_name(slot - 1, out, len);
    } else {
        snprintf(out, len, "-");
    }
}

// SOURCES ARE A DIFFERENT LIST OF A DIFFERENT LENGTH from destinations, and the slot arithmetic has
// to use its own maximum or a saved setup lands on the wrong port.
static int source_slot(double normalized) {
    int slot = (int)(normalized * (double)MS_MIDI_MAX_SOURCE + 0.5);

    return (slot < 0) ? 0 : ((slot > MS_MIDI_MAX_SOURCE) ? MS_MIDI_MAX_SOURCE : slot);
}

static void source_label(int slot, char * out, unsigned long len) {
    if (slot <= 0) {
        snprintf(out, len, "none");
    } else if ((slot - 1) < ms_midi_source_count()) {
        ms_midi_source_name(slot - 1, out, len);
    } else {
        snprintf(out, len, "-");
    }
}

static const char * audio_source_label(double normalized) {
    static const char * names[MS_AUDIO_SOURCES] = {"left", "right", "left + right"};
    int                 index                   = (int)(normalized * (double)(MS_AUDIO_SOURCES - 1) + 0.5);

    return names[(index < 0) ? 0 : ((index >= MS_AUDIO_SOURCES) ? (MS_AUDIO_SOURCES - 1) : index)];
}

static void open_menu(tMsEdit which, int count, tRectangle anchor) {
    if (count > (MS_MENU_MAX - 1)) {
        count = MS_MENU_MAX - 1;
    }

    for (int i = 0; i < count; i++) {
        if (which == eMsEditMidiDest) {
            dest_label(i, gMenuLabels[i], sizeof(gMenuLabels[i]));
        } else if (which == eMsEditClockSource) {
            source_label(i, gMenuLabels[i], sizeof(gMenuLabels[i]));
        } else if (which == eMsEditMode) {
            snprintf(gMenuLabels[i], sizeof(gMenuLabels[i]), "%s", ms_mode_label((tMsMode)i));
        } else {
            snprintf(gMenuLabels[i], sizeof(gMenuLabels[i]), "%s",
                     audio_source_label((double)i / (double)(MS_AUDIO_SOURCES - 1)));
        }
        gMenuItems[i].label            = gMenuLabels[i];
        gMenuItems[i].colour           = (tRgb)MS_MENU_BG;
        gMenuItems[i].action           = ms_menu_action;
        gMenuItems[i].param            = (uint32_t)i;
        gMenuItems[i].subMenu          = NULL;
        gMenuItems[i].subMenuColumns   = 0;
        gMenuItems[i].subMenuCellWidth = 0.0;
    }

    gMenuItems[count].label  = NULL;
    gMenuItems[count].action = NULL;

    // notes §7
    gMenuFor                 = which;
    gMenuChoice              = -1;
    open_context_menu(below_rect(anchor), gMenuItems, 1, (which == eMsEditMode) ? 0.0 : 240.0);
}

void ms_draw_set_mouse(double x, double y) {
    gMouse.x = x;
    gMouse.y = y;
}

void ms_draw_set_pointed(bool pointed) {
    gPointed = pointed;
}

bool ms_draw_menu_active(void) {
    return gContextMenu.active;
}

void ms_draw_set_values(double midiDest, double audioSource, double compensate, double mode,
                        double clockSource) {
    gMidiDest    = midiDest;
    gAudioSource = audioSource;
    gCompensate  = compensate;
    gMode        = mode;
    gClockSource = clockSource;
}

static void ms_mouse_coord(tCoord * coord) {
    if (coord != NULL) {
        // contextMenu.c reaches back for the pointer position through this rather than declaring its
        // own extern - see synthlibHost.h.
        *coord = gMouse;
    }
}

void ms_draw_init(void) {
    prefs_init("MidiSyncTool");
    tooltip_turn(prefs_get_int("tooltips", 1) != 0);
    synthlib_host_init((tSynthLibHost){.mouseCoord = ms_mouse_coord, .pointerCaptured = NULL});
    gFontReady = preload_glyph_textures(FONT_PATH, FONT_PRELOAD_SIZE);
}

void ms_draw_set_status_slot(int slot) {
    gStatusSlot = slot;
}

// The largest compensation the panel will dial in. Well past anything a drum machine has shown -
// the Tempest measured 21.9 ms round trip - and it must match the processor's own scale or the
// number shown and the number applied are different things.
#define MS_COMPENSATE_MAX    (100.0)

// msHelp.h's words for one thing drawn, with its name over them
static void tip(tRectangle area, const char * section, const char * name) {
    char         text[420];
    const char * help = tooltip_wanted(area) ? synthlib_help_find(kMsHelp, sizeof(kMsHelp) / sizeof(kMsHelp[0]), NULL, section, name) : NULL;

    if (help != NULL) {
        snprintf(text, sizeof(text), "%s\n%s", name + strspn(name, " "), help);
        tooltip_at(area, text);
    }
}

static void tip_row(double x, double y, double h, const char * name) {
    tip((tRectangle){{x, y - 2.0}, {MS_CANVAS_W - 20.0 - x, h}}, gSection, name);
}

static double seconds_now(void) {
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);

    return (double)ts.tv_sec + ((double)ts.tv_nsec * 1e-9);
}

static void heading_at(double x, double y, const char * text, bool live) {
    gSection = text;
    set_rgb_colour(live ? (tRgb)MS_HEADING : (tRgb)MS_HELD_CAPTION);
    render_text(mainArea, (tRectangle){{x, y}, {0.0, 13.0}}, text);
}

static void heading(double x, double y, const char * text) {
    heading_at(x, y, text, true);
}

// notes §8
static void control_row(int row, const char * name, const char * value, bool stepped, bool live) {
    tRectangle box   = row_value(row);
    double     textX = box.coord.x + 8.0;

    set_rgb_colour(live ? (tRgb)MS_CAPTION_GREY : (tRgb)MS_HELD_CAPTION);
    render_text(mainArea, (tRectangle){{ROW_X, box.coord.y + 5.0}, {0.0, TEXT_H}}, name);

    set_rgb_colour(live ? (tRgb){0.16, 0.16, 0.18}
                                                   : (tRgb){0.13, 0.13, 0.15});
    render_rectangle(mainArea, box);

    if (stepped) {
        tRgb         arrow    = live ? (tRgb){
            0.30, 0.30, 0.33
        }
                                                                : (tRgb){
            0.20, 0.20, 0.23
        };
        const char * glyph[4] = {"<<", "<", ">", ">>"};

        for (int slot = 0; slot < 4; slot++) {
            draw_button(mainArea, button_face(row_arrow(row, slot)), glyph[slot], arrow);
        }

        textX = box.coord.x + (2.0 * ROW_ARROW_W) + 10.0;
    }
    set_rgb_colour(live ? (tRgb){0.92, 0.92, 0.94}
                                                   : (tRgb)MS_HELD_FIGURE);
    render_text(mainArea, (tRectangle){{textX, box.coord.y + 5.0}, {0.0, TEXT_H}}, value);
    tip((tRectangle){{ROW_X, box.coord.y}, {box.coord.x + box.size.w - ROW_X, box.size.h}}, gSection, name);
}

// notes §9
static void mode_row(int row, const char * name, tMsMode mode) {
    // AMBER FOR MONITOR, because it is the mode that stops the clock and a rig can go silent on it -
    // the loudest state deserves the loudest colour. Blue for clock-only: a real distinction from
    // the neutral measuring state, but a calm one, since it is the everyday setting.
    static const tRgb tint[eMsModeCount] = {
        {0.24, 0.24, 0.27}, {0.16, 0.26, 0.38}, {0.55, 0.36, 0.12}
    };
    tRectangle        box                = row_value(row);
    int               index              = (int)mode;

    if ((index < 0) || (index >= (int)eMsModeCount)) {
        index = 0;
    }
    set_rgb_colour((tRgb)MS_CAPTION_GREY);
    render_text(mainArea, (tRectangle){{ROW_X, box.coord.y + 5.0}, {0.0, TEXT_H}}, name);

    set_rgb_colour(tint[index]);
    render_rectangle(mainArea, box);

    set_rgb_colour((tRgb){0.95, 0.95, 0.97});
    render_text(mainArea, (tRectangle){{box.coord.x + 8.0, box.coord.y + 5.0}, {0.0, TEXT_H}},
                ms_mode_label(mode));
    tip((tRectangle){{ROW_X, box.coord.y}, {box.coord.x + box.size.w - ROW_X, box.size.h}}, gSection, name);
}

static void stat_at(double x, double y, const char * name, const char * value, bool live) {
    set_rgb_colour(live ? (tRgb)MS_CAPTION_GREY : (tRgb)MS_HELD_CAPTION);
    render_text(mainArea, (tRectangle){{x, y}, {0.0, 11.0}}, name);

    set_rgb_colour(live ? (tRgb)MS_FIGURE_GREY : (tRgb)MS_HELD_FIGURE);
    render_text(mainArea, (tRectangle){{x + STAT_VALUE_DX, y}, {0.0, 11.0}}, value);
    tip_row(x, y, 16.0, name);
}

static void stat(double x, double y, const char * name, const char * value) {
    stat_at(x, y, name, value, true);
}

// The sentence under a held heading that names the way back to live figures. Its own call rather
// than a stat() with an empty caption, because it is an instruction and not a reading.
static void note(double x, double y, const char * text) {
    set_rgb_colour((tRgb)MS_HELD_CAPTION);
    render_text(mainArea, (tRectangle){{x, y}, {0.0, 10.0}}, text);
}

// notes §10
static void term(double x, double y, double width, const char * name,
                 double ms, double total, bool known, tRgb colour, bool live) {
    char   buffer[64];

    set_rgb_colour(live ? (tRgb)MS_CAPTION_GREY : (tRgb)MS_HELD_CAPTION);
    render_text(mainArea, (tRectangle){{x, y}, {0.0, 11.0}}, name);

    if (known) {
        snprintf(buffer, sizeof(buffer), "%.2f ms", ms);
    } else {
        snprintf(buffer, sizeof(buffer), "not measured");
    }
    set_rgb_colour(live ? (tRgb)MS_FIGURE_GREY : (tRgb)MS_HELD_FIGURE);
    render_text(mainArea, (tRectangle){{x + STAT_VALUE_DX, y}, {0.0, 11.0}}, buffer);

    double barX = x + STAT_VALUE_DX + 78.0;
    double barW = width - (barX - x);

    set_rgb_colour((tRgb){0.14, 0.14, 0.16});
    render_rectangle(mainArea, (tRectangle){{barX, y}, {barW, 9.0}});
    tip_row(x, y, 15.0, name);

    if (known && (total > 0.0) && (ms > 0.0)) {
        double fraction = ms / total;

        if (fraction > 1.0) {
            fraction = 1.0;
        }
        // Halfway to the background rather than a fixed grey, so the terms stay distinguishable from
        // one another while every one of them recedes.
        set_rgb_colour(live ? colour
                            : (tRgb){(colour.red + 0.14) * 0.5,
                                     (colour.green + 0.14) * 0.5,
                                     (colour.blue + 0.16) * 0.5});
        render_rectangle(mainArea, (tRectangle){{barX, y}, {barW * fraction, 9.0}});
    }
}

// THE SCROLLING TIMING GRAPH the concept asks for, in DEVIATION from the mean rather than absolute
// latency. The absolute figure is a constant tens of milliseconds tall and would flatten everything
// interesting into a straight line; what a user needs to see is the wobble around it.
static void graph(double x, double y, double w, double h, tMsStatus * status, bool live) {
    set_rgb_colour((tRgb){0.12, 0.12, 0.14});
    render_rectangle(mainArea, (tRectangle){{x, y}, {w, h}});

    if (status == NULL) {
        return;
    }
    int    write = atomic_load(&status->historyWrite);
    double mean  = atomic_load(&status->roundTripMeanMs);
    double span  = atomic_load(&status->roundTripPeakDevMs);

    // A floor on the scale, so an idle or very steady run does not magnify its own noise into a
    // dramatic-looking trace. Half a millisecond is below anything worth acting on.
    if (span < 0.5) {
        span = 0.5;
    }
    // The centre line - where a perfectly steady device would sit.
    set_rgb_colour((tRgb){0.28, 0.28, 0.32});
    render_rectangle(mainArea, (tRectangle){{x, y + (h / 2.0)}, {w, 1.0}});

    // notes §11
    set_rgb_colour(live ? (tRgb){0.35, 0.78, 0.42}
                                                   : (tRgb){0.26, 0.36, 0.28});

    for (int i = 0; i < MS_STATUS_HISTORY; i++) {
        int    index     = ((write - MS_STATUS_HISTORY + i) + (2 * MS_STATUS_HISTORY)) % MS_STATUS_HISTORY;
        float  value     = atomic_load(&status->history[index]);

        if (value == 0.0f) {
            continue;
        }
        double deviation = ((double)value - mean) / span;    // -1 .. +1 at the peak deviation

        if (deviation > 1.0) {
            deviation = 1.0;
        }

        if (deviation < -1.0) {
            deviation = -1.0;
        }
        double barX      = x + ((double)i * (w / (double)MS_STATUS_HISTORY));
        double mid       = y + (h / 2.0);
        double top       = mid - (deviation * (h / 2.0));

        render_rectangle(mainArea,
                         (tRectangle){{barX, (top < mid) ? top : mid},
                                      {w / (double)MS_STATUS_HISTORY, fabs(top - mid) + 1.0}
                         });
    }
}

// The one-word verdict the concept asks for. The thresholds are stated here rather than buried:
// under a quarter of a millisecond is better than any hardware sequencer, and over two is audible
// as sloppiness on a fast pattern.
static const char * quality(double jitterMs, unsigned hits) {
    if (hits < 4) {
        return "-";
    }

    if (jitterMs < 0.25) {
        return "EXCELLENT";
    }

    if (jitterMs < 0.75) {
        return "GOOD";
    }

    if (jitterMs < 2.0) {
        return "FAIR";
    }
    return "POOR";
}

void ms_draw_frame(int pixelWidth, int pixelHeight) {
    tMsStatus * status = ms_status(gStatusSlot);
    char        buffer[192];

    if ((pixelWidth <= 0) || (pixelHeight <= 0)) {
        return;
    }
    render_backend_set_surface(pixelWidth, pixelHeight);
    set_render_width(pixelWidth);
    set_render_height(pixelHeight);

    gGlobalGuiScale = (double)pixelWidth / MS_CANVAS_W;
    tooltip_begin(gPointed, gMouse, seconds_now());

    render_backend_clear((tRgb)RGB_BACKGROUND_GREY);

    if (!gFontReady) {
        render_backend_flush();
        return;
    }
    set_rgb_colour((tRgb){0.95, 0.95, 0.97});
    render_text(mainArea, (tRectangle){{20.0, MS_MENU_BAR_H + 18.0}, {0.0, 20.0}}, "MidiSyncTool");

    if (status == NULL) {
        set_rgb_colour((tRgb)MS_CAPTION_GREY);
        render_text(mainArea, (tRectangle){{20.0, MS_MENU_BAR_H + 50.0}, {0.0, 11.0}},
                    "no processor connected");
        draw_menu_and_dialogs();
        render_backend_flush();
        return;
    }
    double y = MS_MENU_BAR_H + 56.0;

    // ---- what the host is doing ----
    heading(20.0, y, "MASTER");
    y          += 20.0;

    snprintf(buffer, sizeof(buffer), "%.3f BPM", atomic_load(&status->hostBpm));
    stat(28.0, y, "Host tempo", buffer);
    y          += 16.0;

    stat(28.0, y, "Transport", atomic_load(&status->playing) ? "RUNNING" : "STOPPED");
    y          += 16.0;

    snprintf(buffer, sizeof(buffer), "%.3f", atomic_load(&status->ppq));
    stat(28.0, y, "Position (beats)", buffer);
    y          += 26.0;

    // notes §12
    heading(20.0, y, "SETUP");
    y          += 20.0;

    // notes §13
    gControlTop = y - 4.0;

    // WHAT THE MODE MAKES TRUE, decided once and then simply consulted. Every "is this figure live"
    // question on the panel below is answered from these three, so a mode's meaning is stated in one
    // place instead of being re-derived, differently, at a dozen call sites.
    tMsMode mode      = ms_mode_from_normalized(gMode);
    bool    monitor   = (mode == eMsModeMonitor);
    bool    sending   = (mode != eMsModeMonitor);       // is a clock going out at all
    bool    measuring = (mode == eMsModeMeasure);       // is anything being listened for

    char    label[MS_MENU_LABEL];

    if (atomic_load(&status->waitingForDevice)) {
        snprintf(label, sizeof(label), "waiting for %s", status->waitingName);
    } else {
        dest_label(dest_slot(gMidiDest), label, sizeof(label));
    }
    // The port is REMEMBERED in monitor mode but nothing goes to it, and the analyse channel is
    // remembered in clock-only but nothing is read from it. Both stay set and settable; both say so.
    control_row(0, "MIDI out port", label, false, sending);

    // "Analyse", beside a row naming a MIDI port, read as though it might be analysing that port.
    // It is an AUDIO input - the channel the detector listens to - and the caption now says so.
    control_row(1, "Analyse audio", audio_source_label(gAudioSource), false, monitor || measuring);

    snprintf(buffer, sizeof(buffer), "%.1f ms", gCompensate * MS_COMPENSATE_MAX);

    // notes §14
    control_row(2, "Compensation", buffer, true, sending);

    mode_row(3, "Mode", mode);

    // THE CLOCK INPUT IS LIVE IN EVERY MODE, and that is deliberate rather than an oversight. It
    // measures someone else's clock arriving on a wire; nothing about generating, measuring or
    // monitoring changes whether that clock is there or what it is doing.
    source_label(source_slot(gClockSource), label, sizeof(label));
    control_row(4, "Clock in", label, false, true);

    y          = gControlTop + ((double)MS_ROWS * ROW_GAP) + 6.0;

    // notes §15
    gClearBox  = (tRectangle){{
                                  372.0, y - 4.0
                              }, {
                                  166.0, 18.0
                              }
    };
    gClearLive = true;

    set_rgb_colour((tRgb){0.20, 0.22, 0.28});
    render_rectangle(mainArea, gClearBox);
    set_rgb_colour((tRgb){0.78, 0.82, 0.88});
    render_text(mainArea, (tRectangle){{gClearBox.coord.x + 8.0, gClearBox.coord.y + 4.0},
                                       {0.0, 11.0}
                }, "Clear these figures");

    if (monitor) {
        // notes §16
        double bpm = atomic_load(&status->monitorBpm);

        if (bpm > 0.0) {
            snprintf(buffer, sizeof(buffer), "%.3f ms  (%.2f BPM)",
                     atomic_load(&status->monitorPeriodMs), bpm);
        } else {
            snprintf(buffer, sizeof(buffer), "fitting...");
        }
        stat(28.0, y, "Fitted grid", buffer);
        y += 16.0;
    } else {
        snprintf(buffer, sizeof(buffer), "%u", (unsigned)atomic_load(&status->ticksSent));
        stat(28.0, y, "Clocks sent", buffer);
        y += 16.0;
    }
    // notes §17
    snprintf(buffer, sizeof(buffer), "%.2f ms  (worst %.2f)",
             atomic_load(&status->commitMarginMeanMs), atomic_load(&status->commitMarginMinMs));
    stat_at(28.0, y, "Commit margin", sending ? buffer : "-  (no clock is being sent)", sending);
    y += 16.0;

    unsigned late          = (unsigned)atomic_load(&status->lateTicks);

    snprintf(buffer, sizeof(buffer), "%u", late);
    set_rgb_colour(sending ? (tRgb)MS_CAPTION_GREY : (tRgb)MS_HELD_CAPTION);
    render_text(mainArea, (tRectangle){{28.0, y}, {0.0, 11.0}}, "Late clocks");
    set_rgb_colour(!sending ? (tRgb)MS_HELD_FIGURE
                   : (late > 0) ? (tRgb){0.90, 0.35, 0.25}
                                : (tRgb)MS_FIGURE_GREY);
    render_text(mainArea, (tRectangle){{28.0 + STAT_VALUE_DX, y}, {0.0, 11.0}},
                sending ? buffer : "-");
    tip_row(28.0, y, 16.0, "Late clocks");
    y += 16.0;

    // notes §18
    unsigned gaps          = (unsigned)atomic_load(&status->blockGaps);

    // notes §19
    double   recentSeconds = atomic_load(&status->blockRecentSeconds);

    if (recentSeconds <= 0.0) {
        snprintf(buffer, sizeof(buffer), "-");
    } else if (gaps > 0) {
        snprintf(buffer, sizeof(buffer), "%.3f ms RMS over %.1f s  (worst ever %+.3f, %u gap%s)",
                 atomic_load(&status->blockPeriodRecentRmsMs), recentSeconds,
                 atomic_load(&status->blockPeriodWorstMs), gaps, (gaps == 1) ? "" : "s");
    } else {
        snprintf(buffer, sizeof(buffer), "%.3f ms RMS over %.1f s  (worst ever %+.3f)",
                 atomic_load(&status->blockPeriodRecentRmsMs), recentSeconds,
                 atomic_load(&status->blockPeriodWorstMs));
    }
    stat(28.0, y, "Host block jitter", buffer);
    y += 16.0;

    // notes §20
    unsigned splits        = (unsigned)atomic_load(&status->blockSplits);

    if (splits > 0) {
        snprintf(buffer, sizeof(buffer), "%u - one cycle in two calls, corrected", splits);
        stat(28.0, y, "  host split blocks", buffer);
        y += 16.0;
    }
    unsigned resyncs       = (unsigned)atomic_load(&status->modelResyncs);

    if (resyncs > 0) {
        snprintf(buffer, sizeof(buffer), "%.3f ms RMS  (%u resync%s)",
                 atomic_load(&status->residualRmsMs), resyncs, (resyncs == 1) ? "" : "s");
    } else {
        snprintf(buffer, sizeof(buffer), "%.3f ms RMS", atomic_load(&status->residualRmsMs));
    }
    stat_at(28.0, y, "  after filtering", sending ? buffer : "-", sending);
    y += 26.0;

    // notes §21
    bool     haveSource    = (atomic_load(&status->haveClockSource) != 0);
    double   inBpm         = atomic_load(&status->clockInBpm);
    unsigned inFitted      = (unsigned)atomic_load(&status->clockInFitted);

    heading_at(20.0, y, "CLOCK INPUT", haveSource);
    y += 20.0;

    if (!haveSource) {
        stat_at(28.0, y, "Incoming", "-  (no source chosen)", false);
        y += 16.0;
    } else if ((inBpm <= 0.0) || (inFitted < 8)) {
        // A COUNT RATHER THAN A NUMBER while the window fills, for the same reason the drift row
        // shows the window filling: a tempo fitted through six arrivals is describing the fit.
        snprintf(buffer, sizeof(buffer), "listening - %u clock%s so far",
                 (unsigned)atomic_load(&status->clockInClocks),
                 (atomic_load(&status->clockInClocks) == 1) ? "" : "s");
        stat(28.0, y, "Incoming", buffer);
        y += 16.0;
    } else {
        snprintf(buffer, sizeof(buffer), "%.3f BPM  (%.4f ms/clock)",
                 inBpm, atomic_load(&status->clockInPeriodMs));
        stat(28.0, y, "Incoming", buffer);
        y += 16.0;

        snprintf(buffer, sizeof(buffer), "%.3f ms RMS  (peak %.3f, %u fitted)",
                 atomic_load(&status->clockInJitterMs), atomic_load(&status->clockInPeakDevMs),
                 inFitted);
        stat(28.0, y, "Jitter", buffer);
        y += 16.0;

        // notes §22
        double hostBpm = atomic_load(&status->hostBpm);

        if (hostBpm > 0.0) {
            snprintf(buffer, sizeof(buffer), "%+.1f ppm  (host %.3f BPM)",
                     ((inBpm / hostBpm) - 1.0) * 1.0e6, hostBpm);
        } else {
            snprintf(buffer, sizeof(buffer), "-  (host reports no tempo)");
        }
        stat(28.0, y, "vs host", buffer);
        y += 16.0;
    }

    if (haveSource) {
        unsigned inGaps = (unsigned)atomic_load(&status->clockInGaps);

        // notes §23
        snprintf(buffer, sizeof(buffer), "%s, %u clock%s",
                 (atomic_load(&status->clockInRunning) != 0) ? "RUNNING" : "stopped",
                 (unsigned)atomic_load(&status->clockInClocks),
                 (atomic_load(&status->clockInClocks) == 1) ? "" : "s");
        stat(28.0, y, "Transport", buffer);
        y += 16.0;

        if (inGaps > 0) {
            snprintf(buffer, sizeof(buffer), "%u - the window restarted that often", inGaps);
            stat(28.0, y, "Dropouts", buffer);
            y += 16.0;
        }
    }
    y += 10.0;

    // notes §24
    unsigned hits   = (unsigned)atomic_load(&status->hits);
    double   jitter = atomic_load(&status->roundTripJitterMs);
    bool     held   = (!measuring && !monitor && (hits > 0));

    heading_at(20.0, y, held ? "MEASURED DEVICE" MS_HELD_SUFFIX : "MEASURED DEVICE", !held);
    y += 20.0;

    if (held) {
        note(28.0, y - 4.0, "nothing is being listened for - switch Mode to Generate + measure");
        y += 12.0;
    }

    if (hits == 0) {
        // NOT "waiting for audio" IN CLOCK-ONLY MODE, which would be a lie about what the plug-in is
        // doing: it is not waiting, it is not listening.
        stat_at(28.0, y, "Round trip",
                measuring ? "waiting for audio" : "-  (not measuring in this mode)", measuring);
        y += 16.0;
    } else if (monitor) {
        // NO ROUND TRIP IN MONITOR MODE, and a dash rather than the last value it held. A stale
        // latency left on screen beside live jitter figures is exactly the sort of thing that gets
        // written down as a measurement an hour later.
        stat(28.0, y, "Round trip", "-  (no reference: listening only)");
        y += 16.0;

        snprintf(buffer, sizeof(buffer), "%.3f ms", jitter);
        stat(28.0, y, "Jitter RMS", buffer);
        y += 16.0;

        snprintf(buffer, sizeof(buffer), "%.3f ms", atomic_load(&status->roundTripPeakDevMs));
        stat(28.0, y, "Peak deviation", buffer);
        y += 16.0;

        snprintf(buffer, sizeof(buffer), "%u onsets fitted",
                 (unsigned)atomic_load(&status->monitorOnsets));
        stat(28.0, y, "Window", buffer);
        y += 16.0;
    } else {
        snprintf(buffer, sizeof(buffer), "%.3f ms", atomic_load(&status->roundTripMeanMs));
        stat_at(28.0, y, "Round trip", buffer, !held);
        y += 16.0;

        snprintf(buffer, sizeof(buffer), "%.3f ms", jitter);
        stat_at(28.0, y, "Jitter RMS", buffer, !held);
        y += 16.0;

        snprintf(buffer, sizeof(buffer), "%.3f ms", atomic_load(&status->roundTripPeakDevMs));
        stat_at(28.0, y, "Peak deviation", buffer, !held);
        y += 16.0;

        snprintf(buffer, sizeof(buffer), "%.3f / %.3f ms",
                 atomic_load(&status->roundTripMinMs), atomic_load(&status->roundTripMaxMs));
        stat_at(28.0, y, "Min / max", buffer, !held);
        y += 16.0;
    }
    // THE COUNTS ARE THE PROVENANCE - how many hits the held figures rest on - so they are kept and
    // dimmed rather than dropped. They are also the reason clock-only mode exists: while it is on,
    // no expectation is registered and "missed" cannot climb against silence.
    snprintf(buffer, sizeof(buffer), "%u hit, %u missed, %u spurious",
             hits, (unsigned)atomic_load(&status->missed), (unsigned)atomic_load(&status->spurious));
    stat_at(28.0, y, "Detections", buffer, measuring || monitor);
    y         += 16.0;

    // A NUMBER OR AN HONEST WAIT, never a figure that swings. Below the window length the reading is
    // dominated by whatever the scheduler last did rather than by any drift, so the panel shows the
    // window filling instead.
    if (atomic_load(&status->driftValid)) {
        snprintf(buffer, sizeof(buffer), "%+.1f ppm", atomic_load(&status->driftPpm));
    } else {
        snprintf(buffer, sizeof(buffer), "measuring - %.0f of %.0f s",
                 atomic_load(&status->driftSeconds), (double)MS_STATS_DRIFT_SECONDS);
    }
    stat(28.0, y, "Clock drift", buffer);
    y         += 26.0;

    // notes §25
    bool   breakdownLive = measuring;

    heading_at(20.0, y, monitor ? "LATENCY BREAKDOWN   -   NOT APPLICABLE WHILE MONITORING"
               : (hits > 0) && !measuring ? "LATENCY BREAKDOWN" MS_HELD_SUFFIX
                                          : "LATENCY BREAKDOWN", breakdownLive);
    y         += 20.0;

    double lead          = atomic_load(&status->scheduleLeadMs);
    double roundTrip     = atomic_load(&status->roundTripMeanMs);
    double block         = atomic_load(&status->blockMs);
    double inputPath     = atomic_load(&status->inputPathMs);
    double compensat     = atomic_load(&status->compensationMs);
    double total         = lead + roundTrip;
    bool   haveTrip      = (hits > 0) && !monitor;
    bool   haveInput     = (inputPath > 0.0);

    // The remainder, once every term that IS known has been taken out of the measured round trip.
    double known         = block + (haveInput ? inputPath : 0.0);
    double remainder     = (roundTrip > known) ? (roundTrip - known) : 0.0;

    term(28.0, y, 510.0, "Schedule lead", lead, total, !monitor, (tRgb){0.35, 0.55, 0.85},
         breakdownLive);
    y         += 15.0;
    term(28.0, y, 510.0, "Host buffer", block, total, (block > 0.0) && !monitor,
         (tRgb){0.40, 0.65, 0.60}, breakdownLive);
    y         += 15.0;
    term(28.0, y, 510.0, "Interface A/D", inputPath, total, haveInput && !monitor,
         (tRgb){0.55, 0.45, 0.80}, breakdownLive);
    y         += 15.0;
    // notes §26
    term(28.0, y, 510.0, haveInput ? "Device MIDI to audio" : "Device + interface",
         remainder, total, haveTrip, (tRgb){0.85, 0.55, 0.30}, breakdownLive);
    y         += 19.0;

    // notes §27
    snprintf(buffer, sizeof(buffer), "%.2f ms   =  %.2f lead + %.2f device", lead + remainder,
             lead, remainder);
    stat_at(28.0, y, "Musical delay", haveTrip ? buffer : "-", breakdownLive);
    y         += 16.0;

    // notes §28
    if (compensat != 0.0) {
        // SHORT ON PURPOSE: the button sits at x 372 on this same row, and the value text starts
        // at 178. A longer sentence than this runs under it.
        snprintf(buffer, sizeof(buffer), "%.2f ms  (advance %.2f)", compensat, compensat + lead);
    } else {
        snprintf(buffer, sizeof(buffer), "off");
    }
    stat_at(28.0, y, "Compensation", buffer, sending);

    // notes §29
    gApplyMs   = remainder;
    gApplyLive = haveTrip && (remainder > 0.0);
    gApplyBox  = (tRectangle){{
                                  372.0, y - 4.0
                              }, {
                                  166.0, 18.0
                              }
    };

    set_rgb_colour(gApplyLive ? (tRgb){0.22, 0.34, 0.30}
                                                         : (tRgb){0.15, 0.15, 0.17});
    render_rectangle(mainArea, gApplyBox);

    if (gApplyLive) {
        snprintf(buffer, sizeof(buffer), "Use measured  %.2f ms", remainder);
    } else {
        snprintf(buffer, sizeof(buffer), "Use measured  -");
    }
    set_rgb_colour(gApplyLive ? (tRgb){0.86, 0.92, 0.88}
                                                         : (tRgb)MS_HELD_CAPTION);
    render_text(mainArea, (tRectangle){{gApplyBox.coord.x + 8.0, gApplyBox.coord.y + 4.0},
                                       {0.0, 11.0}
                }, buffer);
    y += 16.0;

    // notes §30
    snprintf(buffer, sizeof(buffer), "%+.2f ms", remainder - compensat);
    stat_at(28.0, y, "Residual", haveTrip ? buffer : "-", breakdownLive);

    // notes §31
    double       verdictY    = y + 26.0;
    double       graphY      = verdictY + 20.0;
    double       graphH      = (MS_CANVAS_H - MS_GRAPH_CAPTION_H - MS_GRAPH_MARGIN_H) - graphY;

    if (graphH < MS_GRAPH_MIN_H) {
        graphH = MS_GRAPH_MIN_H;
    } else if (graphH > MS_GRAPH_MAX_H) {
        graphH = MS_GRAPH_MAX_H;
    }
    // notes §32
    bool         verdictLive = measuring || monitor;

    set_rgb_colour(verdictLive ? (tRgb)MS_CAPTION_GREY : (tRgb)MS_HELD_CAPTION);
    render_text(mainArea, (tRectangle){{20.0, verdictY}, {0.0, 12.0}}, "TIMING QUALITY");

    const char * verdict     = quality(jitter, hits);
    char         verdictText[64];

    snprintf(verdictText, sizeof(verdictText), "%s%s", verdict, verdictLive ? "" : "   (held)");

    set_rgb_colour(!verdictLive ? (tRgb)MS_HELD_FIGURE
                   : (hits < 4) ? (tRgb)MS_CAPTION_GREY
                   : (jitter < 0.75) ? (tRgb){0.40, 0.85, 0.50}
                   : (jitter < 2.0) ? (tRgb){0.90, 0.75, 0.25}
                   : (tRgb){0.90, 0.35, 0.25});
    render_text(mainArea, (tRectangle){{20.0 + STAT_VALUE_DX, verdictY}, {0.0, 12.0}}, verdictText);

    graph(28.0, graphY, 504.0, graphH, status, verdictLive);

    set_rgb_colour(verdictLive ? (tRgb)MS_CAPTION_GREY : (tRgb)MS_HELD_CAPTION);
    render_text(mainArea, (tRectangle){{28.0, graphY + graphH + 4.0}, {0.0, 10.0}},
                verdictLive ? "deviation from the mean round trip"
                            : "deviation from the mean round trip - frozen, nothing is being measured");

    tip((tRectangle){{20.0, verdictY - 2.0}, {MS_CANVAS_W - 40.0, 18.0}}, "QUALITY", "TIMING QUALITY");
    tip((tRectangle){{28.0, graphY}, {504.0, graphH + 14.0}}, "QUALITY", "Deviation");
    // after the rows they stand on
    tip(gClearBox, "BUTTON", "Clear these figures");
    tip(gApplyBox, "BUTTON", "Use measured");

    // LAST, so it draws over everything - and the hover update goes here rather than in the click
    // path because the highlight has to follow the pointer while no button is down.
    draw_menu_and_dialogs();

    render_backend_flush();
}

// notes §33
static double step_value(double normalized, double stepMs) {
    double ms = (normalized * MS_COMPENSATE_MAX) + stepMs;

    ms = round(ms / MS_STEP_FINE) * MS_STEP_FINE;

    if (ms < 0.0) {
        ms = 0.0;
    }

    if (ms > MS_COMPENSATE_MAX) {
        ms = MS_COMPENSATE_MAX;
    }
    return ms / MS_COMPENSATE_MAX;
}

bool ms_draw_click(double x, double y, tMsEditRequest * request) {
    request->which = eMsEditNone;
    tooltip_pressed(true);     // a press hides the tip until the pointer moves off; no release is told of
    tooltip_pressed(false);

    // A dialog is modal: every click is its own while it is up
    if (alert_dialog_active()) {
        handle_alert_dialog_mouse_down((tCoord){x, y});
        handle_alert_dialog_click((tCoord){x, y});
        return false;
    }

    // THE MENU GETS FIRST REFUSAL, and a click anywhere while it is open belongs to it - either
    // choosing an item or dismissing it. Letting the click fall through to the rows underneath would
    // mean dismissing the menu and working a control in the same gesture.
    if (gContextMenu.active) {
        gMenuChoice = -1;
        handle_context_menu_click((tCoord){x, y});

        if ((gMenuChoice >= 0) && (gMenuFor != eMsEditNone)) {
            request->which = gMenuFor;

            if (gMenuFor == eMsEditMidiDest) {
                request->normalized = (double)gMenuChoice / (double)MS_MIDI_MAX_DEST;
            } else if (gMenuFor == eMsEditClockSource) {
                request->normalized = (double)gMenuChoice / (double)MS_MIDI_MAX_SOURCE;
            } else if (gMenuFor == eMsEditMode) {
                request->normalized = ms_mode_normalized((tMsMode)gMenuChoice);
            } else {
                request->normalized = (double)gMenuChoice / (double)(MS_AUDIO_SOURCES - 1);
            }
            gMenuChoice    = -1;
            gMenuFor       = eMsEditNone;
            return true;
        }
        return true;    // consumed, whether it chose something or dismissed
    }

    if (handle_menu_bar_click(gMenuBar, menu_bar_rect(), (tCoord){x, y})) {
        return false;
    }

    // THE BUTTON FIRST, because it is the only control outside the row block and its rect is
    // whatever the last frame put it at - gated on gApplyLive so a stale rect from before a mode
    // change cannot be clicked into a value.
    if (gClearLive && hit(gClearBox, x, y)) {
        // NO VALUE, because there is nothing to set - see eMsEditClearStats. The editor turns this
        // into a post on tMsStatus rather than a parameter edit.
        request->which      = eMsEditClearStats;
        request->normalized = 0.0;
        return true;
    }

    if (gApplyLive && hit(gApplyBox, x, y)) {
        double ms = gApplyMs;

        if (ms < 0.0) {
            ms = 0.0;
        } else if (ms > MS_COMPENSATE_MAX) {
            ms = MS_COMPENSATE_MAX;
        }
        request->which      = eMsEditCompensate;
        request->normalized = ms / MS_COMPENSATE_MAX;
        return true;
    }

    if (hit(row_value(0), x, y)) {
        // notes §34
        ms_midi_refresh_if_changed();

        // The whole destination list plus the None at the top of it.
        open_menu(eMsEditMidiDest, ms_midi_count() + 1, row_value(0));
        return true;
    }

    if (hit(row_value(1), x, y)) {
        open_menu(eMsEditAudioSource, MS_AUDIO_SOURCES, row_value(1));
        return true;
    }
    // A MILLISECOND ON THE OUTER PAIR AND A TENTH ON THE INNER. The millisecond is what it takes to
    // reach a device's figure by hand; the tenth is what it takes to trim one, and trimming is the
    // common case now that "Use measured" does the travelling. See MS_STEP_FINE.
    {
        const double step[4] = {-MS_STEP_COARSE, -MS_STEP_FINE, MS_STEP_FINE, MS_STEP_COARSE};

        for (int slot = 0; slot < 4; slot++) {
            if (hit(row_arrow(2, slot), x, y)) {
                request->which      = eMsEditCompensate;
                request->normalized = step_value(gCompensate, step[slot]);
                return true;
            }
        }
    }

    // notes §35
    if (hit(row_value(3), x, y)) {
        open_menu(eMsEditMode, (int)eMsModeCount, row_value(3));
        return true;
    }

    if (hit(row_value(4), x, y)) {
        ms_midi_refresh_if_changed();   // as the destination row above, and for the same reason

        // The whole source list plus the None at the top of it.
        open_menu(eMsEditClockSource, ms_midi_source_count() + 1, row_value(4));
        return true;
    }
    return false;
}
