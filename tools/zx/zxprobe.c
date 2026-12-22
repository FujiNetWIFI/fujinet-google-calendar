/* zxprobe -- the Google Calendar client's ZX Spectrum tape on the FujiNet Go
 * Spectrum desktop's core (FUSE, the card's own firmware, the in-process FujiNet: the
 * user's own path, paced in real time), driven by a script of steps. After
 * fujinet-texasHoldEm's support/zxspectrum/zxprobe.c, by way of the Gmail
 * client's.
 *
 * usage: zxprobe OUTDIR MAP TAP LIBFUJINET STEPS
 *   OUTDIR gets config/ and data/ (the session's, fresh), probe.txt (the
 *   log) and what the steps write.
 * Env: MODEL (the machine for the whole run), ROM48 (a 48 BASIC ROM, whose
 * font the screen is read with), GRANT (a FujiNet's fnconfig.ini: its
 * [GoogleDrive] section, the Google grant, goes into this run's own).
 *
 * Steps, one a line (';' a comment):
 *   model NAME           16k 48k plus 128k plus2 plus2a plus3 (power cycles)
 *   boot                 CONFIG: the tape (imported to the SD) in slot 1, booted
 *   wait "TEXT" SECS     the screen (the ROM's font, plain or bold, the
 *                        program's 64 columns, or CONFIG's) has TEXT, else
 *                        FAIL; "A||B" waits for either
 *   row N "TEXT" SECS    the same, on screen row N only
 *   rowis N "TEXT"       screen row N is exactly TEXT (trailing spaces cut)
 *   attr ROW COL HEX     the cell's attribute is HEX (FLASH ignored), else FAIL
 *   key NAME[+NAME] [S]  hold Spectrum keys (ENTER, SPACE, CAPS, SYM, A, 5...)
 *                        or the joystick (JUP JDOWN JLEFT JRIGHT JFIRE)
 *   down KEYS / up KEYS  press keys and leave them down; let them go
 *   type "TEXT"          type TEXT: letters, digits, space, and . @ - _ by
 *                        SYMBOL SHIFT
 *   sleep SECS
 *   settle NAME SECS     how long the picture took to stop changing, from now
 *                        (a redraw's length): "SETTLE NAME s", FAIL past SECS
 *   keytime NAME KEY     hold KEY: the time to the picture's first change
 *   shot NAME            NAME.ppm (zx-shot.sh makes it NAME.png)
 *   text                 the screen as text, into probe.txt
 *   peek SYM [N]         N bytes at the map's SYM (or at 0xADDR)
 *   poke SYM "TEXT"      TEXT and a NUL at the map's SYM
 *   pokeb SYM HEX...     bytes at the map's SYM (or at 0xADDR)
 *   gone SECS            the program's first bytes replaced (it was left)
 *   pass
 */
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "zxdebug.h"
#include "zxsession.h"

/* the host's lock (core/zx/host.c): the machine runs a frame holding it */
void zx_host_lock(void);
void zx_host_unlock(void);

static zxsession *sess;
static zxdebug *dbg;
static const char *outdir;
static FILE *logf_;
static double start_time;

/* ---- the map ----------------------------------------------------------------- */

typedef struct { char name[48]; int addr; } sym;
static sym syms[8192];
static int nsyms;

static void load_map(const char *path)
{
    FILE *file = fopen(path, "r");
    char line[512];
    if (!file) {
        fprintf(stderr, "zxprobe: %s: %s\n", path, strerror(errno));
        exit(2);
    }
    while (fgets(line, sizeof line, file) && nsyms < 8192) {
        char name[64];
        unsigned addr;
        if (sscanf(line, "%63s = $%x ;", name, &addr) == 2 && strlen(name) < 48) {
            strcpy(syms[nsyms].name, name);
            syms[nsyms].addr = (int)addr;
            nsyms++;
        }
    }
    fclose(file);
}

/* SYM, or SYM+N */
static int sym_addr(const char *name)
{
    char base[64];
    const char *plus = strchr(name, '+');
    int len = plus ? (int)(plus - name) : (int)strlen(name);
    if (len > 63)
        return -1;
    memcpy(base, name, (size_t)len);
    base[len] = 0;
    for (int idx = 0; idx < nsyms; idx++)
        if (!strcmp(syms[idx].name, base))
            return syms[idx].addr + (plus ? atoi(plus + 1) : 0);
    return -1;
}

/* ---- little things ----------------------------------------------------------- */

static double now_s(void)
{
    struct timespec spec;
    clock_gettime(CLOCK_MONOTONIC, &spec);
    return spec.tv_sec + spec.tv_nsec / 1e9;
}

static void sleep_ms(int msecs)
{
    struct timespec spec = {msecs / 1000, (long)(msecs % 1000) * 1000000L};
    nanosleep(&spec, NULL);
}

static void logp(const char *fmt, ...)
{
    va_list args;
    fprintf(logf_, "%8.2f ", now_s() - start_time);
    va_start(args, fmt);
    vfprintf(logf_, fmt, args);
    va_end(args);
    fputc('\n', logf_);
    fflush(logf_);
}

static uint8_t peek(int addr)
{
    uint8_t value = 0;
    zxdebug_read(dbg, ZX_SPACE_CPU, (uint32_t)addr, &value, 1);
    return value;
}

/* ---- the screen as text: the ROM's and CONFIG's fonts (the session's), and
 * the program's: the 48 BASIC ROM's font with its caret and backquote, plain
 * and bold (src/zxspectrum/font.c and blit.asm) ---------------------------- */

static uint8_t font[2][96][8];
static int have_font;

static void load_font(const char *path)
{
    static const uint8_t caret[8] = {0x00, 0x08, 0x14, 0x22, 0, 0, 0, 0};
    static const uint8_t grave[8] = {0x00, 0x10, 0x08, 0x04, 0, 0, 0, 0};
    FILE *file = fopen(path, "rb");
    if (!file)
        return;
    have_font = fseek(file, 0x3D00, SEEK_SET) == 0 && fread(font[0], 1, sizeof font[0], file) == sizeof font[0];
    fclose(file);
    memcpy(font[0][0x5E - 0x20], caret, 8);
    memcpy(font[0][0x60 - 0x20], grave, 8);
    for (int glyph = 0; glyph < 96; glyph++)
        for (int line = 0; line < 8; line++)
            font[1][glyph][line] = (uint8_t)(font[0][glyph][line] | (font[0][glyph][line] >> 1));
}

/* the program's 64-column font, read out of its RAM (the map's _zx_font64):
 * each glyph drawn twice across its byte, left glyph the high nibble */
static uint8_t font64[96][8];
static int have_font64;

static int sym_addr(const char *name);

static void load_font64(void)
{
    int addr = sym_addr("_zx_font64");
    const char *path = getenv("FONT64");
    if (path && *path) {
        /* FONT64: the same layout from a file -- z88dk's font64.bin, which its
         * +zx console prints with (the fujinet-lib test programs) */
        FILE *file = fopen(path, "rb");
        if (file && fread(&font64[0][0], 1, sizeof font64, file) == sizeof font64)
            have_font64 = 1;
        if (file)
            fclose(file);
        return;
    }
    if (addr < 0)
        return;
    zxdebug_read(dbg, ZX_SPACE_CPU, (uint32_t)addr, &font64[0][0], sizeof font64);
    have_font64 = 1;
}

/* the last line a glyph is compared on: 7, or 6 when a rule fills line 7
 * (line 0, where rules usually go, is never compared) */
static int last_line(const uint8_t *cell)
{
    return cell[7] == 0xFF ? 6 : 7;
}

/* the 32-column glyph a cell is, or 0; lines 1-7, the left pixel column
 * (bit 7, where grid lines are drawn) ignored */
static char match32(const uint8_t *cell)
{
    int last = last_line(cell);
    for (int weight = 0; weight < 2 && have_font; weight++)
        for (int glyph = 1; glyph < 96; glyph++) {
            int same = 1;
            for (int line = 1; line <= last && same; line++)
                same = (cell[line] & 0x7F) == (font[weight][glyph][line] & 0x7F);
            if (same)
                return (char)(0x20 + glyph);
        }
    return 0;
}

/* the 64-column glyph in the cell's half (mask F0h or 0Fh), or 0 */
static char match64(const uint8_t *cell, uint8_t mask)
{
    uint8_t look = mask == 0xF0 ? 0x70 : 0x0F;
    int last = last_line(cell);
    for (int glyph = 0; glyph < 96 && have_font64; glyph++) {
        int same = 1;
        for (int line = 1; line <= last && same; line++)
            same = (cell[line] & look) == (font64[glyph][line] & look);
        if (same)
            return (char)(0x20 + glyph);
    }
    return 0;
}

/* screen row ROWNUM as text: a cell is one 32-column glyph, or two
 * 64-column ones, or ' ' when empty, '.' when it is none of those */
static void game_row(const uint8_t *bitmap, int rownum, char *row)
{
    int last = -1, len = 0;
    load_font64();
    for (int col = 0; col < 32; col++) {
        uint8_t cell[8];
        int blank = 1;
        for (int line = 0; line < 8; line++) {
            cell[line] = bitmap[((rownum & 0x18) << 8) | (line << 8) | ((rownum & 7) << 5) | col];
            if (line && (cell[line] & 0x7F))
                blank = 0;
        }
        if (blank) {
            row[len++] = ' ';
            continue;
        }
        char one = match32(cell), left, right;
        if (one)
            row[len++] = one;
        else if ((left = match64(cell, 0xF0)) && (right = match64(cell, 0x0F))) {
            row[len++] = left;
            row[len++] = right;
        } else
            row[len++] = '.';
        last = len - 1;
        while (last >= 0 && row[last] == ' ')
            last--;
    }
    row[last + 1] = 0;
}

static void game_text(char *out, int outsz)
{
    uint8_t bitmap[6144];
    int len = 0;
    zxdebug_read(dbg, ZX_SPACE_CPU, 0x4000, bitmap, sizeof bitmap);
    for (int rownum = 0; rownum < 24; rownum++) {
        char row[72];
        game_row(bitmap, rownum, row);
        len += snprintf(out + len, outsz > len ? outsz - len : 0, "%s\n", row);
    }
}

/* text, or any of "A||B||C" */
static int has_any(const char *buf, const char *text)
{
    char one[256];
    const char *part = text;
    for (;;) {
        const char *bar = strstr(part, "||");
        int len = bar ? (int)(bar - part) : (int)strlen(part);
        if (len > 255)
            len = 255;
        memcpy(one, part, (size_t)len);
        one[len] = 0;
        if (len && strstr(buf, one))
            return 1;
        if (!bar)
            return 0;
        part = bar + 2;
    }
}

static int screen_has(const char *text)
{
    static char buf[8192];
    zxsession_screen_text(sess, buf, sizeof buf, 0);
    if (has_any(buf, text))
        return 1;
    game_text(buf, sizeof buf);
    return has_any(buf, text);
}

static int row_has(int rownum, const char *text)
{
    uint8_t bitmap[6144];
    char row[72];
    zxdebug_read(dbg, ZX_SPACE_CPU, 0x4000, bitmap, sizeof bitmap);
    game_row(bitmap, rownum, row);
    return has_any(row, text);
}

static void print_screen(void)
{
    char buf[8192];
    zxsession_screen_text(sess, buf, sizeof buf, 0);
    logp("---- screen (ROM, CONFIG) ----\n%s----", buf);
    game_text(buf, sizeof buf);
    logp("---- screen (the game's) ----\n%s----", buf);
}

static int wait_text(const char *text, double secs)
{
    double end = now_s() + secs;
    while (now_s() < end) {
        if (screen_has(text))
            return 1;
        sleep_ms(100);
    }
    return screen_has(text);
}

static int wait_row(int rownum, const char *text, double secs)
{
    double end = now_s() + secs;
    while (now_s() < end) {
        if (row_has(rownum, text))
            return 1;
        sleep_ms(100);
    }
    return row_has(rownum, text);
}

/* ---- keys -------------------------------------------------------------------------- */

static int key_target(const char *name)
{
    static const char *const joy[ZX_JOY_PER_PORT] = {"JUP", "JDOWN", "JLEFT", "JRIGHT", "JFIRE"};
    if (!strcmp(name, "CAPS"))
        return ZX_TARGET_CAPS_SHIFT;
    if (!strcmp(name, "SYM"))
        return ZX_TARGET_SYMBOL_SHIFT;
    for (int action = 0; action < ZX_JOY_PER_PORT; action++)
        if (!strcmp(name, joy[action]))
            return ZX_TARGET_JOY(0, action);
    for (int krow = 0; krow < ZX_KEY_ROWS; krow++)
        for (int kcol = 0; kcol < ZX_KEY_COLS; kcol++) {
            const char *keyname = zx_key_name(krow, kcol);
            if (keyname && !strcmp(keyname, name))
                return ZX_TARGET_KEY(krow, kcol);
        }
    return -1;
}

/* "CAPS+6" into targets[] (at most 3); returns how many */
static int key_targets(const char *names, int *targets)
{
    char buf[64];
    int count = 0;
    snprintf(buf, sizeof buf, "%s", names);
    for (char *keyname = buf; keyname && count < 3;) {
        char *plus = strchr(keyname, '+');
        if (plus)
            *plus = 0;
        targets[count] = key_target(keyname);
        if (targets[count] < 0) {
            logp("no key %s", keyname);
            return -1;
        }
        count++;
        keyname = plus ? plus + 1 : NULL;
    }
    return count;
}

static void hold(const int *targets, int count, int down)
{
    if (down)
        for (int idx = 0; idx < count; idx++)
            zxsession_press(sess, targets[idx], 1);
    else
        for (int idx = count - 1; idx >= 0; idx--)
            zxsession_press(sess, targets[idx], 0);
}

static void press(const char *names, double secs)
{
    int targets[3], count = key_targets(names, targets);
    if (count < 0)
        return;
    hold(targets, count, 1);
    sleep_ms((int)(secs * 1000));
    hold(targets, count, 0);
    sleep_ms(100);
}

/* TEXT a key at a time: lower case plain, upper case with CAPS, and the
 * few symbols an address needs with SYMBOL SHIFT (the Spectrum's legends) */
static int type_text(const char *text)
{
    static const char *const symbols[][2] = {
        {".", "SYM+M"}, {"@", "SYM+2"}, {"-", "SYM+J"}, {"_", "SYM+0"},
        {",", "SYM+N"}, {"!", "SYM+1"}, {"?", "SYM+C"}, {":", "SYM+Z"}
    };
    for (; *text; text++) {
        char names[16];
        const char *found = NULL;
        if (*text == ' ')
            found = "SPACE";
        else if (*text >= 'a' && *text <= 'z') {
            snprintf(names, sizeof names, "%c", *text - 0x20);
            found = names;
        } else if (*text >= 'A' && *text <= 'Z') {
            snprintf(names, sizeof names, "CAPS+%c", *text);
            found = names;
        } else if (*text >= '0' && *text <= '9') {
            snprintf(names, sizeof names, "%c", *text);
            found = names;
        } else
            for (size_t idx = 0; idx < sizeof symbols / sizeof symbols[0]; idx++)
                if (*text == symbols[idx][0][0])
                    found = symbols[idx][1];
        if (!found)
            return 0;
        press(found, 0.1);
        sleep_ms(40);
    }
    return 1;
}

/* ---- pictures ------------------------------------------------------------------------ */

static void shot(const char *name)
{
    static uint32_t pixels[ZXSESSION_FB_MAX_WIDTH * ZXSESSION_FB_MAX_HEIGHT];
    uint64_t serial = 0;
    int width, height;
    char path[1024];
    zxsession_copy_frame(sess, pixels, &serial);
    zxsession_frame_size(sess, &width, &height);
    snprintf(path, sizeof path, "%s/%s.ppm", outdir, name);
    FILE *file = fopen(path, "wb");
    if (!file)
        return;
    fprintf(file, "P6\n%d %d\n255\n", width, height);
    for (int idx = 0; idx < width * height; idx++) {
        unsigned char rgb[3] = {(unsigned char)(pixels[idx] >> 16), (unsigned char)(pixels[idx] >> 8),
                                (unsigned char)pixels[idx]};
        fwrite(rgb, 1, 3, file);
    }
    fclose(file);
    logp("SHOT %s", name);
}

/* the picture's memory (bitmap and attributes), to see it change */
static void screen_mem(uint8_t *mem)
{
    zx_host_lock();
    zxdebug_read(dbg, ZX_SPACE_CPU, 0x4000, mem, 6912);
    zx_host_unlock();
}

static uint8_t pic_was[6912], pic_now[6912];

/* from now until the picture has stood still for a second: the time of its
 * last change, -1 if it never stood still within secs */
static double settle(double secs)
{
    const double still = 1.0;
    double start = now_s(), last = start;
    screen_mem(pic_was);
    while (now_s() - start < secs) {
        sleep_ms(10);
        screen_mem(pic_now);
        if (memcmp(pic_was, pic_now, sizeof pic_was)) {
            last = now_s();
            memcpy(pic_was, pic_now, sizeof pic_was);
        } else if (now_s() - last >= still)
            return last - start;
    }
    return -1;
}

/* KEYS held: the time from going down to the picture's first change, -1 if
 * none within 2 s */
static double keytime(const char *names)
{
    int targets[3], count = key_targets(names, targets);
    double start, got = -1;
    if (count < 0)
        return -1;
    screen_mem(pic_was);
    start = now_s();
    hold(targets, count, 1);
    while (now_s() - start < 2) {
        screen_mem(pic_now);
        if (memcmp(pic_was, pic_now, sizeof pic_was)) {
            got = now_s() - start;
            break;
        }
        sleep_ms(2);
    }
    sleep_ms(150);
    hold(targets, count, 0);
    return got;
}

/* ---- booting the tape from CONFIG ------------------------------------------------------- */

/* the tape's program block (the fourth: header, loader, header, code): its
 * first and last bytes, to know it has loaded and that it has gone, and
 * where it goes */
static uint8_t image_tail[32], image_head[32];
static int image_at, image_end;
static char tap_name[64];

static int read_tap(const char *path)
{
    FILE *file = fopen(path, "rb");
    uint8_t len[2], hdr[18];
    int block = 0;
    const char *slash = strrchr(path, '/');
    snprintf(tap_name, sizeof tap_name, "%s", slash ? slash + 1 : path);
    if (!file)
        return 0;
    while (fread(len, 1, 2, file) == 2) {
        long size = len[0] | len[1] << 8;
        if (block == 2 && size == 19 && fread(hdr, 1, 18, file) == 18) {
            image_at = hdr[14] | hdr[15] << 8;      /* (flag, type, name, length, then the start) */
            fseek(file, 1, SEEK_CUR);
            block++;
            continue;
        }
        if (block == 3) {
            int flag = fgetc(file), good;
            long bytes = size - 2;
            if (fread(image_head, 1, sizeof image_head, file) != sizeof image_head) {
                fclose(file);
                return 0;
            }
            fseek(file, bytes - (long)sizeof image_tail - (long)sizeof image_head, SEEK_CUR);
            good = flag == 0xFF && bytes > (long)sizeof image_tail &&
                   fread(image_tail, 1, sizeof image_tail, file) == sizeof image_tail;
            image_end = image_at + (int)bytes;
            fclose(file);
            return good;
        }
        fseek(file, size, SEEK_CUR);
        block++;
    }
    fclose(file);
    return 0;
}

static int boot(void)
{
    /* CONFIG's host 1 (the SD), the tape, slot 1, boot */
    if (!wait_text("Host Slots", 40))
        return 0;
    sleep_ms(1000);
    press("ENTER", 0.15);
    if (!wait_text(tap_name, 30))
        return 0;
    sleep_ms(3000);
    /* the bar (a yellow paper) on row 3, the tape's, under the list's header:
     * a key while CONFIG still reads the folder is lost */
    for (int tries = 0;; tries++) {
        uint8_t row2 = peek(0x5800 + 2 * 32 + 1), row3 = peek(0x5800 + 3 * 32 + 1);
        if (((row3 >> 3) & 7) == 6 && ((row2 >> 3) & 7) != 6)
            break;
        if (tries == 8)
            return 0;
        press("CAPS+6", 0.15);
        sleep_ms(1000);
    }
    press("ENTER", 0.15);
    if (!wait_text("Put it in which slot?", 20))
        return 0;
    sleep_ms(1000);
    press("ENTER", 0.15);
    if (!wait_text("Back to the hosts", 20))
        return 0;
    sleep_ms(1000);
    press("CAPS+SPACE", 0.3);
    if (!wait_text("Boot slot 1", 20))
        return 0;
    sleep_ms(1000);
    press("CAPS+SPACE", 0.3);
    /* the program is in once the block's last bytes are (the tape loads in order) */
    for (int tries = 0; tries < 900; tries++) {
        uint8_t have[32];
        sleep_ms(100);
        zxdebug_read(dbg, ZX_SPACE_CPU, (uint32_t)(image_end - (int)sizeof have), have, sizeof have);
        if (!memcmp(have, image_tail, sizeof have)) {
            sleep_ms(500);
            return 1;
        }
    }
    return 0;
}

/* ---- steps ------------------------------------------------------------------------------ */

static void arg_text(const char *from, char *out, int outsz)
{
    while (*from == ' ' || *from == '\t')
        from++;
    int quoted = *from == '"', len = 0;
    if (quoted)
        from++;
    while (*from && len < outsz - 1 &&
           (quoted ? *from != '"' : (*from != ' ' && *from != '\t' && *from != '\n')))
        out[len++] = *from++;
    out[len] = 0;
}

static const char *after_text(const char *from)
{
    while (*from == ' ' || *from == '\t')
        from++;
    if (*from == '"') {
        from++;
        while (*from && *from != '"')
            from++;
        if (*from)
            from++;
    } else
        while (*from && *from != ' ' && *from != '\t')
            from++;
    return from;
}

static int machine_by_name(const char *name)
{
    static const char *const names[ZX_MACHINE_COUNT] = {"16k", "48k", "plus", "128k",
                                                        "plus2", "plus2a", "plus3"};
    for (int idx = 0; idx < ZX_MACHINE_COUNT; idx++)
        if (!strcmp(name, names[idx]))
            return idx;
    return -1;
}

static int run(const char *steps)
{
    FILE *file = fopen(steps, "r");
    char line[512];
    int lineno = 0;
    if (!file) {
        logp("FAIL: %s: %s", steps, strerror(errno));
        return 1;
    }
    while (fgets(line, sizeof line, file)) {
        char *step = line, text[256];
        lineno++;
        while (*step == ' ' || *step == '\t')
            step++;
        if (!*step || *step == ';' || *step == '\n')
            continue;
        step[strcspn(step, "\n")] = 0;
        logp("> %s", step);
        if (!strncmp(step, "model", 5)) {
            arg_text(step + 5, text, sizeof text);
            int machine = machine_by_name(text);
            if (machine < 0) {
                logp("FAIL line %d: no machine %s", lineno, text);
                return 1;
            }
            zxsession_set_int(sess, "machine", machine);
            zxsession_restart(sess);
        } else if (!strncmp(step, "boot", 4)) {
            if (!boot()) {
                logp("FAIL line %d: no boot", lineno);
                print_screen();
                return 1;
            }
            logp("booted");
        } else if (!strncmp(step, "wait", 4)) {
            arg_text(step + 4, text, sizeof text);
            double secs = atof(after_text(step + 4));
            if (!wait_text(text, secs)) {
                logp("FAIL line %d: no \"%s\" after %.0f s", lineno, text, secs);
                print_screen();
                return 1;
            }
        } else if (!strncmp(step, "rowis", 5)) {
            char *rest = step + 5;
            uint8_t bitmap[6144];
            char row[72];
            int rownum = (int)strtol(rest, &rest, 10);
            arg_text(rest, text, sizeof text);
            zxdebug_read(dbg, ZX_SPACE_CPU, 0x4000, bitmap, sizeof bitmap);
            game_row(bitmap, rownum, row);
            if (strcmp(row, text)) {
                logp("FAIL line %d: row %d is \"%s\", not \"%s\"", lineno, rownum, row, text);
                return 1;
            }
        } else if (!strncmp(step, "row", 3)) {
            char *rest = step + 3;
            int rownum = (int)strtol(rest, &rest, 10);
            arg_text(rest, text, sizeof text);
            double secs = atof(after_text(rest));
            if (!wait_row(rownum, text, secs)) {
                logp("FAIL line %d: no \"%s\" on row %d after %.0f s", lineno, text, rownum, secs);
                print_screen();
                return 1;
            }
        } else if (!strncmp(step, "attr", 4)) {
            int arow, acol;
            unsigned want;
            if (sscanf(step + 4, "%d %d %x", &arow, &acol, &want) != 3) {
                logp("FAIL line %d: attr ROW COL HEX", lineno);
                return 1;
            }
            uint8_t have = peek(0x5800 + arow * 32 + acol);
            if ((have & 0x7F) != (want & 0x7F)) {
                logp("FAIL line %d: attribute %d,%d is %02X, not %02X", lineno, arow, acol, have, want);
                print_screen();
                return 1;
            }
            logp("ATTR %d,%d %02X", arow, acol, have);
        } else if (!strncmp(step, "type", 4)) {
            arg_text(step + 4, text, sizeof text);
            if (!type_text(text)) {
                logp("FAIL line %d: can't type \"%s\"", lineno, text);
                return 1;
            }
        } else if (!strncmp(step, "down", 4) || !strncmp(step, "up ", 3)) {
            int targets[3], count, down = step[0] == 'd';
            arg_text(step + (down ? 4 : 2), text, sizeof text);
            count = key_targets(text, targets);
            if (count < 0)
                return 1;
            hold(targets, count, down);
        } else if (!strncmp(step, "key ", 4)) {
            arg_text(step + 3, text, sizeof text);
            double secs = atof(after_text(step + 3));
            press(text, secs > 0 ? secs : 0.15);
        } else if (!strncmp(step, "aywatch", 7)) {
            /* aywatch SECS: log each change of AY channel A (tone, volume) */
            double secs = atof(step + 7), start = now_s();
            int was_hz = -1, was_vol = -1, notes = 0;
            while (now_s() - start < secs) {
                zxdebug_io io;
                zx_host_lock();
                zxdebug_io_get(dbg, &io);
                zx_host_unlock();
                int vol = io.ay[8] & 0x1F, hz = (io.ay[7] & 1) ? 0 : io.ay_tone_hz[0];
                if (hz != was_hz || vol != was_vol) {
                    logp("AY A %d Hz vol %d", hz, vol);
                    if (hz && vol)
                        notes++;
                    was_hz = hz;
                    was_vol = vol;
                }
                sleep_ms(2);
            }
            logp("AYNOTES %d", notes);
        } else if (!strncmp(step, "joywatch", 8)) {
            /* joywatch SECS: log each change of the Kempston port */
            double secs = atof(step + 8), start = now_s();
            int was = -1, changes = 0;
            while (now_s() - start < secs) {
                zxdebug_io io;
                zx_host_lock();
                zxdebug_io_get(dbg, &io);
                zx_host_unlock();
                if (io.kempston != was) {
                    logp("KEMPSTON %02X", io.kempston);
                    was = io.kempston;
                    changes++;
                }
                sleep_ms(2);
            }
            logp("KEMPSTON changes %d", changes);
        } else if (!strncmp(step, "sleep", 5))
            sleep_ms((int)(atof(step + 5) * 1000));
        else if (!strncmp(step, "settle", 6)) {
            arg_text(step + 6, text, sizeof text);
            double secs = atof(after_text(step + 6)), took = settle(secs > 0 ? secs : 30);
            if (took < 0) {
                logp("FAIL line %d: %s never settled", lineno, text);
                return 1;
            }
            logp("SETTLE %s %.2f s", text, took);
        } else if (!strncmp(step, "keytime", 7)) {
            char name[64];
            sscanf(step + 7, "%63s", name);
            arg_text(step + 7 + 1 + strlen(name), text, sizeof text);
            logp("KEYTIME %s %.3f s", name, keytime(text));
        } else if (!strncmp(step, "shot", 4)) {
            arg_text(step + 4, text, sizeof text);
            shot(text);
        } else if (!strncmp(step, "text", 4))
            print_screen();
        else if (!strncmp(step, "peek", 4)) {
            char name[64], hex[256];
            int count = 1, addr, len = 0;
            if (sscanf(step + 4, "%63s %d", name, &count) < 1 ||
                (addr = !strncmp(name, "0x", 2) ? (int)strtol(name, NULL, 16) : sym_addr(name)) < 0) {
                logp("FAIL line %d: no symbol", lineno);
                return 1;
            }
            for (int idx = 0; idx < count && idx < 64; idx++)
                len += snprintf(hex + len, sizeof hex - (size_t)len, "%02X ", peek(addr + idx));
            logp("PEEK %s: %s", name, hex);
        } else if (!strncmp(step, "pokeb", 5)) {
            /* pokeb SYM|0xADDR HEX...: bytes, not text */
            char name[64];
            char *rest = step + 5;
            int addr, count = 0;
            while (*rest == ' ')
                rest++;
            if (sscanf(rest, "%63s", name) != 1 ||
                (addr = !strncmp(name, "0x", 2) ? (int)strtol(name, NULL, 16) : sym_addr(name)) < 0) {
                logp("FAIL line %d: no symbol", lineno);
                return 1;
            }
            rest += strlen(name);
            zx_host_lock();
            for (;;) {
                char *end;
                long value = strtol(rest, &end, 16);
                if (end == rest)
                    break;
                zxdebug_write(dbg, ZX_SPACE_CPU, (uint32_t)(addr + count++), (uint8_t)value);
                rest = end;
            }
            zx_host_unlock();
            logp("POKEB %s: %d bytes", name, count);
        } else if (!strncmp(step, "poke", 4)) {
            char name[64];
            const char *rest = step + 4;
            int addr;
            while (*rest == ' ')
                rest++;
            if (sscanf(rest, "%63s", name) != 1 || (addr = sym_addr(name)) < 0) {
                logp("FAIL line %d: no symbol", lineno);
                return 1;
            }
            arg_text(rest + strlen(name), text, sizeof text);
            zx_host_lock();
            for (int idx = 0; idx <= (int)strlen(text); idx++)
                zxdebug_write(dbg, ZX_SPACE_CPU, (uint32_t)(addr + idx), (uint8_t)text[idx]);
            zx_host_unlock();
        } else if (!strncmp(step, "gone", 4)) {
            /* the program's first bytes no longer there: something else runs */
            double secs = atof(step + 4), end = now_s() + (secs > 0 ? secs : 60);
            uint8_t have[32];
            int gone = 0;
            while (!gone && now_s() < end) {
                zxdebug_read(dbg, ZX_SPACE_CPU, (uint32_t)image_at, have, sizeof have);
                gone = memcmp(have, image_head, sizeof have) != 0;
                sleep_ms(100);
            }
            if (!gone) {
                logp("FAIL line %d: the program is still in", lineno);
                print_screen();
                return 1;
            }
            logp("GONE");
        } else if (!strncmp(step, "pass", 4))
            break;
        else {
            logp("FAIL line %d: what is \"%s\"?", lineno, step);
            return 1;
        }
    }
    fclose(file);
    return 0;
}

/* ---- the Google grant ------------------------------------------------------------------- */

/* The session copies its FujiNet tree (fnconfig.ini, data/, SD/) from beside
 * libfujinet only when it has none, so lay it down here first, with GRANT's
 * [GoogleDrive] section -- the Google grant the GCAL adapter uses -- in place
 * of the stock one. With only NULL (FNINI, an ini fragment) every section the
 * file has replaces the stock one, e.g. [WiFi] for an SSID the rig lacks. */
static int section_wanted(const char *line, const char *only)
{
    return only ? !strncmp(line, only, strlen(only)) : 1;
}

static int lend_ini(const char *lib, const char *dat, const char *grant, const char *only)
{
    char libdir[1024], cmd[4096], path[1100], line[2048];
    snprintf(libdir, sizeof libdir, "%s", lib);
    char *slash = strrchr(libdir, '/');
    if (slash)
        *slash = 0;
    snprintf(path, sizeof path, "%s/fujinet/fnconfig.ini", dat);
    if (access(path, F_OK) != 0) {
        snprintf(cmd, sizeof cmd, "mkdir -p '%s/fujinet' && cp -r '%s/fnconfig.ini' '%s/data' '%s/SD' '%s/fujinet/'",
                 dat, libdir, libdir, libdir, dat);
        if (system(cmd) != 0)
            return -1;
    }

    snprintf(path, sizeof path, "%s/fujinet/fnconfig.ini", dat);
    FILE *stock = fopen(path, "r"), *lent = fopen(grant, "r");
    static char merged[65536];
    int len = 0, keep = 1, found = 0;
    if (!stock || !lent) {
        if (stock)
            fclose(stock);
        if (lent)
            fclose(lent);
        return -1;
    }
    /* the lent file's section headers, to drop the stock copies of them */
    static char heads[4096];
    int hlen = 0;
    while (fgets(line, sizeof line, lent))
        if (line[0] == '[' && section_wanted(line, only))
            hlen += snprintf(heads + hlen, sizeof heads - (size_t)hlen, "%.*s\n",
                             (int)strcspn(line, "]") + 1, line);
    rewind(lent);
    while (fgets(line, sizeof line, stock)) {
        if (line[0] == '[') {
            char head[256];
            snprintf(head, sizeof head, "%.*s\n", (int)strcspn(line, "]") + 1, line);
            keep = strstr(heads, head) == NULL;
        }
        if (keep)
            len += snprintf(merged + len, sizeof merged - (size_t)len, "%s", line);
    }
    keep = 0;
    while (fgets(line, sizeof line, lent)) {
        if (line[0] == '[')
            keep = section_wanted(line, only);
        if (keep) {
            found = 1;
            len += snprintf(merged + len, sizeof merged - (size_t)len, "%s", line);
        }
    }
    fclose(stock);
    fclose(lent);
    if (!found)
        return -1;
    stock = fopen(path, "w");
    if (!stock)
        return -1;
    fputs(merged, stock);
    fclose(stock);
    logp("%s from %s", only ? only : "sections", grant);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 6) {
        fprintf(stderr, "usage: zxprobe OUTDIR MAP TAP LIBFUJINET STEPS\n");
        return 2;
    }
    outdir = argv[1];
    load_map(argv[2]);
    const char *tap = argv[3], *lib = argv[4], *steps = argv[5];
    if (!read_tap(tap)) {
        fprintf(stderr, "zxprobe: %s: no program block\n", tap);
        return 2;
    }
    char cfg[1024], dat[1024], path[1024];
    mkdir(outdir, 0755);
    snprintf(cfg, sizeof cfg, "%s/config", outdir);
    snprintf(dat, sizeof dat, "%s/data", outdir);
    {   /* a fresh session each run: CONFIG lists the SD's files by place */
        char cmd[2200];
        snprintf(cmd, sizeof cmd, "rm -rf '%s' '%s'", cfg, dat);
        if (system(cmd) != 0)
            return 2;
    }
    mkdir(cfg, 0755);
    mkdir(dat, 0755);
    snprintf(path, sizeof path, "%s/probe.txt", outdir);
    logf_ = fopen(path, "w");
    if (!logf_)
        return 2;
    {
        const char *rom = getenv("ROM48");
        char romdef[1024];
        snprintf(romdef, sizeof romdef, "%s/Workspace/fujinet-go-spectrum-desktop/third_party/fuse/roms/48.rom",
                 getenv("HOME") ? getenv("HOME") : ".");
        load_font(rom && *rom ? rom : romdef);
        if (!have_font) {
            logp("FAIL: no 48 BASIC ROM at %s", rom && *rom ? rom : romdef);
            return 1;
        }
    }
    if (getenv("FNINI") && *getenv("FNINI") && lend_ini(lib, dat, getenv("FNINI"), NULL) != 0) {
        logp("FAIL: FNINI %s: no sections, or no FujiNet tree beside %s", getenv("FNINI"), lib);
        return 1;
    }
    if (getenv("GRANT") && *getenv("GRANT") && lend_ini(lib, dat, getenv("GRANT"), "[GoogleDrive]") != 0) {
        logp("FAIL: GRANT %s: no [GoogleDrive] section, or no FujiNet tree beside %s", getenv("GRANT"), lib);
        return 1;
    }

    zxsession_paths paths = {cfg, dat, lib, NULL};
    sess = zxsession_new(&paths);
    if (!sess)
        return 1;
    /* In the store too, not just this start's options: zxsession_restart (MODEL,
     * the model step) takes its options from the store again, whose default
     * opens the host's gamepads -- whose sticks then drove the program. */
    zxsession_set_int(sess, "enable_audio", 0);
    zxsession_set_int(sess, "enable_gamepad", 0);
    zxsession_start_opts opts;
    zxsession_default_opts(sess, &opts);
    opts.enable_audio = 0;
    opts.enable_gamepad = 0;
    start_time = now_s();
    if (zxsession_start(sess, &opts) != 0) {
        logp("FAIL: %s", zxsession_last_error(sess));
        return 1;
    }
    dbg = zxsession_debugger(sess);
    {
        char dest[1024];
        if (zxsession_import_to_sd(sess, tap, dest, sizeof dest) != 0) {
            logp("FAIL: %s: %s", tap, zxsession_last_error(sess));
            return 1;
        }
        logp("imported %s", dest);
    }
    {   /* MODEL: the machine for the whole run (a power cycle before the steps) */
        const char *model = getenv("MODEL");
        if (model && *model) {
            int machine = machine_by_name(model);
            if (machine < 0) {
                logp("FAIL: no machine %s", model);
                return 1;
            }
            zxsession_set_int(sess, "machine", machine);
            zxsession_restart(sess);
            logp("model %s", model);
        }
    }
    int status = run(steps);
    logp(status ? "FAIL" : "PASS");
    fclose(logf_);
    _exit(status);                      /* (the session's threads: no teardown wait) */
}
