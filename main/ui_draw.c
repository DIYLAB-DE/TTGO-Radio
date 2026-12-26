// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include <stdio.h>
#include <string.h>
#include "I18n.h"
#include "gfx.h"
#include "ui_draw.h"

// Colours
#define C_BG     RGB(0, 0, 0)
#define C_BAR    RGB(22, 28, 36)
#define C_TEXT   RGB(255, 255, 255)
#define C_DIM    RGB(150, 160, 172)
#define C_FAINT  RGB(70, 78, 88)
#define C_ACCENT RGB(255, 176, 0)
#define C_OK     RGB(60, 210, 110)
#define C_WARN   RGB(255, 150, 20)
#define C_ERR    RGB(255, 80, 70)
#define C_BT     RGB(0, 130, 252)

// Layout: narrow column next to the buttons, the rest is content
#define HINT_W 24
#define MAIN_W (LCD_WIDTH - HINT_W)
#define PAD    6
#define BAR_H  20

#define BAR_GAP    5  ///< status bar: distance between icons and texts
#define BAR_WIFI_W 28 ///< status bar: width of the field for the Wi-Fi icon
#define BAR_BT_W   17 ///< status bar: width of the field for the Bluetooth icon including the distance in front of it
#define BAR_NAME_X 49 ///< status bar: start of the device name, letters that begin with a vertical stroke add another free pixel on the left
#define BAR_VOL_W  49 ///< status bar: width of the field for the volume including the margin

#define FOOT_Y     116                   ///< footer: top edge
#define FOOT_H     (LCD_HEIGHT - FOOT_Y) ///< footer: height
#define FOOT_VU_DY 2                     ///< footer next to the level meter: the text field starts this much lower, which puts the text one pixel below the centre of the line

#define VU_BAR_W  3                             ///< level meter: width of a segment
#define VU_BAR_H  6                             ///< level meter: height of a segment
#define VU_STEP_X (VU_BAR_W + 1)                ///< level meter: distance from segment to segment
#define VU_STEP_Y (VU_BAR_H + 3)                ///< level meter: distance between the rows for left and right
#define VU_Y      (FOOT_Y + 2)                  ///< level meter: top edge of the row for left
#define VU_W      (UI_VU_STEPS * VU_STEP_X - 1) ///< level meter: width of a row
#define VU_GAP    6                             ///< level meter: distance to the text on its left
#define VU_YELLOW 19                            ///< level meter: yellow from this segment on, which is -10 dBFS
#define VU_RED    22                            ///< level meter: red from this segment on, which is -4 dBFS

#define HINT_H     36 ///< height of the field next to a button
#define MENU_W     11 ///< menu icon: width of the bars
#define MENU_BAR_H 2  ///< menu icon: height of a bar and distance to the next one
#define MENU_BARS  3  ///< menu icon: number of bars

// ===================================================================
// Record of what was drawn last
// ===================================================================
enum
{
    R_HINT,
    R_BAR_WIFI,
    R_BAR_BT,
    R_BAR_VOL,
    R_NUM,
    R_STATE,
    R_NAME,
    R_TITLE,
    R_FOOT,
    R_VU,
    R_VOLNUM,
    R_VOLBAR,
    R_MENU_TITLE,
    R_MENU_0,
    R_MENU_1,
    R_MENU_2,
    R_MENU_3,
    R_MSG_TITLE,
    R_MSG_0,
    R_MSG_1,
    R_MSG_2,
    R_MSG_3,
    R_MSG_4,
    R_MSG_REST,
    R_COUNT
};

static uint32_t s_seen[R_COUNT];
static int s_screen = -1;
static int s_flip = -1;
static uint8_t s_vu[2]; ///< level on display, valid while R_VU is drawn

static uint32_t h_init(void)
{
    return 2166136261u;
}

static uint32_t h_int(uint32_t h, uint32_t v)
{
    for (int i = 0; i < 4; i++)
    {
        h = (h ^ (v & 0xFF)) * 16777619u;
        v >>= 8;
    }
    return h;
}

static uint32_t h_str(uint32_t h, const char *s)
{
    while (*s)
        h = (h ^ (uint8_t)*s++) * 16777619u;
    return h_int(h, 0x1F);
}

static bool changed(int region, uint32_t h)
{
    h |= 1; // 0 means "never drawn"
    if (s_seen[region] == h)
        return false;
    s_seen[region] = h;
    return true;
}

static const char *hint_icon(uint8_t hint)
{
    switch (hint)
    {
    case HINT_UP: return ICON_UP;
    case HINT_DOWN: return ICON_DOWN;
    case HINT_OK: return ICON_OK;
    case HINT_BACK: return ICON_BACK;
    case HINT_PLUS: return ICON_PLUS;
    case HINT_MINUS: return ICON_MINUS;
    case HINT_NEXT: return ICON_RIGHT;
    default: return "";
    }
}

// Menu icon made of equal bars at equal distances. It looks the same when rotated by 180 degrees, the character ICON_BARS does not.
static void draw_menu_icon(int x, int y, int w, int h, uint16_t color, bool flip)
{
    int bx = x + (w - MENU_W + flip) / 2;
    int by = y + (h - (2 * MENU_BARS - 1) * MENU_BAR_H + flip) / 2;
    gfx_fill(x, y, bx - x, h, C_BG);
    gfx_fill(bx + MENU_W, y, x + w - bx - MENU_W, h, C_BG);
    gfx_fill(bx, y, MENU_W, by - y, C_BG);
    for (int i = 0; i < MENU_BARS; i++)
    {
        gfx_fill(bx, by, MENU_W, MENU_BAR_H, color);
        by += MENU_BAR_H;
        int gap = i < MENU_BARS - 1 ? MENU_BAR_H : y + h - by;
        gfx_fill(bx, by, MENU_W, gap, C_BG);
        by += gap;
    }
}

// Column with the button icons
static void draw_hints(const ui_model_t *m, int hx)
{
    if (!changed(R_HINT, h_int(h_int(h_int(h_init(), m->hint_top), m->hint_bottom), m->hint_menu)))
        return;
    int line_x = m->flip ? hx + HINT_W - 1 : hx;
    int box_x = m->flip ? hx : hx + 1;
    gfx_fill(line_x, 0, 1, LCD_HEIGHT, C_FAINT);
    gfx_icon(box_x, 0, HINT_W - 1, HINT_H, &font_m, C_ACCENT, C_BG, hint_icon(m->hint_top), m->flip);
    draw_menu_icon(box_x, HINT_H, HINT_W - 1, LCD_HEIGHT - 2 * HINT_H, m->hint_menu ? C_FAINT : C_BG, m->flip);
    gfx_icon(box_x, LCD_HEIGHT - HINT_H, HINT_W - 1, HINT_H, &font_m, C_ACCENT, C_BG, hint_icon(m->hint_bottom), m->flip);
}

// Text in the status bar. The field starts one pixel lower, which puts capitals and digits exactly in the centre of the bar.
static void draw_bar_text(int x, int w, uint16_t color, int align, const char *s)
{
    gfx_fill(x, 0, w, 1, C_BAR);
    gfx_text(x, 1, w, BAR_H - 1, &font_s, color, C_BAR, align, s);
}

// Wi-Fi icon for the signal strength: at 1 only the dot is lit, each further level adds an arc from the inside out.
static const char *wifi_icon(uint8_t level)
{
    switch (level)
    {
    case 1: return ICON_WIFI_1;
    case 2: return ICON_WIFI_2;
    case 3: return ICON_WIFI_3;
    default: return ICON_WIFI;
    }
}

// Status bar: Wi-Fi | Bluetooth device | volume
static void draw_bar(const ui_model_t *m, int x)
{
    const char *wifi = m->wifi == UI_WIFI_OK ? wifi_icon(m->wifi_level) : ICON_WIFI;
    if (changed(R_BAR_WIFI, h_str(h_int(h_init(), m->wifi), wifi)))
    {
        uint16_t c = m->wifi == UI_WIFI_OK ? C_OK : m->wifi == UI_WIFI_AP       ? C_ACCENT
                                                : m->wifi == UI_WIFI_CONNECTING ? C_WARN
                                                                                : C_FAINT;
        gfx_text(x, 0, BAR_WIFI_W, BAR_H, &font_bar, c, C_BAR, ALIGN_RIGHT, wifi);
    }
    if (changed(R_BAR_BT, h_str(h_int(h_init(), m->bt), m->bt_name)))
    {
        uint16_t c = m->bt == UI_BT_OK ? C_BT : m->bt == UI_BT_NONE ? C_FAINT
                                                                    : C_WARN;
        const char *t = m->bt == UI_BT_NONE ? STR(RADIO_BT_NONE) : m->bt_name[0] ? m->bt_name
                                                                                 : STR(RADIO_BT_SEARCHING);
        int gap_x = BAR_WIFI_W + BAR_BT_W;
        gfx_text(x + BAR_WIFI_W, 0, BAR_BT_W, BAR_H, &font_bar, c, C_BAR, ALIGN_RIGHT, ICON_BT);
        gfx_fill(x + gap_x, 0, BAR_NAME_X - gap_x, BAR_H, C_BAR);
        draw_bar_text(x + BAR_NAME_X, MAIN_W - BAR_NAME_X - BAR_VOL_W, m->bt == UI_BT_OK ? C_TEXT : C_DIM, ALIGN_LEFT, t);
    }
    if (changed(R_BAR_VOL, h_int(h_init(), m->volume)))
    {
        char t[12];
        snprintf(t, sizeof t, "%d", m->volume);
        int num_w = gfx_text_width(&font_s, t) + BAR_GAP;
        int icon_w = BAR_VOL_W - PAD - num_w;
        int vol_x = x + MAIN_W - BAR_VOL_W;
        gfx_text(vol_x, 0, icon_w, BAR_H, &font_bar, C_DIM, C_BAR, ALIGN_RIGHT, m->volume ? ICON_VOL : ICON_MUTE);
        draw_bar_text(vol_x + icon_w, num_w, C_DIM, ALIGN_RIGHT, t);
        gfx_fill(x + MAIN_W - PAD, 0, PAD, BAR_H, C_BAR);
    }
}

// Level meter: two rows of segments, left on top, right below. Only during playback, otherwise the space belongs to the footer.
static void draw_vu(const ui_model_t *m, int x)
{
    bool show = m->play == UI_PLAY_PLAYING;
    bool all = changed(R_VU, h_int(h_init(), show));
    if (!show)
        return;
    int vx = x + MAIN_W - PAD - VU_W;
    if (all)
        gfx_fill(vx - VU_GAP, FOOT_Y, VU_GAP + VU_W, FOOT_H, C_BG);
    for (int ch = 0; ch < 2; ch++)
    {
        int level = m->vu[ch] < UI_VU_STEPS ? m->vu[ch] : UI_VU_STEPS;
        int from = level < s_vu[ch] ? level : s_vu[ch];
        int to = level < s_vu[ch] ? s_vu[ch] : level;
        if (all)
        {
            from = 0;
            to = UI_VU_STEPS;
        }
        for (int i = from; i < to; i++)
        {
            uint16_t on = i >= VU_RED ? C_ERR : i >= VU_YELLOW ? C_ACCENT
                                                               : C_OK;
            gfx_fill(vx + i * VU_STEP_X, VU_Y + ch * VU_STEP_Y, VU_BAR_W, VU_BAR_H, i < level ? on : C_FAINT);
        }
        s_vu[ch] = (uint8_t)level;
    }
}

static void draw_main(const ui_model_t *m, int x)
{
    int ix = x + PAD, iw = MAIN_W - 2 * PAD;
    char t[64];

    draw_bar(m, x);

    if (changed(R_NUM, h_int(h_int(h_init(), m->st_index), m->st_count)))
    {
        if (m->st_count <= 0)
            t[0] = 0;
        else if (m->st_index < 0)
            snprintf(t, sizeof t, "- / %d", m->st_count);
        else
            snprintf(t, sizeof t, "%d / %d", m->st_index + 1, m->st_count);
        gfx_text(ix, 23, 70, 17, &font_s, C_DIM, C_BG, ALIGN_LEFT, t);
    }
    if (changed(R_STATE, h_int(h_init(), m->play)))
    {
        const char *s = "";
        uint16_t c = C_DIM;
        switch (m->play)
        {
        case UI_PLAY_PLAYING:
            s = ICON_PLAY;
            c = C_OK;
            break;
        case UI_PLAY_CONNECTING:
        case UI_PLAY_BUFFERING:
            s = ICON_REFRESH;
            c = C_WARN;
            break;
        case UI_PLAY_ERROR:
            s = ICON_WARN;
            c = C_ERR;
            break;
        default:
            s = ICON_STOP;
            c = C_FAINT;
            break;
        }
        gfx_text(ix + 70, 23, iw - 70, 17, &font_s, c, C_BG, ALIGN_RIGHT, s);
    }
    if (changed(R_NAME, h_str(h_init(), m->st_name)))
    {
        gfx_text(ix, 41, iw, 31, &font_l, C_TEXT, C_BG, ALIGN_LEFT,
                 m->st_count > 0 ? m->st_name : STR(RADIO_NO_STATIONS));
    }
    if (changed(R_TITLE, h_str(h_init(), m->title)))
        gfx_text_wrap(ix, 73, iw, 21, 2, &font_m, C_ACCENT, C_BG, m->title);
    if (changed(R_FOOT, h_str(h_int(h_init(), m->play), m->foot)))
    {
        bool playing = m->play == UI_PLAY_PLAYING;
        int foot_w = playing ? iw - VU_GAP - VU_W : iw, dy = playing ? FOOT_VU_DY : 0;
        gfx_fill(ix, FOOT_Y, foot_w, dy, C_BG);
        gfx_text(ix, FOOT_Y + dy, foot_w, FOOT_H - dy, &font_s, m->play == UI_PLAY_ERROR ? C_ERR : C_DIM, C_BG,
                 ALIGN_LEFT, m->foot);
    }
    draw_vu(m, x);
    // The margins that no region covers have already been cleared by ui_draw()
}

static void draw_volume(const ui_model_t *m, int x)
{
    char t[8];
    if (changed(R_MSG_TITLE, h_str(h_init(), STR(RADIO_VOLUME))))
        gfx_text(x, 0, MAIN_W, BAR_H, &font_s, C_DIM, C_BAR, ALIGN_CENTER, STR(RADIO_VOLUME));
    if (changed(R_VOLNUM, h_int(h_init(), m->volume)))
    {
        snprintf(t, sizeof t, "%d", m->volume);
        gfx_text(x, 26, MAIN_W, 62, &font_xl, C_TEXT, C_BG, ALIGN_CENTER, t);
    }
    if (changed(R_VOLBAR, h_int(h_int(h_init(), m->volume), m->volume_max)))
    {
        int bw = MAIN_W - 48, bx = x + 24, by = 100;
        int fill = m->volume_max ? bw * m->volume / m->volume_max : 0;
        gfx_fill(bx, by, fill, 12, C_ACCENT);
        gfx_fill(bx + fill, by, bw - fill, 12, C_FAINT);
    }
}

static void draw_menu(const ui_model_t *m, int x)
{
    enum
    {
        ROWS = 4,
        ROW_H = 28
    };

    if (changed(R_MENU_TITLE, h_str(h_init(), m->menu_title)))
        gfx_text(x, 0, MAIN_W, BAR_H, &font_s, C_DIM, C_BAR, ALIGN_CENTER, m->menu_title);
    int first = 0;
    if (m->menu_count > ROWS)
    {
        first = m->menu_sel - 1;
        if (first < 0)
            first = 0;
        if (first > m->menu_count - ROWS)
            first = m->menu_count - ROWS;
    }
    for (int r = 0; r < ROWS; r++)
    {
        int i = first + r;
        const char *s = i < m->menu_count ? m->menu_items[i] : "";
        int sel = (i == m->menu_sel) && i < m->menu_count;
        if (!changed(R_MENU_0 + r, h_str(h_int(h_init(), (uint32_t)sel), s)))
            continue;
        int y = BAR_H + 2 + r * ROW_H;
        uint16_t bg = sel ? C_ACCENT : C_BG;
        gfx_fill(x, y, PAD + 2, ROW_H - 1, bg);
        gfx_text(x + PAD + 2, y, MAIN_W - 2 * PAD - 2, ROW_H - 1, &font_m, sel ? C_BG : C_TEXT, bg,
                 ALIGN_LEFT, s);
        gfx_fill(x + MAIN_W - PAD, y, PAD, ROW_H - 1, bg);
    }
}

static void draw_message(const ui_model_t *m, int x)
{
    if (changed(R_MSG_TITLE, h_str(h_init(), m->msg_title)))
        gfx_text(x, 0, MAIN_W, BAR_H, &font_s, C_DIM, C_BAR, ALIGN_CENTER, m->msg_title);
    int y = BAR_H + 4, end = y;
    for (int i = 0; i < UI_MSG_LINES; i++)
    {
        int small = (m->msg_style[i] == MSG_SMALL), big = (m->msg_style[i] == MSG_BIG);
        const font_t *f = small ? &font_s : big ? &font_h
                                                : &font_m;
        int lh = small ? 18 : big ? 28
                                  : 23;
        if (changed(R_MSG_0 + i, h_str(h_int(h_int(h_init(), m->msg_style[i]), (uint32_t)y), m->msg[i])))
        {
            uint16_t c = m->msg_style[i] == MSG_ACCENT ? C_ACCENT : small ? C_DIM
                                                                          : C_TEXT;
            if (y + lh <= LCD_HEIGHT)
                gfx_text(x + PAD, y, MAIN_W - PAD - 2, lh, f, c, C_BG, ALIGN_LEFT, m->msg[i]);
        }
        y += lh;
        if (y <= LCD_HEIGHT)
            end = y;
    }
    // The lines differ in height. If the previous message page extended further down, its text is still there.
    if (changed(R_MSG_REST, h_int(h_init(), (uint32_t)end)))
        gfx_fill(x + PAD, end, MAIN_W - PAD - 2, LCD_HEIGHT - end, C_BG);
}

void ui_draw(const ui_model_t *m, bool force)
{
    if (force || s_screen != (int)m->screen || s_flip != (int)m->flip)
    {
        memset(s_seen, 0, sizeof s_seen);
        s_screen = m->screen;
        s_flip = m->flip;
        gfx_fill(0, 0, LCD_WIDTH, LCD_HEIGHT, C_BG);
    }
    int main_x = m->flip ? HINT_W : 0;
    int hint_x = m->flip ? 0 : MAIN_W;
    draw_hints(m, hint_x);
    switch (m->screen)
    {
    case SCR_MAIN: draw_main(m, main_x); break;
    case SCR_VOLUME: draw_volume(m, main_x); break;
    case SCR_MENU: draw_menu(m, main_x); break;
    case SCR_MESSAGE: draw_message(m, main_x); break;
    }
}

void ui_draw_vu(const ui_model_t *m)
{
    if (s_screen == SCR_MAIN && m->screen == SCR_MAIN && s_flip == (int)m->flip)
        draw_vu(m, m->flip ? HINT_W : 0);
}
