/* SPDX-License-Identifier: GPL-3.0-only */
#include "eapp_draw.h"
#include "src/swf/swf.h"

#define COLOR_BG       0x0000
#define COLOR_WHITE    0xffff
#define COLOR_MUTED    0x9cf3
#define COLOR_ACCENT   0x07ff
#define COLOR_PANEL    0x2104

static struct ruffle_swf_info movie;
static int inspected;
static int selection;
static char status_line[32] = "NO SWF LOADED";

#ifndef RUFFLE_DEFAULT_SWF
#define RUFFLE_DEFAULT_SWF "game.swf"
#endif

static void inspect_default_movie(void)
{
    struct eapp_file *file = eapp_file_open(RUFFLE_DEFAULT_SWF);
    if (!file) {
        inspected = 1;
        movie.valid = 0;
        return;
    }

    uint32_t size = eapp_file_size(file);
    uint8_t header[8];
    int got = eapp_file_read(file, header, sizeof header);
    eapp_file_close(file);

    inspected = 1;
    if (got != (int)sizeof header || ruffle_swf_parse_header(header, sizeof header, size, &movie) != 0) {
        movie.valid = 0;
        return;
    }
}

static void init(void)
{
    eapp_log("ruffleclassic: native eApp starting");
    eapp_random_seed(eapp_ticks_ms() ^ 0x52554646u);
}

static void input(const struct eapp_input_event *event)
{
    if (event->type != EAPP_INPUT_PRESS)
        return;

    switch (event->button) {
    case EAPP_BUTTON_MENU:
        eapp_request_exit();
        break;
    case EAPP_BUTTON_PREVIOUS:
        selection = selection > 0 ? selection - 1 : 0;
        break;
    case EAPP_BUTTON_NEXT:
        selection = selection < 1 ? selection + 1 : 1;
        break;
    case EAPP_BUTTON_CENTER:
        if (selection == 0) {
            inspect_default_movie();
        } else {
            inspected = 0;
            movie.valid = 0;
        }
        break;
    default:
        break;
    }
}

static void frame(const struct eapp_frame *frame)
{
    const struct eapp_framebuffer *fb = &frame->framebuffer;
    if (!fb->pixels)
        return;

    eapp_clear(fb, COLOR_BG);
    eapp_draw_text(fb, 12, 8, "RUFFLE CLASSIC", COLOR_WHITE, 2);
    eapp_draw_text(fb, 12, 27, "FLASH PLAYER PORT", COLOR_ACCENT, 1);
    eapp_draw_line(fb, 8, 41, (int)fb->width - 8, 41, COLOR_MUTED);

    eapp_fill_round_rect(fb, 8, 51, (int)fb->width - 16, 30, 5,
                         selection == 0 ? COLOR_PANEL : COLOR_BG);
    eapp_draw_text(fb, 16, 59, "INSPECT GAME.SWF", selection == 0 ? COLOR_ACCENT : COLOR_WHITE, 1);

    eapp_fill_round_rect(fb, 8, 86, (int)fb->width - 16, 30, 5,
                         selection == 1 ? COLOR_PANEL : COLOR_BG);
    eapp_draw_text(fb, 16, 94, "RESET STATUS", selection == 1 ? COLOR_ACCENT : COLOR_WHITE, 1);

    if (!inspected) {
        eapp_draw_text(fb, 12, 132, "STATUS: READY", COLOR_MUTED, 1);
    } else if (!movie.valid) {
        eapp_draw_text(fb, 12, 132, "STATUS: SWF NOT FOUND", COLOR_MUTED, 1);
        eapp_draw_text(fb, 12, 145, "ADD GAME.SWF TO PACKAGE", COLOR_MUTED, 1);
    } else {
        eapp_draw_text(fb, 12, 132, movie.compressed ? "STATUS: CWS CONTAINER" : "STATUS: FWS CONTAINER",
                       COLOR_ACCENT, 1);
        eapp_draw_text(fb, 12, 145, "VERSION:", COLOR_MUTED, 1);
        eapp_draw_text(fb, 66, 145, movie.version_text, COLOR_WHITE, 1);
        eapp_draw_text(fb, 12, 158, "DECLARED BYTES:", COLOR_MUTED, 1);
        eapp_draw_text(fb, 112, 158, movie.length_text, COLOR_WHITE, 1);
        eapp_draw_text(fb, 12, 180, "HEADER ONLY - NO PLAYBACK", COLOR_MUTED, 1);
    }

    eapp_draw_line(fb, 8, (int)fb->height - 22, (int)fb->width - 8, (int)fb->height - 22, COLOR_MUTED);
    eapp_draw_text(fb, 12, (int)fb->height - 15, "CLICK: SELECT  MENU: EXIT", COLOR_WHITE, 1);
}

static void shutdown(void)
{
    eapp_log("ruffleclassic: shutdown");
}

const struct eapp eapp_application = {
    .package_id = "ruffleclassic",
    .init = init,
    .input = input,
    .frame = frame,
    .shutdown = shutdown,
    .handles_music_buttons = 1,
};
