// PC simulator for the display: renders sample states with the real drawing code into PPM images. Build and run: tools/uisim/run.sh
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "I18n.h"
#include "board.h"
#include "gfx.h"
#include "ui_draw.h"

static unsigned char fb[LCD_HEIGHT][LCD_WIDTH][3];
static long s_blit_px;

void lcd_blit(int x, int y, int w, int h, const uint16_t *px)
{
    for (int r = 0; r < h; r++)
    {
        for (int c = 0; c < w; c++)
        {
            uint16_t v = px[r * w + c];
            v = (uint16_t)((v << 8) | (v >> 8));
            if (x + c < 0 || x + c >= LCD_WIDTH || y + r < 0 || y + r >= LCD_HEIGHT)
            {
                fprintf(stderr, "blit außerhalb: %d,%d\n", x + c, y + r);
                continue;
            }
            unsigned char *p = fb[y + r][x + c];
            p[0] = (unsigned char)(((v >> 11) & 0x1F) * 255 / 31);
            p[1] = (unsigned char)(((v >> 5) & 0x3F) * 255 / 63);
            p[2] = (unsigned char)((v & 0x1F) * 255 / 31);
            s_blit_px++;
        }
    }
}

static void save(const char *name)
{
    char path[256];
    snprintf(path, sizeof path, "%s.ppm", name);
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6\n%d %d\n255\n", LCD_WIDTH, LCD_HEIGHT);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
}

static void base(ui_model_t *m)
{
    memset(m, 0, sizeof *m);
    m->screen = SCR_MAIN;
    m->hint_top = HINT_UP;
    m->hint_bottom = HINT_DOWN;
    m->hint_menu = true;
    m->wifi = UI_WIFI_OK;
    m->wifi_level = 4;
    m->bt = UI_BT_OK;
    strcpy(m->bt_name, "JBL Flip 5");
    m->volume = 12;
    m->volume_max = 20;
    m->st_index = 2;
    m->st_count = 12;
    strcpy(m->st_name, "Deutschlandfunk");
    strcpy(m->title, "Informationen am Mittag - Berichte, Interviews, Musik");
    m->play = UI_PLAY_PLAYING;
    strcpy(m->foot, "128 kbit/s · MP3");
    m->vu[0] = 19;
    m->vu[1] = 21;
}

// Fuzz test: arbitrary byte sequences (including broken UTF-8) must not upset the drawing code.
static unsigned s_rnd = 12345;

static unsigned rnd(void)
{
    s_rnd = s_rnd * 1103515245u + 12345u;
    return s_rnd >> 8;
}

static void rnd_str(char *dst, int max)
{
    int n = (int)(rnd() % (unsigned)max);
    for (int i = 0; i < n; i++)
    {
        unsigned r = rnd();
        dst[i] = (char)((r % 5 == 0) ? (0x80 + r % 0x80) : (r % 7 == 0) ? ' '
                                                                        : (0x20 + r % 0x5F));
    }
    dst[n] = 0;
}

// Fills all fields with random values, including nonsensical ones.
static void rnd_model(ui_model_t *m)
{
    base(m);
    m->screen = (ui_screen_t)(rnd() % 4);
    m->flip = rnd() & 1;
    m->hint_top = (uint8_t)(rnd() % 9);
    m->hint_bottom = (uint8_t)(rnd() % 9);
    m->wifi = (uint8_t)(rnd() % 5);
    m->wifi_level = (uint8_t)(rnd() % 6);
    m->bt = (uint8_t)(rnd() % 5);
    m->play = (uint8_t)(rnd() % 6);
    m->volume = (uint8_t)rnd();
    m->volume_max = (uint8_t)(rnd() % 30);
    m->st_index = (int)rnd() - 1000;
    m->st_count = (int)(rnd() % 100);
    m->vu[0] = (uint8_t)(rnd() % (UI_VU_STEPS + 3));
    m->vu[1] = (uint8_t)(rnd() % (UI_VU_STEPS + 3));
    rnd_str(m->bt_name, sizeof m->bt_name);
    rnd_str(m->st_name, sizeof m->st_name);
    rnd_str(m->title, sizeof m->title);
    rnd_str(m->foot, sizeof m->foot);
    rnd_str(m->menu_title, sizeof m->menu_title);
    rnd_str(m->msg_title, sizeof m->msg_title);
    m->menu_count = (int)(rnd() % (UI_MENU_MAX + 1));
    m->menu_sel = (int)(rnd() % (UI_MENU_MAX + 2)) - 1;
    for (int k = 0; k < UI_MENU_MAX; k++)
        rnd_str(m->menu_items[k], sizeof m->menu_items[k]);
    for (int k = 0; k < UI_MSG_LINES; k++)
    {
        rnd_str(m->msg[k], sizeof m->msg[k]);
        m->msg_style[k] = (uint8_t)(rnd() % 4);
    }
}

static void fuzz(int rounds)
{
    ui_model_t m;
    for (int i = 0; i < rounds; i++)
    {
        rnd_model(&m);
        ui_draw(&m, (rnd() % 8) == 0);
        m.vu[rnd() & 1] = (uint8_t)rnd();
        ui_draw_vu(&m);
        // Drawing routines directly as well, with odd dimensions
        char t[200];
        rnd_str(t, sizeof t);
        int x = (int)(rnd() % 260) - 10, y = (int)(rnd() % 150) - 8;
        int w = (int)(rnd() % 260) - 10, h = (int)(rnd() % 60) - 5;
        const font_t *f = (rnd() & 1) ? &font_m : (rnd() & 1) ? &font_l
                                                              : &font_xl;
        gfx_text(x, y, w, h, f, (uint16_t)rnd(), (uint16_t)rnd(), (int)(rnd() % 3), t);
        gfx_fill(x, y, w, h, (uint16_t)rnd());
        gfx_text_wrap(x & 0x7F, y & 0x3F, (w & 0x7F) + 1, 21, 1 + (int)(rnd() % 3), &font_m, 0xFFFF, 0, t);
        (void)gfx_text_width(f, t);
    }
    printf("Zufallstest: %d Runden ohne Speicherfehler\n", rounds);
}

// After every change of content, the partially redrawn picture must equal a completely drawn one. Returns the number of pictures with remnants of the previous content.
static int check_leftovers(int rounds)
{
    static unsigned char part[LCD_HEIGHT][LCD_WIDTH][3];
    ui_model_t m;
    ui_screen_t screen = SCR_MAIN;
    int bad = 0;
    for (int i = 0; i < rounds; i++)
    {
        rnd_model(&m);
        // Mostly stay in the same view, a change redraws everything anyway
        if (rnd() % 8)
            m.screen = screen;
        screen = m.screen;
        m.flip = (i / 50) & 1;
        // The controller always observes this, for example a station always has a name
        m.volume_max = 20;
        m.volume %= 21;
        if (m.st_count == 0)
            m.st_name[0] = 0;
        else if (!m.st_name[0])
            strcpy(m.st_name, "Sender");
        ui_draw(&m, false);
        // The level meter keeps running on its own between two pictures
        for (unsigned k = rnd() % 4; k > 0; k--)
        {
            m.vu[rnd() & 1] = (uint8_t)(rnd() % (UI_VU_STEPS + 1));
            ui_draw_vu(&m);
        }
        memcpy(part, fb, sizeof part);
        ui_draw(&m, true);
        if (memcmp(part, fb, sizeof part) != 0)
            bad++;
    }
    printf("Restprüfung: %d Wechsel, %d mit Resten des vorigen Bilds\n", rounds, bad);
    return bad;
}

// ===================================================================
// Position of the icons next to the buttons
// ===================================================================

// Fields of the icons in the normal position. The dimensions must match ui_draw.c.
#define ICON_X 217
#define ICON_W (LCD_WIDTH - ICON_X)
#define ICON_H 36

typedef struct
{
    int left, top, right, bottom; ///< distance from the visible area to the edges of the field
} margin_t;

// Draws the model and rotates the picture back if m->flip is set. Every pixel is then where it is on the glass.
static void draw_on_glass(const ui_model_t *m)
{
    ui_draw(m, true);
    for (int i = 0; m->flip && i < LCD_WIDTH * LCD_HEIGHT / 2; i++)
    {
        unsigned char tmp[3], *a = fb[0][0] + 3 * i, *b = fb[0][0] + 3 * (LCD_WIDTH * LCD_HEIGHT - 1 - i);
        memcpy(tmp, a, 3);
        memcpy(a, b, 3);
        memcpy(b, tmp, 3);
    }
}

static margin_t icon_margin(int y, int h)
{
    margin_t m = { ICON_W, h, ICON_W, h };
    for (int r = 0; r < h; r++)
    {
        for (int c = 0; c < ICON_W; c++)
        {
            const unsigned char *p = fb[y + r][ICON_X + c];
            if (!p[0] && !p[1] && !p[2])
                continue;
            if (c < m.left)
                m.left = c;
            if (ICON_W - 1 - c < m.right)
                m.right = ICON_W - 1 - c;
            if (r < m.top)
                m.top = r;
            m.bottom = h - 1 - r;
        }
    }
    return m;
}

static int check_icon(const char *name, const ui_model_t *normal, const ui_model_t *flipped, int y, int h)
{
    draw_on_glass(normal);
    margin_t a = icon_margin(y, h);
    draw_on_glass(flipped);
    margin_t b = icon_margin(y, h);
    bool centred = abs(a.left - a.right) <= 1 && abs(a.top - a.bottom) <= 1;
    if (centred && memcmp(&a, &b, sizeof a) == 0)
        return 0;
    printf("  %s bei y=%d: Rand links/oben/rechts/unten %d/%d/%d/%d, gedreht %d/%d/%d/%d\n", name, y,
           a.left, a.top, a.right, a.bottom, b.left, b.top, b.right, b.bottom);
    return 1;
}

// Every icon must be centred in its field and stay in the same place on the glass when the picture is rotated. Returns the number of deviations.
static int check_icons(void)
{
    static const char *const names[] = { "", "UP", "DOWN", "OK", "BACK", "PLUS", "MINUS", "NEXT" };
    static unsigned char normal[LCD_HEIGHT][LCD_WIDTH][3];
    ui_model_t a, b;
    int bad = 0, total = 0;
    base(&a);
    base(&b);
    b.flip = true;
    for (uint8_t hint = HINT_UP; hint <= HINT_NEXT; hint++)
    {
        // The icon at the upper button is at the lower one when rotated, and vice versa
        a.hint_top = b.hint_bottom = hint;
        a.hint_bottom = b.hint_top = HINT_NONE;
        bad += check_icon(names[hint], &a, &b, 0, ICON_H);
        a.hint_top = b.hint_bottom = HINT_NONE;
        a.hint_bottom = b.hint_top = hint;
        bad += check_icon(names[hint], &a, &b, LCD_HEIGHT - ICON_H, ICON_H);
        total += 2;
    }
    bad += check_icon("Menü", &a, &b, ICON_H, LCD_HEIGHT - 2 * ICON_H);
    total++;
    // The menu icon must not change within itself either
    draw_on_glass(&a);
    memcpy(normal, fb, sizeof normal);
    draw_on_glass(&b);
    for (int y = ICON_H; y < LCD_HEIGHT - ICON_H; y++)
    {
        if (memcmp(normal[y][ICON_X], fb[y][ICON_X], ICON_W * 3) != 0)
        {
            printf("  Menü: Zeile %d sieht gedreht anders aus\n", y);
            bad++;
        }
    }
    printf("Symbole: %d Lagen, %d Abweichungen\n", total, bad);
    return bad;
}

// ===================================================================
// Scenes built from the real texts
// ===================================================================

enum
{
    M_SEL_STATIONS = 1, ///< menu entry for the selection of stations
    M_SEL_LANGUAGE = 5  ///< menu entry for the language
};

// favs: the menu entry for the selection is set to favourites, sel is the selected entry.
static void scene_menu(ui_model_t *m, bool favs, int sel)
{
    const unsigned items[] = { MENU_STOP, favs ? MENU_STATIONS_FAV : MENU_STATIONS_ALL, MENU_BT_SEARCH, MENU_WIFI,
                               MENU_FLIP, MENU_LANGUAGE, COMMON_INFO, COMMON_BACK };
    base(m);
    m->screen = SCR_MENU;
    m->hint_top = HINT_OK;
    m->hint_bottom = HINT_DOWN;
    m->hint_menu = false;
    STRF(m->menu_title, MENU_TITLE);
    m->menu_count = (int)(sizeof items / sizeof items[0]);
    for (int i = 0; i < m->menu_count; i++)
        snprintf(m->menu_items[i], sizeof m->menu_items[i], "%s", STR(items[i]));
    m->menu_sel = sel;
}

// The current station is not a favourite
static void scene_no_fav(ui_model_t *m)
{
    base(m);
    m->st_index = -1;
    m->st_count = 5;
    STRF(m->foot, RADIO_BITRATE, 128);
}

static void scene_setup(ui_model_t *m, const char *mac)
{
    base(m);
    m->screen = SCR_MESSAGE;
    m->hint_top = HINT_NONE;
    m->hint_bottom = HINT_NONE;
    m->wifi = UI_WIFI_AP;
    STRF(m->msg_title, SETUP_TITLE);
    STRF(m->msg[0], SETUP_JOIN, "TTGO-Radio");
    m->msg_style[0] = MSG_SMALL;
    STRF(m->msg[1], SETUP_OPEN);
    m->msg_style[1] = MSG_SMALL;
    strcpy(m->msg[2], "http://192.168.4.1");
    m->msg_style[2] = MSG_ACCENT;
    STRF(m->msg[3], SETUP_MAC);
    m->msg_style[3] = MSG_SMALL;
    strcpy(m->msg[4], mac);
    m->msg_style[4] = MSG_BIG;
}

static void scene_idle(ui_model_t *m)
{
    base(m);
    m->wifi_level = 2;
    m->bt = UI_BT_NONE;
    m->bt_name[0] = 0;
    m->play = UI_PLAY_ERROR;
    m->title[0] = 0;
    STRF(m->foot, RADIO_ERR_UNREACHABLE);
}

// ===================================================================
// Checks of the text tables
// ===================================================================

// Placeholders of a format text in order, e.g. "sd" for "%s (%d dBm)"
static void spec_of(const char *s, char *out, size_t max)
{
    size_t n = 0;
    for (; *s; s++)
    {
        if (s[0] == '%' && s[1] == '%')
        {
            s++;
        }
        else if (s[0] == '%')
        {
            s++;
            while (*s && strchr("0123456789.-+ #lhz", *s))
                s++;
            if (*s && n + 1 < max)
                out[n++] = *s;
            if (!*s)
                break;
        }
    }
    out[n] = 0;
}

// Inserts sample values so that the width can be measured
static void sample(const char *fmt, char *out, size_t max)
{
    size_t n = 0;
    for (; *fmt && n + 12 < max; fmt++)
    {
        if (fmt[0] == '%' && fmt[1] == 's')
        {
            n += (size_t)snprintf(out + n, max - n, "TTGO-Radio");
            fmt++;
        }
        else if (fmt[0] == '%' && (fmt[1] == 'd' || fmt[1] == 'u'))
        {
            n += (size_t)snprintf(out + n, max - n, "320");
            fmt++;
        }
        else
        {
            out[n++] = *fmt;
        }
    }
    out[n] = 0;
}

enum
{
    W_BAR,
    W_FOOT,
    W_FOOT_VU,
    W_NAME,
    W_TITLE,
    W_MENU,
    W_MSG_S,
    W_MSG_N
};

typedef struct
{
    unsigned key;
    int where;
} rule_t;

// Where each text appears on the display. Font and width must match the fields in ui_draw.c.
static const rule_t RULES[] = {
    { RADIO_BT_NONE, W_BAR },
    { RADIO_BT_SEARCHING, W_BAR },
    { RADIO_NO_STATIONS, W_NAME },
    { RADIO_VOLUME, W_TITLE },
    { RADIO_NO_WIFI, W_FOOT },
    { RADIO_SETUP_RUNNING, W_FOOT },
    { RADIO_WIFI_CONNECTING, W_FOOT },
    { RADIO_NO_BT_CHOSEN, W_FOOT },
    { RADIO_PAUSED, W_FOOT },
    { RADIO_LOADING, W_FOOT },
    { RADIO_CONNECTING, W_FOOT },
    { RADIO_BITRATE, W_FOOT_VU },
    { RADIO_ERR_NOT_MP3, W_FOOT },
    { RADIO_ERR_STATION, W_FOOT },
    { RADIO_ERR_LOST, W_FOOT },
    { RADIO_ERR_ADDRESS, W_FOOT },
    { RADIO_ERR_NOT_FOUND, W_FOOT },
    { RADIO_ERR_UNREACHABLE, W_FOOT },
    { RADIO_ERR_SILENT, W_FOOT },
    { COMMON_ERROR, W_FOOT },
    { COMMON_NO_MEMORY, W_FOOT },
    { COMMON_BLUETOOTH, W_TITLE },
    { COMMON_INFO, W_MENU },
    { COMMON_BACK, W_MENU },
    { MENU_TITLE, W_TITLE },
    { MENU_STOP, W_MENU },
    { MENU_START, W_MENU },
    { MENU_STATIONS_ALL, W_MENU },
    { MENU_STATIONS_FAV, W_MENU },
    { MENU_BT_SEARCH, W_MENU },
    { MENU_WIFI, W_MENU },
    { MENU_FLIP, W_MENU },
    { MENU_LANGUAGE, W_MENU },
    { MENU_BT_SCANNING, W_MSG_N },
    { MENU_BT_HINT1, W_MSG_S },
    { MENU_BT_HINT2, W_MSG_S },
    { MENU_BT_CHOOSE, W_TITLE },
    { MENU_BT_NOTHING, W_TITLE },
    { MENU_BT_AGAIN, W_MENU },
    { SETUP_TITLE, W_TITLE },
    { SETUP_JOIN, W_MSG_S },
    { SETUP_OPEN, W_MSG_S },
    { SETUP_FAILED, W_MSG_S },
    { SETUP_AGAIN, W_MSG_S },
    { SETUP_MAC, W_MSG_S },
    { SETUP_TRYING, W_MSG_N },
    { SETUP_OK, W_MSG_N },
    { SETUP_WEB, W_MSG_S },
    { SETUP_INFO_NO_WIFI, W_MSG_S },
    { SETUP_INFO_UPTIME, W_MSG_S },
};

static int check_texts(void)
{
    static const struct
    {
        const font_t *font;
        int w;
        const char *name;
    } WHERE[] = {
        [W_BAR] = { &font_s, 118, "Statuszeile" },
        [W_FOOT] = { &font_s, 204, "Fußzeile" },
        [W_FOOT_VU] = { &font_s, 103, "Fußzeile neben der Pegelanzeige" },
        [W_NAME] = { &font_l, 204, "große Zeile" },
        [W_TITLE] = { &font_s, 216, "Titelzeile" },
        [W_MENU] = { &font_m, 202, "Menüzeile" },
        [W_MSG_S] = { &font_s, 208, "Hinweis klein" },
        [W_MSG_N] = { &font_m, 208, "Hinweis normal" },
    };

    int bad = 0, total = 0;
    // 1. Placeholders must match in both languages, no text may be missing
    for (int mod = 0; mod < I18N_MODULE_COUNT; mod++)
    {
        for (size_t i = 0; i < I18n_keyCount((I18nModule)mod); i++)
        {
            unsigned key = I18N_KEY_BASE(mod) + (unsigned)i;
            const char *de = I18n_strLang(key, LANG_DE), *en = I18n_strLang(key, LANG_EN);
            char sd[16], se[16];
            spec_of(de, sd, sizeof sd);
            spec_of(en, se, sizeof se);
            total++;
            if (!de[0] || !en[0] || strcmp(sd, se) != 0)
            {
                printf("  FEHLER Platzhalter/leer: \"%s\" / \"%s\"\n", de, en);
                bad++;
            }
        }
    }
    // 2. Width on the display
    for (size_t r = 0; r < sizeof RULES / sizeof RULES[0]; r++)
    {
        for (int lang = 0; lang < LANG_COUNT; lang++)
        {
            char buf[160];
            sample(I18n_strLang(RULES[r].key, (LangIndex)lang), buf, sizeof buf);
            int w = gfx_text_width(WHERE[RULES[r].where].font, buf);
            if (w > WHERE[RULES[r].where].w)
            {
                printf("  ZU BREIT (%s, %d > %d px): \"%s\"\n", WHERE[RULES[r].where].name, w,
                       WHERE[RULES[r].where].w, buf);
                bad++;
            }
        }
    }
    printf("Textprüfung: %d Texte, %d Display-Regeln, %d Auffälligkeiten\n", total,
           (int)(sizeof RULES / sizeof RULES[0]), bad);
    return bad;
}

// ===================================================================
// Pictures for the documentation
// ===================================================================

#define DOC_IP  "192.168.1.57"
#define DOC_MAC "00:00:5E:00:53:2A" ///< from the range reserved for documentation

static void save_doc(const char *out, const char *view, const char *lang)
{
    char p[200];
    snprintf(p, sizeof p, "%s/display-%s-%s", out, view, lang);
    save(p);
}

// Renders every view once with sample data in the current language. The values match those of tools/webmock.py in demo mode.
static void docs(const char *out, const char *lang)
{
    const bool de = I18n_currentLang() == LANG_DE;
    const char *speaker = de ? "Küche" : "Kitchen";
    ui_model_t start, m;

    base(&start);
    strcpy(start.bt_name, speaker);
    start.volume = 8;
    start.st_index = de ? 27 : 31;
    start.st_count = 70;
    strcpy(start.st_name, de ? "DLF NOVA" : "KEXP");
    strcpy(start.title, "Giant Rooks - Slow Dance");
    STRF(start.foot, RADIO_BITRATE, 128);

    m = start;
    ui_draw(&m, true);
    save_doc(out, "main", lang);

    m.play = UI_PLAY_CONNECTING;
    m.bt = UI_BT_SEARCHING;
    m.title[0] = 0;
    STRF(m.foot, RADIO_WAITING_FOR, speaker);
    ui_draw(&m, true);
    save_doc(out, "waiting", lang);

    m = start;
    m.screen = SCR_VOLUME;
    m.hint_top = HINT_PLUS;
    m.hint_bottom = HINT_MINUS;
    m.hint_menu = false;
    ui_draw(&m, true);
    save_doc(out, "volume", lang);

    scene_menu(&m, false, 0);
    strcpy(m.bt_name, speaker);
    m.volume = start.volume;
    ui_draw(&m, true);
    save_doc(out, "menu", lang);

    STRF(m.menu_title, MENU_BT_CHOOSE);
    strcpy(m.menu_items[0], speaker);
    strcpy(m.menu_items[1], de ? "Kopfhörer" : "Headphones");
    STRF(m.menu_items[2], MENU_BT_AGAIN);
    STRF(m.menu_items[3], COMMON_BACK);
    m.menu_count = 4;
    m.bt = UI_BT_NONE;
    m.bt_name[0] = 0;
    ui_draw(&m, true);
    save_doc(out, "devices", lang);

    scene_setup(&m, DOC_MAC);
    m.bt = UI_BT_NONE;
    m.bt_name[0] = 0;
    m.volume = start.volume;
    ui_draw(&m, true);
    save_doc(out, "setup", lang);

    m = start;
    m.screen = SCR_MESSAGE;
    m.hint_top = HINT_NONE;
    m.hint_bottom = HINT_BACK;
    m.hint_menu = false;
    strcpy(m.msg_title, APP_NAME " " APP_VERSION);
    STRF(m.msg[0], SETUP_INFO_WIFI, de ? "Heimnetz" : "HomeNet", -58);
    strcpy(m.msg[1], "http://" DOC_IP);
    m.msg_style[1] = MSG_ACCENT;
    strcpy(m.msg[2], "MAC: " DOC_MAC);
    snprintf(m.msg[3], sizeof m.msg[3], "Bluetooth: %s", speaker);
    STRF(m.msg[4], SETUP_INFO_UPTIME, 42);
    ui_draw(&m, true);
    save_doc(out, "info", lang);
}

int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "fuzz"))
    {
        fuzz(atoi(argv[2]));
        return 0;
    }
    if (argc > 2 && !strcmp(argv[1], "reste"))
        return check_leftovers(atoi(argv[2])) ? 1 : 0;
    if (argc > 1 && !strcmp(argv[1], "texte"))
        return check_texts() ? 1 : 0;
    if (argc > 1 && !strcmp(argv[1], "symbole"))
        return check_icons() ? 1 : 0;
    if (argc > 2 && !strcmp(argv[1], "docs"))
    {
        for (int lang = 0; lang < LANG_COUNT; lang++)
        {
            const char *code = lang == LANG_DE ? "de" : "en";
            I18n_setLanguage(code);
            docs(argv[2], code);
        }
        return 0;
    }
    const char *out = argc > 1 ? argv[1] : ".";
    char p[200];
    ui_model_t m;

    I18n_setLanguage("de");
    base(&m);
    ui_draw(&m, true);
    snprintf(p, sizeof p, "%s/01_main", out);
    save(p);

    // only the title changes: only a little may be redrawn
    s_blit_px = 0;
    strcpy(m.title, "Die Ärzte - Schrei nach Liebe");
    ui_draw(&m, false);
    printf("Titelwechsel: %ld Pixel neu gezeichnet (von %d)\n", s_blit_px, LCD_WIDTH * LCD_HEIGHT);

    // only the signal strength changes: only the field of the Wi-Fi icon is redrawn
    s_blit_px = 0;
    m.wifi_level = 3;
    ui_draw(&m, false);
    printf("Empfangsstärke: %ld Pixel neu gezeichnet\n", s_blit_px);

    // only the level changes: only the segments that turn on or off are redrawn
    s_blit_px = 0;
    m.vu[0] -= 1;
    m.vu[1] += 2;
    ui_draw_vu(&m);
    printf("Pegel um drei Striche: %ld Pixel neu gezeichnet\n", s_blit_px);
    snprintf(p, sizeof p, "%s/02_title", out);
    save(p);

    base(&m);
    strcpy(m.st_name, "Radio Paradise Mellow Mix (320k)");
    strcpy(m.title, "");
    m.play = UI_PLAY_BUFFERING;
    STRF(m.foot, RADIO_LOADING);
    m.bt = UI_BT_SEARCHING;
    m.bt_name[0] = 0;
    m.wifi = UI_WIFI_CONNECTING;
    m.volume = 0;
    ui_draw(&m, false);
    snprintf(p, sizeof p, "%s/03_loading", out);
    save(p);

    scene_idle(&m);
    m.flip = true;
    ui_draw(&m, false);
    snprintf(p, sizeof p, "%s/04_error_flip", out);
    save(p);

    base(&m);
    m.screen = SCR_VOLUME;
    m.hint_top = HINT_PLUS;
    m.hint_bottom = HINT_MINUS;
    m.hint_menu = false;
    ui_draw(&m, false);
    snprintf(p, sizeof p, "%s/05_volume", out);
    save(p);

    scene_menu(&m, false, M_SEL_LANGUAGE);
    ui_draw(&m, false);
    snprintf(p, sizeof p, "%s/06_menu", out);
    save(p);

    scene_setup(&m, "24:6F:28:12:34:56");
    ui_draw(&m, false);
    snprintf(p, sizeof p, "%s/07_setup", out);
    save(p);

    // The same views in English
    I18n_setLanguage("en");
    scene_idle(&m);
    m.wifi_level = 1;
    ui_draw(&m, true);
    snprintf(p, sizeof p, "%s/08_error_en", out);
    save(p);

    scene_menu(&m, false, M_SEL_LANGUAGE);
    ui_draw(&m, false);
    snprintf(p, sizeof p, "%s/09_menu_en", out);
    save(p);

    scene_setup(&m, "DD:DD:DD:DD:DD:DD");
    ui_draw(&m, false);
    snprintf(p, sizeof p, "%s/10_setup_en", out);
    save(p);
    I18n_setLanguage("de");

    // Level meter: quiet, full and mute, the last two with a rotated picture
    base(&m);
    STRF(m.foot, RADIO_BITRATE, 320);
    m.vu[0] = 9;
    m.vu[1] = 7;
    ui_draw(&m, true);
    snprintf(p, sizeof p, "%s/11_vu_quiet", out);
    save(p);

    m.flip = true;
    m.vu[0] = m.vu[1] = UI_VU_STEPS;
    ui_draw(&m, false);
    snprintf(p, sizeof p, "%s/12_vu_full_flip", out);
    save(p);

    m.vu[0] = m.vu[1] = 0;
    ui_draw_vu(&m);
    snprintf(p, sizeof p, "%s/13_vu_mute_flip", out);
    save(p);

    // Menu entry for the selection in both states and a current station outside the favourites, in both languages
    for (int lang = 0; lang < LANG_COUNT; lang++)
    {
        const char *code = lang == LANG_DE ? "de" : "en";
        I18n_setLanguage(code);
        scene_menu(&m, false, M_SEL_STATIONS);
        ui_draw(&m, true);
        snprintf(p, sizeof p, "%s/14_menu_all_%s", out, code);
        save(p);

        scene_menu(&m, true, M_SEL_STATIONS);
        ui_draw(&m, false);
        snprintf(p, sizeof p, "%s/15_menu_fav_%s", out, code);
        save(p);

        scene_no_fav(&m);
        ui_draw(&m, false);
        snprintf(p, sizeof p, "%s/16_no_fav_%s", out, code);
        save(p);
    }
    I18n_setLanguage("de");
    return 0;
}
