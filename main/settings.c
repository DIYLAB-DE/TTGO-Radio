// Copyright (C) 2026 DIYLAB-DE
// This file is part of TTGO-Radio, licensed under the GNU General Public License version 3, see LICENSE. Additional permissions under section 7 apply, see ADDITIONAL-PERMISSION.md.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

#include "I18n.h"
#include "board.h"
#include "settings.h"

#define PART_SUBTYPE   0x80        ///< identifier of the partition `stations` in partitions.csv
#define BANK_SIZE      (32 * 1024) ///< space for one bank of the station list
#define SECTOR_SIZE    4096        ///< smallest erasable area of the flash
#define BANK_MAGIC     0x54534C53  ///< "SLST"
#define BANK_VERSION   1           ///< format of the station list
#define WORK_SIZE      512         ///< work buffer for saving, must hold a complete line
#define ERASE_PAUSE_MS 100         ///< pause after each erased sector. While erasing, both cores stand still for about 50 ms, afterwards the audio path has to refill its buffers
#define FROM_UNKNOWN   0xFF        ///< origin of a slot is not known

/**
 * @brief Header of a bank of the station list, directly followed by the text
 */
typedef struct
{
    uint32_t magic;   ///< BANK_MAGIC
    uint32_t version; ///< BANK_VERSION
    uint32_t rev;     ///< revision, of the valid banks the one with the higher revision applies
    uint32_t len;     ///< length of the text
    uint32_t crc;     ///< checksum of the text and of the fields above
} bank_head_t;

_Static_assert(sizeof(bank_head_t) + STATIONS_TEXT_MAX <= BANK_SIZE, "Die längste Liste passt nicht in einen Stand");
_Static_assert(WORK_SIZE >= STATIONS_LINE_MAX, "Die längste Zeile passt nicht in den Arbeitspuffer");

/**
 * @brief Fields of a line of the station list
 */
enum
{
    F_SHORT,
    F_NAME,
    F_URL,
    F_FAV,
    F_COUNT
};

typedef struct
{
    const char *p;
    size_t n;
} text_t;

static const char *TAG = "settings";
static nvs_handle_t s_nvs;
static SemaphoreHandle_t s_lock; ///< protects the current station list
static uint8_t s_volume = 8, s_station, s_flip, s_fav_only, s_brightness = BRIGHTNESS_MAX;
static char s_ui_lang[4] = "en";

// Current station list. The text is always in flash.
static const esp_partition_t *s_part;                  ///< partition of the station list, NULL: not present, the default list applies
static const uint8_t *s_flash;                         ///< partition in the address space
static int s_bank = -1;                                ///< current bank 0 or 1, -1: never saved
static uint32_t s_rev;                                 ///< revision of the current bank
static const char *s_text;                             ///< current text
static int s_count;                                    ///< number of used slots
static int s_favs;                                     ///< number of favourites among them
static RTC_SLOW_ATTR uint16_t s_off[STATIONS_MAX + 1]; ///< start of each line in the text, followed by the length of the text

// New bank that is being saved
static struct
{
    int bank;        ///< bank that is being written
    uint32_t len;    ///< length of the text written so far
    uint32_t crc;    ///< checksum of it
    uint32_t erased; ///< this many bytes of the bank have been erased
    int lines;       ///< number of checked lines
    int used;        ///< number of used slots among them
    size_t fill;     ///< used bytes in the work buffer
    size_t line;     ///< start of the current incomplete line in the work buffer
    bool ready;      ///< completely saved, `stations_activate()` is pending
} s_new;

static RTC_SLOW_ATTR char s_work[WORK_SIZE];
static RTC_SLOW_ATTR uint8_t s_from[STATIONS_MAX]; ///< for each new slot the previous slot or FROM_UNKNOWN
static unsigned s_err_key = WEB_SAVE_FAILED;       ///< I18n key of the last error while saving
static int s_err_arg;                              ///< number that belongs in the error text

#define EMPTY_SLOT "\t\t\t0\n" ///< line of an empty slot

// Default list for a radio without a saved station list. It is read directly from flash and must therefore have the same form as a saved list: exactly STATIONS_MAX lines. All are MP3 streams over http, only slot 12 is available over https alone. That stream breaks off after a few seconds, because no block of 14.5 KB is free for the encryption during playback.
static const char DEFAULT_STATIONS[] =
    "ANTENNE BB\tAntenne Brandenburg\thttp://www.antennebrandenburg.de/livemp3\t0\n"
    "FRITZ\tFritz\thttp://www.fritz.de/livemp3\t0\n"
    "RBB24 INFOR.\trbb24 Inforadio\thttp://www.inforadio.de/livemp3\t0\n"
    "RADIO3\tradio3\thttp://www.rbbkultur.de/livemp3\t0\n"
    "RBB 88.8\trbb 88.8\thttp://www.rbb888.de/livemp3\t0\n"
    "RADIOEINS\tradioeins\thttp://radioeins.de/livemp3\t1\n"
    "BB RADIO\tBB RADIO\thttp://streambbr.ir-media-tec.com/live/mp3-192/web/play.m3u\t0\n"
    "BRF 91.4\tBerliner Rundfunk\thttp://stream.berliner-rundfunk.de/brf/mp3-192\t1\n"
    "105'5 SPREE-R.\t105'5 Spreeradio\thttp://stream.spreeradio.de/spree/mp3-192\t0\n"
    "ENERGY BLN.\tEnergy Berlin\thttp://nrj.de/digital\t0\n"
    "PURE FM\tpure fm - berlins dance radio\thttp://s4.radionetz.de/purefm-bln.mp3\t1\n"
    "JAZZRADIO\tJazzRadio 106.8\thttps://stream.jazzradio.net/s/0b114127-f311-4cd5-a820-72ab7a2543ae/radio.mp3\t0\n"
    "METROPOL\tMetropol\thttp://streams.metropolfm.de/MetropolFM/stream.mp3\t0\n"
    "KLASSIK R.\tKlassik Radio\thttp://live.streams.klassikradio.de/klassikradio-deutschland/stream/mp3\t0\n"
    "SCHLAGER R.\tSchlager Radio Berlin-Brandenburg\thttp://addrad.io/4454rnz\t0\n"
    "RADIO TEDDY\tRadio Teddy\thttp://streamtdy.ir-media-tec.com/live/mp3-128/web/play.mp3\t0\n"
    "94,3 RS2\t94,3 rs2\thttp://stream.rs2.de/rs2/mp3-192\t0\n"
    "104.6 RTL\t104.6 RTL Hot Country\thttp://stream.104.6rtl.com/hotcountry/mp3-192/\t0\n"
    "KISS FM\tKiss Fm\thttp://stream.kissfm.de/kissfm/mp3-192/internetradio\t0\n"
    "STAR FM 87.9\tStar Fm 87.9\thttp://stream.starfm.de/berlin/mp3-192/iradio\t0\n"
    "DEFJAY\tDEFJAY\thttp://icepool.silvacast.com/DEFJAY.mp3\t0\n"
    "RADIO PALOMA\tRadio Paloma\thttp://www3.radiopaloma.de/RP-Hauptkanal.pls\t0\n"
    "PARADISO\tRadio Paradiso Berlin\thttp://streams.paradiso.de/Berlin/mp3-192/radiode/\t0\n"
    "JAM FM\tJAM FM Berlin\thttp://stream.jam.fm/jamfm-nmr/mp3-128\t0\n"
    "COSMO\tCosmo\thttp://dispatcher.rndfnk.com/wdr/cosmo/live/mp3/128/stream.mp3\t0\n"
    "DLF\tDeutschlandfunk\thttp://st01.sslstream.dlf.de/dlf/01/128/mp3/stream.mp3\t0\n"
    "DLF KULTUR\tDeutschlandfunk Kultur\thttp://st02.sslstream.dlf.de/dlf/02/128/mp3/stream.mp3\t0\n"
    "DLF NOVA\tDeutschlandfunk Nova\thttp://st03.sslstream.dlf.de/dlf/03/128/mp3/stream.mp3\t0\n"
    "DETECTOR.FM\tdetector.fm\thttp://streams.detektor.fm/wort/mp3-256/website/\t1\n"
    "SOMAFM\tSomaFM\thttp://ice1.somafm.com/groovesalad-128-mp3\t0\n"
    "SWR3\tSWR3\thttp://liveradio.swr.de/sw282p3/swr3/play.mp3\t1\n"
    "KEXP\tKEXP\thttp://live-mp3-128.kexp.org/kexp128.mp3\t1\n"
    "FIP\tFIP\thttp://direct.fipradio.fr/live/fip-midfi.mp3\t1\n"
    "PARAD. MAIN\tRadio Paradise Main Mix\thttp://stream.radioparadise.com/mp3-192\t1\n"
    "PARAD. MELLOW\tRadio Paradise Mellow Mix\thttp://stream.radioparadise.com/mellow-192\t0\n"
    "PARAD. ROCK\tRadio Paradise Rock Mix\thttp://stream.radioparadise.com/rock-192\t0\n"
    "PARAD. GLOBAL\tRadio Paradise Global Mix\thttp://stream.radioparadise.com/global-192\t0\n"
    "PARAD. R.2050\tRadio Paradise radio 2050\thttp://stream.radioparadise.com/radio2050-192\t0\n"
    "FLUXFM\tFluxFM\thttp://streams.fluxfm.de/live/mp3-320/audio/\t0\n"
    "FLUX 60S\tFlux 60s\thttp://streams.fluxfm.de/60er/mp3-320/streams.fluxfm.de/\t0\n"
    "FLUX 70S\tFlux 70s\thttp://streams.fluxfm.de/70er/mp3-320/audio/\t0\n"
    "FLUX 80S\tFlux 80s\thttp://streams.fluxfm.de/80er/mp3-320/streams.fluxfm.de/\t1\n"
    "FLUX 90S\tFlux 90s\thttp://channels.fluxfm.de/90s/stream.mp3\t0\n"
    "FLUX 2000ER\tFlux 2000er\thttp://channels.fluxfm.de/2000er/stream.mp3\t0\n"
    "FLUX KLUBR.\tFlux Klubradio\thttp://streams.fluxfm.de/klubradio/mp3-320/audio/\t0\n"
    "FLUX BOOM\tFlux BoomFM\thttp://channels.fluxfm.de/boom-fm-classics/stream.mp3\t0\n"
    "FLUX METAL\tFlux MetalFM\thttp://streams.fluxfm.de/metalfm/mp3-320/radiode/\t0\n"
    "FLUXLOUNGE\tFluxLounge\thttp://streams.fluxfm.de/lounge/mp3-320/audio/\t0\n"
    "FLUX NEO\tFlux neoFM\thttp://streams.fluxfm.de/neofm/mp3-320/radiode/\t0\n"
    "F.KOMPENS.\tFluxKompensator\thttp://streams.fluxfm.de/fluxkompensator/mp3-320/audio/\t0\n"
    "CLUBSANDW.\tClubsandwich\thttp://streams.fluxfm.de/clubsandwich/mp3-320/audio/\t0\n"
    "SOUND OF BLN\tSound Of Berlin\thttp://streams.fluxfm.de/soundofberlin/mp3-320/audio/\t0\n"
    "MINI FLUX\tMiniFlux\thttp://streams.fluxfm.de/kinder1/mp3-320/streams.fluxfm.de/\t0\n"
    "ELEKTROFLUX\tElektroFlux\thttp://streams.fluxfm.de/elektro/mp3-320/audio/\t0\n"
    "YOGA SOUNDS\tYoga Sounds\thttp://streams.fluxfm.de/yogasounds/mp3-320/streams.fluxfm.de/\t0\n"
    "INDIE DISCO\tIndie Disco\thttp://channels.fluxfm.de/indiedisco/stream.mp3\t0\n"
    "CHILLOUT\tChillout Radio\thttp://streams.fluxfm.de/chillout/mp3-320/streams.fluxfm.de/\t0\n"
    "ABS. HOT\tAbsolut Hot\thttp://absolut-hot.live-sm.absolutradio.de/absolut-hot/stream/mp3\t0\n"
    "ABS. GERM.\tAbsolut Germany\thttp://absolut-germany.live-sm.absolutradio.de/absolut-germany/stream/mp3\t0\n"
    "ABS. TOP\tAbsolut Top\thttp://absolut-top.live-sm.absolutradio.de/absolut-top/stream/mp3\t0\n"
    "ABS. RELAX\tAbsolut Relax\thttp://absolut-relax.live-sm.absolutradio.de/absolut-relax/stream/mp3\t0\n"
    "ABS. BELLA\tAbsolut Bella\thttp://absolut-bella.live-sm.absolutradio.de/absolut-bella/stream/mp3\t0\n"
    "ABS. OLDIE\tAbsolut Oldie Classics\thttp://absolut-oldieclassics.live-sm.absolutradio.de/absolut-oldieclassics/stream/mp3\t0\n"
    "ABS. CLUB\tAbsolut Top Clubnight\thttp://absolut-clubnight.live-sm.absolutradio.de/absolut-clubnight/stream/mp3\t0\n"
    "ABS. 80ER\tAbsolut 80er\thttp://absolut-80er.live-sm.absolutradio.de/absolut-80er/stream/mp3\t1\n"
    "ABS. LOVE\tAbsolut Lovesongs\thttp://absolut-lovesongs.live-sm.absolutradio.de/absolut-lovesongs/stream/mp3\t0\n"
    "ABS. MUSICXL\tAbsolut MusicXL\thttp://absolut-musicxl.live-sm.absolutradio.de/absolut-musicxl/stream/mp3\t0\n"
    "ABS. COFFEE\tAbsolut Coffeemusic\thttp://absolut-coffeemusic.live-sm.absolutradio.de/absolut-coffeemusic/stream/mp3\t0\n"
    "ABS. ROCK\tAbsolut ROCK\thttp://absolut-rock.live-sm.absolutradio.de/absolut-rock/stream/mp3\t0\n"
    "ABS. AI\tAbsolut Radio AI\thttp://absolut-ai.live-sm.absolutradio.de/absolut-ai/stream/mp3\t0\n";

static void lock(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
}

static void unlock(void)
{
    xSemaphoreGive(s_lock);
}

static uint8_t clamp_brightness(int percent)
{
    if (percent < BRIGHTNESS_MIN)
        return BRIGHTNESS_MIN;
    return (uint8_t)(percent > BRIGHTNESS_MAX ? BRIGHTNESS_MAX : percent);
}

static void put_u8(const char *key, uint8_t v)
{
    nvs_set_u8(s_nvs, key, v);
    nvs_commit(s_nvs);
}

// ===================================================================
// Station list: checking
// ===================================================================

static esp_err_t fail(esp_err_t e, unsigned key, int arg)
{
    s_err_key = key;
    s_err_arg = arg;
    return e;
}

static esp_err_t save_failed(void)
{
    ESP_LOGE(TAG, "Senderliste nicht gespeichert, Stand %d bei Byte %u", s_new.bank, (unsigned)s_new.len);
    return fail(ESP_FAIL, WEB_SAVE_FAILED, 0);
}

// Checks for valid UTF-8 without control characters. The tab separates the fields and is allowed.
static bool valid_text(const char *s, size_t len)
{
    const uint8_t *p = (const uint8_t *)s, *end = p + len;
    while (p < end)
    {
        uint8_t c = *p++;
        if (c < 0x80)
        {
            if ((c < 0x20 && c != '\t') || c == 0x7F)
                return false;
            continue;
        }
        int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2
                                             : 1;
        if (c < 0xC2 || c > 0xF4 || end - p < more)
            return false;
        // The second byte rules out overlong forms, surrogates (U+D800 to U+DFFF) and values above U+10FFFF
        uint8_t lo = c == 0xE0 ? 0xA0 : c == 0xF0 ? 0x90
                                                  : 0x80;
        uint8_t hi = c == 0xED ? 0x9F : c == 0xF4 ? 0x8F
                                                  : 0xBF;
        if (*p < lo || *p > hi)
            return false;
        for (int i = 1; i < more; i++)
        {
            if ((p[i] & 0xC0) != 0x80)
            {
                return false;
            }
        }
        p += more;
    }
    return true;
}

// Splits a line without its line end into its fields. Missing fields stay empty. Returns the number of fields, F_COUNT + 1 stands for too many.
static int split_line(const char *line, size_t len, text_t f[F_COUNT])
{
    memset(f, 0, F_COUNT * sizeof *f);
    const char *end = line + len;
    for (int i = 0; i < F_COUNT; i++)
    {
        const char *tab = memchr(line, '\t', (size_t)(end - line));
        f[i].p = line;
        f[i].n = (size_t)((tab ? tab : end) - line);
        if (!tab)
            return i + 1;
        line = tab + 1;
    }
    return F_COUNT + 1;
}

// Checks a line without its line end, no is the slot number from 1 for the error text. The lengths come first: of an overlong line only the beginning is available.
static esp_err_t check_line(const char *line, size_t len, int no)
{
    text_t f[F_COUNT];
    int n = split_line(line, len, f);
    if (f[F_SHORT].n >= STATION_SHORT_MAX)
        return fail(ESP_ERR_INVALID_ARG, WEB_SLOT_SHORT, no);
    if (f[F_NAME].n >= STATION_NAME_MAX)
        return fail(ESP_ERR_INVALID_ARG, WEB_SLOT_NAME, no);
    if (f[F_URL].n >= STATION_URL_MAX)
        return fail(ESP_ERR_INVALID_ARG, WEB_SLOT_URL, no);
    if (n != F_COUNT)
        return fail(ESP_ERR_INVALID_ARG, WEB_SLOT_FORMAT, no);
    bool fav = f[F_FAV].n == 1 && f[F_FAV].p[0] == '1';
    if (!fav && (f[F_FAV].n != 1 || f[F_FAV].p[0] != '0'))
        return fail(ESP_ERR_INVALID_ARG, WEB_SLOT_FORMAT, no);
    if (f[F_SHORT].n + f[F_NAME].n + f[F_URL].n == 0)
        return fav ? fail(ESP_ERR_INVALID_ARG, WEB_SLOT_FAV, no) : ESP_OK;
    if (!valid_text(line, len))
        return fail(ESP_ERR_INVALID_ARG, WEB_SLOT_CHARS, no);
    if (f[F_SHORT].n == 0)
        return fail(ESP_ERR_INVALID_ARG, WEB_SLOT_SHORT, no);
    if (f[F_NAME].n == 0)
        return fail(ESP_ERR_INVALID_ARG, WEB_SLOT_NAME, no);
    if (f[F_URL].n == 0)
        return fail(ESP_ERR_INVALID_ARG, WEB_SLOT_URL, no);
    if (strncmp(f[F_URL].p, "http://", 7) != 0 && strncmp(f[F_URL].p, "https://", 8) != 0)
        return fail(ESP_ERR_INVALID_ARG, WEB_SLOT_SCHEME, no);
    if (memchr(f[F_URL].p, ' ', f[F_URL].n))
        return fail(ESP_ERR_INVALID_ARG, WEB_SLOT_SPACE, no);
    return ESP_OK;
}

// ===================================================================
// Station list: reading
// ===================================================================

static const bank_head_t *bank_head(int bank)
{
    return (const bank_head_t *)(s_flash + bank * BANK_SIZE);
}

static const char *bank_text(int bank)
{
    return (const char *)(bank_head(bank) + 1);
}

static uint32_t head_crc(uint32_t text_crc, const bank_head_t *h)
{
    return esp_rom_crc32_le(text_crc, (const uint8_t *)h, offsetof(bank_head_t, crc));
}

static bool bank_valid(int bank)
{
    const bank_head_t *h = bank_head(bank);
    const char *text = bank_text(bank);
    if (h->magic != BANK_MAGIC || h->version != BANK_VERSION || h->len < STATIONS_TEXT_MIN || h->len > STATIONS_TEXT_MAX)
        return false;
    if (head_crc(esp_rom_crc32_le(0, (const uint8_t *)text, h->len), h) != h->crc)
        return false;
    int lines = 0;
    for (uint32_t i = 0; i < h->len; i++)
        lines += text[i] == '\n';
    return lines == STATIONS_MAX && text[h->len - 1] == '\n';
}

// Records where each line of a text with exactly STATIONS_MAX lines starts and counts the used slots and the favourites.
static void index_text(const char *text)
{
    const char *p = text;
    s_text = text;
    s_count = 0;
    s_favs = 0;
    for (int i = 0; i < STATIONS_MAX; i++)
    {
        s_off[i] = (uint16_t)(p - text);
        s_count += *p != '\t';
        p = strchr(p, '\n') + 1;
        s_favs += p[-2] == '1';
    }
    s_off[STATIONS_MAX] = (uint16_t)(p - text);
}

// Switches to a valid bank, -1 stands for the default list. A bank without stations keeps its revision, its content is the default list.
static void use_bank(int bank)
{
    s_bank = bank;
    s_rev = bank < 0 ? 0 : bank_head(bank)->rev;
    index_text(bank < 0 ? DEFAULT_STATIONS : bank_text(bank));
    if (s_count == 0)
        index_text(DEFAULT_STATIONS);
}

// Line of a slot in the current list, including the line end.
static text_t slot_line(int slot)
{
    return (text_t){ s_text + s_off[slot], (size_t)(s_off[slot + 1] - s_off[slot]) };
}

static bool slot_used(int slot)
{
    return slot >= 0 && slot < STATIONS_MAX && *slot_line(slot).p != '\t';
}

// Does the slot count? An empty slot is never a favourite.
static bool slot_counts(int slot, bool favs)
{
    text_t line = slot_line(slot);
    return favs ? line.p[line.n - 2] == '1' : slot_used(slot);
}

uint32_t stations_rev(void)
{
    return s_rev;
}

int stations_count(void)
{
    return s_count;
}

int stations_favourites(void)
{
    return s_favs;
}

int stations_position(int slot, bool favs)
{
    int n = 0;
    lock();
    for (int i = 0; i < slot; i++)
        n += slot_counts(i, favs);
    if (!slot_counts(slot, favs))
        n = -1;
    unlock();
    return n;
}

int stations_step(int slot, int dir, bool favs)
{
    int to = slot;
    lock();
    for (int i = 0; i < STATIONS_MAX; i++)
    {
        to = (to + dir + STATIONS_MAX) % STATIONS_MAX;
        if (slot_counts(to, favs))
        {
            break;
        }
    }
    unlock();
    return to;
}

static void copy_text(char *dst, size_t max, text_t t)
{
    if (dst && max)
        snprintf(dst, max, "%.*s", (int)t.n, t.p);
}

bool stations_get(int slot, char *name, size_t name_max, char *url, size_t url_max)
{
    lock();
    bool ok = slot_used(slot);
    if (ok)
    {
        text_t f[F_COUNT], line = slot_line(slot);
        split_line(line.p, line.n - 1, f);
        copy_text(name, name_max, f[F_NAME]);
        copy_text(url, url_max, f[F_URL]);
    }
    unlock();
    return ok;
}

bool stations_short(int slot, char *dst, size_t max)
{
    lock();
    bool ok = slot_used(slot);
    if (ok)
    {
        text_t f[F_COUNT], line = slot_line(slot);
        split_line(line.p, line.n - 1, f);
        copy_text(dst, max, f[F_SHORT]);
    }
    unlock();
    return ok;
}

const char *stations_text(size_t *len)
{
    *len = s_off[STATIONS_MAX];
    return s_text;
}

// ===================================================================
// Station list: saving
// ===================================================================

// Checks revision and length and prepares for writing to the free bank. Nothing is erased before the first data arrives.
esp_err_t stations_replace_begin(uint32_t rev, size_t len)
{
    if (rev != s_rev)
        return fail(ESP_ERR_INVALID_STATE, WEB_STALE, 0);
    if (len < STATIONS_TEXT_MIN)
        return fail(ESP_ERR_INVALID_ARG, WEB_LIST_SLOTS, STATIONS_MAX);
    if (len > STATIONS_TEXT_MAX)
        return fail(ESP_ERR_INVALID_ARG, WEB_TOO_BIG, 0);
    memset(&s_new, 0, sizeof s_new);
    s_new.bank = s_bank == 0 ? 1 : 0;
    memset(s_from, FROM_UNKNOWN, sizeof s_from);
    return s_part ? ESP_OK : save_failed();
}

// Writes the checked lines from the work buffer to flash and first erases the sectors they extend into. The first sector contains the header, from then on the old content of the free bank is invalid.
static bool write_lines(void)
{
    size_t n = s_new.line, base = (size_t)s_new.bank * BANK_SIZE, to = sizeof(bank_head_t) + s_new.len;
    while (s_new.erased < to + n)
    {
        if (esp_partition_erase_range(s_part, base + s_new.erased, SECTOR_SIZE) != ESP_OK)
            return false;
        s_new.erased += SECTOR_SIZE;
        vTaskDelay(pdMS_TO_TICKS(ERASE_PAUSE_MS));
    }
    if (esp_partition_write(s_part, base + to, s_work, n) != ESP_OK)
        return false;
    s_new.crc = esp_rom_crc32_le(s_new.crc, (const uint8_t *)s_work, n);
    s_new.len += n;
    s_new.fill -= n;
    memmove(s_work, s_work + n, s_new.fill);
    s_new.line = 0;
    return true;
}

// Checks the line whose line end has just arrived in the work buffer.
static esp_err_t finish_line(void)
{
    if (s_new.lines >= STATIONS_MAX)
        return fail(ESP_ERR_INVALID_ARG, WEB_LIST_SLOTS, STATIONS_MAX);
    const char *line = s_work + s_new.line;
    esp_err_t e = check_line(line, s_new.fill - s_new.line - 1, s_new.lines + 1);
    if (e != ESP_OK)
        return e;
    s_new.used += *line != '\t';
    s_new.lines++;
    s_new.line = s_new.fill;
    return ESP_OK;
}

esp_err_t stations_replace_add(const char *data, size_t len)
{
    while (len > 0)
    {
        size_t n = WORK_SIZE - s_new.fill;
        if (n > len)
            n = len;
        const char *nl = memchr(data, '\n', n);
        if (nl)
            n = (size_t)(nl + 1 - data);
        memcpy(s_work + s_new.fill, data, n);
        s_new.fill += n;
        data += n;
        len -= n;
        if (nl)
        {
            esp_err_t e = finish_line();
            if (e != ESP_OK)
                return e;
        }
        else if (s_new.fill == WORK_SIZE)
        {
            // If a single line fills the whole buffer, it is too long and check_line() names the field
            if (s_new.line == 0)
                return check_line(s_work, WORK_SIZE, s_new.lines + 1);
            if (!write_lines())
                return save_failed();
        }
    }
    return ESP_OK;
}

// Writes the header and verifies the bank. Only the complete header makes it valid.
esp_err_t stations_replace_end(void)
{
    if (s_new.fill > s_new.line)
    {
        esp_err_t e = stations_replace_add("\n", 1);
        if (e != ESP_OK)
            return e;
    }
    if (s_new.lines != STATIONS_MAX)
        return fail(ESP_ERR_INVALID_ARG, WEB_LIST_SLOTS, STATIONS_MAX);
    if (!write_lines())
        return save_failed();
    size_t base = (size_t)s_new.bank * BANK_SIZE;
    bank_head_t h = { .magic = BANK_MAGIC, .version = BANK_VERSION, .rev = s_rev + 1, .len = s_new.len };
    h.crc = head_crc(s_new.crc, &h);
    if (esp_partition_write(s_part, base, &h, sizeof h) != ESP_OK || memcmp(bank_head(s_new.bank), &h, sizeof h) != 0 || !bank_valid(s_new.bank))
    {
        // A header that is in flash despite the error would apply after a restart. Zeros can be written over it without erasing.
        memset(&h, 0, sizeof h);
        esp_partition_write(s_part, base, &h, sizeof h);
        return save_failed();
    }
    if (s_new.used == 0)
        memset(s_from, FROM_UNKNOWN, sizeof s_from); // the default list applies from now on, its slots have nothing to do with the previous ones
    s_new.ready = true;
    return ESP_OK;
}

esp_err_t stations_sort(uint32_t rev, const uint8_t from[STATIONS_MAX])
{
    esp_err_t e = stations_replace_begin(rev, s_off[STATIONS_MAX]);
    if (e != ESP_OK)
        return e;
    for (int i = 0; i < STATIONS_MAX; i++)
    {
        if (from[i] >= STATIONS_MAX || memchr(from, from[i], (size_t)i))
            return fail(ESP_ERR_INVALID_ARG, WEB_BAD_REQUEST, 0);
    }
    memcpy(s_from, from, sizeof s_from);
    for (int i = 0; e == ESP_OK && i < STATIONS_MAX; i++)
    {
        text_t line = slot_line(from[i]);
        e = stations_replace_add(line.p, line.n);
    }
    return e == ESP_OK ? stations_replace_end() : e;
}

esp_err_t stations_put(uint32_t rev, int slot, const char *line, size_t len)
{
    esp_err_t e = stations_replace_begin(rev, s_off[STATIONS_MAX]);
    if (e != ESP_OK)
        return e;
    if (slot < 0 || slot >= STATIONS_MAX)
        return fail(ESP_ERR_INVALID_ARG, WEB_BAD_REQUEST, 0);
    e = check_line(line, len, slot + 1);
    for (int i = 0; e == ESP_OK && i < STATIONS_MAX; i++)
    {
        text_t old = slot_line(i);
        s_from[i] = (uint8_t)i;
        if (i != slot)
        {
            e = stations_replace_add(old.p, old.n);
        }
        else
        {
            e = stations_replace_add(line, len);
            if (e == ESP_OK)
                e = stations_replace_add("\n", 1);
        }
    }
    return e == ESP_OK ? stations_replace_end() : e;
}

void stations_error_text(char *dst, size_t max)
{
    I18n_format(dst, max, s_err_key, s_err_arg);
}

static bool same_text(text_t a, text_t b)
{
    return a.n == b.n && memcmp(a.p, b.p, a.n) == 0;
}

// Finds the station old, which was in the slot slot of the previous list. Returns -1 if it no longer exists.
static int find_station(const text_t old[F_COUNT], int slot)
{
    enum
    {
        SAME_SLOT = 1,
        SAME_NAME = 2,
        SAME_URL = 4
    };

    int best = -1, best_score = SAME_SLOT;
    for (int i = 0; i < STATIONS_MAX; i++)
    {
        if (!slot_used(i))
            continue;
        if (s_from[i] != FROM_UNKNOWN)
        {
            if (s_from[i] == slot)
                return i;
            continue;
        }
        text_t f[F_COUNT], line = slot_line(i);
        split_line(line.p, line.n - 1, f);
        int score = (same_text(f[F_URL], old[F_URL]) ? SAME_URL : 0) + (same_text(f[F_NAME], old[F_NAME]) ? SAME_NAME : 0) + (i == slot ? SAME_SLOT : 0);
        if (score > best_score)
        {
            best = i;
            best_score = score;
        }
    }
    return best;
}

int stations_activate(int slot, station_change_t *change)
{
    *change = STATION_SAME;
    if (!s_new.ready)
        return slot;
    lock();
    s_new.ready = false;
    // The previous text is still in flash, it is erased by the next save at the earliest
    text_t old[F_COUNT], line = slot_line(slot);
    split_line(line.p, line.n - 1, old);
    use_bank(s_new.bank);
    int to = find_station(old, slot);
    if (to < 0)
    {
        *change = STATION_GONE;
    }
    else
    {
        text_t now[F_COUNT];
        line = slot_line(to);
        split_line(line.p, line.n - 1, now);
        if (!same_text(now[F_URL], old[F_URL]))
            *change = STATION_NEW_URL;
    }
    bool stays = slot_used(slot);
    unlock();
    ESP_LOGI(TAG, "Senderliste mit %d Sendern gilt, Revision %u, Stand %d", s_count, (unsigned)s_rev, s_bank);
    if (to >= 0)
        return to;
    return stays ? slot : stations_step(slot, 1, false);
}

// ===================================================================
// Station list: start-up
// ===================================================================

// Imports a list from NVS, lines in the form "name<TAB>address". On an error it stays there and the next start tries again.
static void import_nvs_list(void)
{
    size_t len = 0;
    if (nvs_get_blob(s_nvs, "stations", NULL, &len) != ESP_OK || len == 0)
        return;
    // NVS only hands out an entry as a whole. The block is free again before the large buffers are allocated.
    char *raw = malloc(len);
    if (!raw || nvs_get_blob(s_nvs, "stations", raw, &len) != ESP_OK)
    {
        ESP_LOGE(TAG, "Senderliste im NVS nicht lesbar, %u Byte", (unsigned)len);
        free(raw);
        return;
    }
    esp_err_t e = stations_replace_begin(s_rev, STATIONS_TEXT_MIN);
    int old = 0, station = s_station;
    const char *p = raw, *end = raw + len;
    while (e == ESP_OK && p < end)
    {
        const char *nl = memchr(p, '\n', (size_t)(end - p));
        text_t f[F_COUNT];
        split_line(p, (size_t)((nl ? nl : end) - p), f);
        p = nl ? nl + 1 : end;
        if (old == station)
            s_station = (uint8_t)s_new.lines; // if the station is left out, the following one moves into its slot
        old++;
        text_t name = f[0], url = f[1];
        // Shorten to STATION_SHORT_MAX without splitting a character
        size_t sn = name.n;
        if (sn >= STATION_SHORT_MAX)
        {
            sn = STATION_SHORT_MAX - 1;
            while (sn > 0 && ((uint8_t)name.p[sn] & 0xC0) == 0x80)
                sn--;
        }
        char line[STATIONS_LINE_MAX + 1];
        int n = snprintf(line, sizeof line, "%.*s\t%.*s\t%.*s\t0\n", (int)sn, name.p, (int)name.n, name.p, (int)url.n, url.p);
        if (name.n == 0 || n >= (int)sizeof line || check_line(line, (size_t)n - 1, s_new.lines + 1) != ESP_OK)
        {
            ESP_LOGW(TAG, "Sender '%.*s' nicht übernommen, Adresse ungültig oder zu lang (%u Byte)", (int)name.n, name.p, (unsigned)url.n);
            continue;
        }
        e = stations_replace_add(line, (size_t)n);
    }
    free(raw);
    while (e == ESP_OK && s_new.lines < STATIONS_MAX)
        e = stations_replace_add(EMPTY_SLOT, sizeof EMPTY_SLOT - 1);
    if (e == ESP_OK)
        e = stations_replace_end();
    if (e != ESP_OK)
    {
        ESP_LOGE(TAG, "Senderliste aus dem NVS nicht übernommen");
        s_station = (uint8_t)station;
        return;
    }
    s_new.ready = false;
    use_bank(s_new.bank);
    if (s_station != station)
        put_u8("station", s_station);
    ESP_LOGI(TAG, "Senderliste aus dem NVS übernommen, %d von %d Sendern", s_new.used, old);
}

static void init_stations(void)
{
    s_part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)PART_SUBTYPE, "stations");
    esp_partition_mmap_handle_t map;
    const void *flash = NULL;
    if (s_part && (s_part->size < 2 * BANK_SIZE || esp_partition_mmap(s_part, 0, 2 * BANK_SIZE, ESP_PARTITION_MMAP_DATA, &flash, &map) != ESP_OK))
        s_part = NULL;
    s_flash = flash;
    use_bank(-1);
    if (!s_part)
    {
        ESP_LOGE(TAG, "Partition für die Senderliste fehlt, es gilt die Startliste");
        return;
    }
    bool valid[2] = { bank_valid(0), bank_valid(1) };
    if (valid[0] || valid[1])
        use_bank(valid[1] && (!valid[0] || (int32_t)(bank_head(1)->rev - bank_head(0)->rev) > 0) ? 1 : 0);
    else
        import_nvs_list();
    // Once the list is valid in the partition, the entry in NVS is no longer needed
    if (s_bank >= 0 && nvs_erase_key(s_nvs, "stations") == ESP_OK)
        nvs_commit(s_nvs);
}

// ===================================================================
// Settings
// ===================================================================

void settings_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(nvs_open("radio", NVS_READWRITE, &s_nvs));
    nvs_get_u8(s_nvs, "vol", &s_volume);
    nvs_get_u8(s_nvs, "station", &s_station);
    nvs_get_u8(s_nvs, "flip", &s_flip);
    nvs_get_u8(s_nvs, "bright", &s_brightness);
    nvs_get_u8(s_nvs, "fav_only", &s_fav_only);
    s_brightness = clamp_brightness(s_brightness);
    size_t ll = sizeof s_ui_lang;
    if (nvs_get_str(s_nvs, "ui_lang", s_ui_lang, &ll) != ESP_OK)
        strcpy(s_ui_lang, "en");
    if (s_volume > VOLUME_MAX)
        s_volume = VOLUME_MAX;

    init_stations();
    if (!slot_used(s_station))
        s_station = (uint8_t)stations_step(s_station < STATIONS_MAX ? s_station : STATIONS_MAX - 1, 1, false);
    ESP_LOGI(TAG, "%d Sender, Revision %u, Stand %d, Lautstärke %d, Platz %d", s_count, (unsigned)s_rev, s_bank, s_volume, s_station);
}

int settings_volume(void)
{
    return s_volume;
}

int settings_station(void)
{
    return s_station;
}

bool settings_flip(void)
{
    return s_flip != 0;
}

void settings_set_volume(int v)
{
    if (v != s_volume)
    {
        s_volume = (uint8_t)v;
        put_u8("vol", s_volume);
    }
}

void settings_set_station(int idx)
{
    if (idx != s_station)
    {
        s_station = (uint8_t)idx;
        put_u8("station", s_station);
    }
}

bool settings_fav_only(void)
{
    return s_fav_only != 0;
}

void settings_set_fav_only(bool on)
{
    if (on != settings_fav_only())
    {
        s_fav_only = on;
        put_u8("fav_only", s_fav_only);
    }
}

void settings_set_flip(bool flip)
{
    s_flip = flip;
    put_u8("flip", s_flip);
}

int settings_brightness(void)
{
    return s_brightness;
}

void settings_set_brightness(int percent)
{
    uint8_t v = clamp_brightness(percent);
    if (v != s_brightness)
    {
        s_brightness = v;
        put_u8("bright", v);
    }
}

const char *settings_ui_language(void)
{
    return s_ui_lang;
}

void settings_set_ui_language(const char *code)
{
    strcpy(s_ui_lang, (code && code[0] == 'e' && code[1] == 'n') ? "en" : "de");
    nvs_set_str(s_nvs, "ui_lang", s_ui_lang);
    nvs_commit(s_nvs);
}

bool settings_bt_peer(uint8_t bda[6], char *name, size_t name_max)
{
    size_t len = 6;
    if (nvs_get_blob(s_nvs, "bt_addr", bda, &len) != ESP_OK || len != 6)
        return false;
    if (name && name_max)
    {
        name[0] = 0;
        size_t nl = name_max;
        nvs_get_str(s_nvs, "bt_name", name, &nl);
    }
    return true;
}

void settings_set_bt_peer(const uint8_t bda[6], const char *name)
{
    nvs_set_blob(s_nvs, "bt_addr", bda, 6);
    nvs_set_str(s_nvs, "bt_name", name ? name : "");
    nvs_commit(s_nvs);
}

void settings_clear_bt_peer(void)
{
    nvs_erase_key(s_nvs, "bt_addr");
    nvs_erase_key(s_nvs, "bt_name");
    nvs_commit(s_nvs);
}
