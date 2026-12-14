// SPDX-License-Identifier: Apache-2.0
#include "input.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <time.h>

#ifdef SHAKTI_HAVE_SYNTH
#include "synth.h"
#endif

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <unistd.h>
#include <fcntl.h>
#include <sys/select.h>
#include <termios.h>
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN 1
#endif
#include <windows.h>
#endif

enum {
    EV_KEY_DOWN = 1,
    EV_KEY_UP = 2,
    EV_CHAR = 3,
};

typedef struct {
    int kind;
    int code;
    int modifiers;
    char utf8[8];
} InputEvent;

#define INPUT_QCAP 512

typedef struct {
    InputEvent q[INPUT_QCAP];
    int qh, qt;
    int raw;
    int wait_first;
    int own_gui;
    int hz;
    double x, y, wheel;
    int qwerty[65536];
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    struct termios orig;
    int has_orig;
#endif
    int active_streams;
    int mouse_buttons;
    int stop_latch;
    unsigned char key_down[65536];
    unsigned char vt_pending[256];
    int vt_pn;
} InputHub;

static InputHub g_in;

static int q_empty(void) { return g_in.qh == g_in.qt; }

static int q_full(void) { return ((g_in.qt + 1) % INPUT_QCAP) == g_in.qh; }

static void q_push(const InputEvent *ev) {
    if (q_full()) g_in.qh = (g_in.qh + 1) % INPUT_QCAP;
    g_in.q[g_in.qt] = *ev;
    g_in.qt = (g_in.qt + 1) % INPUT_QCAP;
}

static int q_pop(InputEvent *ev) {
    if (q_empty()) return 0;
    *ev = g_in.q[g_in.qh];
    g_in.qh = (g_in.qh + 1) % INPUT_QCAP;
    return 1;
}

static int is_tty(void) {
#if defined(_WIN32)
    return _isatty(_fileno(stdin));
#else
    return isatty(STDIN_FILENO);
#endif
}

static void qwerty_build(void) {
    static const char *rows[] = {
        "1234567890",
        "qwertyuiop",
        "asdfghjkl",
        "zxcvbnm",
        NULL
    };
    int i;
    for (i = 0; i < 65536; i++) g_in.qwerty[i] = -1;
    for (i = 0; rows[i]; i++) {
        const char *r = rows[i];
        int j = 0;
        for (; r[j]; j++) {
            int c = (unsigned char)r[j];
            g_in.qwerty[c] = i * 20 + j;
            g_in.qwerty[toupper(c)] = i * 20 + j;
        }
    }
    g_in.qwerty[0xff51] = 100;
    g_in.qwerty[0xff53] = 101;
    g_in.qwerty[0xff52] = 102;
    g_in.qwerty[0xff54] = 103;
}

void input_hub_init(void) {
    static int done;
    if (done) return;
    done = 1;
    atexit(input_hub_shutdown);
    memset(&g_in, 0, sizeof g_in);
    g_in.hz = 60;
    qwerty_build();
}

void input_hub_keys_clear(void) {
    memset(g_in.key_down, 0, sizeof g_in.key_down);
}

int input_hub_key_down(int code) {
    if (code < 0 || code >= 65536) return 0;
    return g_in.key_down[code] ? 1 : 0;
}

void input_hub_key_set(int code, int down) {
    if (code >= 0 && code < 65536)
        g_in.key_down[code] = down ? 1 : 0;
}

void input_hub_shutdown(void) {
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    if (g_in.raw && g_in.has_orig) {
        tcsetattr(STDIN_FILENO, TCSANOW, &g_in.orig);
        g_in.raw = 0;
    }
#endif
}

V *input_event_dict(int code, int modifiers, const char *utf8, const char *kind) {
    V *keys = v_list(4);
    V *vals = v_list(4);
    keys->L[0] = v_str("code");
    vals->L[0] = v_int(code);
    keys->L[1] = v_str("modifiers");
    vals->L[1] = v_int(modifiers);
    keys->L[2] = v_str("utf8");
    vals->L[2] = v_str(utf8 ? utf8 : "");
    keys->L[3] = v_str("kind");
    vals->L[3] = v_str(kind ? kind : "down");
    return v_dict_own(keys, vals);
}

static V *event_to_v(const InputEvent *ev) {
    if (ev->kind == EV_CHAR)
        return v_str(ev->utf8);
    const char *kind = ev->kind == EV_KEY_UP ? "up" : "down";
    return input_event_dict(ev->code, ev->modifiers, ev->utf8, kind);
}

static void input_note_stop_key(int code, int down, const char *utf8) {
    if (!down) return;
    if (utf8 && (utf8[0] == '\r' || utf8[0] == '\n')) {
        g_in.stop_latch = 1;
        return;
    }
    if (code == '\r' || code == '\n' || code == 13 || code == 10 || code == 0xff0d || code == 0xff8d)
        g_in.stop_latch = 1;
}

void input_hub_inject_key(int code, int modifiers, const char *utf8, int down) {
    input_note_stop_key(code, down, utf8);
    InputEvent ev;
    memset(&ev, 0, sizeof ev);
    ev.kind = down ? EV_KEY_DOWN : EV_KEY_UP;
    ev.code = code;
    ev.modifiers = modifiers;
    if (utf8 && utf8[0]) {
        strncpy(ev.utf8, utf8, sizeof ev.utf8 - 1);
    } else if (code >= 32 && code < 127) {
        ev.utf8[0] = (char)code;
    }
    q_push(&ev);
    if (!g_in.own_gui && code >= 0 && code < 65536) {
        if (down)
            g_in.key_down[code] = 1;
        else
            g_in.key_down[code] = 0;
    }
    if (down && ev.utf8[0] && !g_in.own_gui) {
        InputEvent up = ev;
        up.kind = EV_KEY_UP;
        q_push(&up);
    }
}

void input_hub_inject_mouse(int x, int y, int buttons) {
    int left = buttons & 1;
    if (left && !(g_in.mouse_buttons & 1))
        g_in.stop_latch = 1;
    g_in.mouse_buttons = left;
    g_in.x = (double)x;
    g_in.y = (double)y;
}

void input_hub_inject_wheel(int delta) {
    g_in.wheel += (double)delta;
}

int input_own_gui(void) { return g_in.own_gui; }
void input_set_own_gui(int on) { g_in.own_gui = on ? 1 : 0; }

double input_get_x(void) { return g_in.x; }
double input_get_y(void) { return g_in.y; }
double input_get_wheel(void) { return g_in.wheel; }
void input_set_x(double x) { g_in.x = x; }
void input_set_y(double y) { g_in.y = y; }
void input_set_wheel(double w) { g_in.wheel = w; }

int input_get_hz(void) { return g_in.hz; }
void input_set_hz(int hz) { if (hz > 0) g_in.hz = hz; }

V *input_get_qwerty(void) {
    V *keys = v_list(128);
    V *vals = v_list(128);
    int n = 0;
    int i;
    for (i = 0; i < 65536 && n < 128; i++) {
        if (g_in.qwerty[i] < 0) continue;
        char kbuf[16];
        snprintf(kbuf, sizeof kbuf, "%d", i);
        keys->L[n] = v_str(kbuf);
        vals->L[n] = v_int(g_in.qwerty[i]);
        n++;
    }
    keys->n = vals->n = n;
    return v_dict_own(keys, vals);
}

void input_qwerty_reload(void) { qwerty_build(); }

#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
static void raw_on(void) {
    if (!is_tty() || g_in.raw) return;
    tcgetattr(STDIN_FILENO, &g_in.orig);
    g_in.has_orig = 1;
    struct termios r = g_in.orig;
    r.c_iflag &= ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    r.c_oflag |= OPOST;
    r.c_cflag |= CS8;
    r.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
    r.c_cc[VMIN] = 0;
    r.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &r);
    g_in.raw = 1;
}

static void raw_off(void) {
    if (!g_in.raw || !g_in.has_orig) return;
    tcsetattr(STDIN_FILENO, TCSANOW, &g_in.orig);
    g_in.raw = 0;
}

static void raw_wait_first(void) {
    if (!is_tty()) return;
    if (!g_in.raw) raw_on();
    struct termios r = g_in.orig;
    r.c_iflag &= ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    r.c_oflag |= OPOST;
    r.c_cflag |= CS8;
    r.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
    r.c_cc[VMIN] = 1;
    r.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &r);
    g_in.wait_first = 1;
}

static void raw_after_first(void) {
    if (!g_in.wait_first) return;
    g_in.wait_first = 0;
    raw_on();
}
#endif

static double now_ms(void) {
#if defined(_WIN32)
    return (double)GetTickCount64();
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
#endif
}

static void pump_synth(void) {
#ifdef SHAKTI_HAVE_SYNTH
    if (synth_alive()) {
        char err[64];
        err[0] = 0;
        synth_tick(err, sizeof err);
    }
#endif
}

static int read_byte_timed(int timeout_ms, unsigned char *out) {
#if defined(_WIN32)
    HANDLE hin = GetStdHandle(STD_INPUT_HANDLE);
    DWORD avail = 0;
    if (timeout_ms <= 0) {
        if (!PeekConsoleInputA(hin, NULL, 0, &avail) && GetNumberOfConsoleInputEvents(hin, &avail) && avail) {
            INPUT_RECORD rec;
            DWORD nread = 0;
            while (ReadConsoleInputA(hin, &rec, 1, &nread) && nread) {
                if (rec.EventType == KEY_EVENT && rec.Event.KeyEvent.bKeyDown) {
                    char c = (char)rec.Event.KeyEvent.uChar.AsciiChar;
                    if (c) {
                        *out = (unsigned char)c;
                        return 1;
                    }
                }
            }
        }
        return 0;
    }
    double deadline = now_ms() + (double)timeout_ms;
    for (;;) {
        pump_synth();
        if (GetNumberOfConsoleInputEvents(hin, &avail) && avail) {
            INPUT_RECORD rec;
            DWORD nread = 0;
            if (ReadConsoleInputA(hin, &rec, 1, &nread) && nread &&
                rec.EventType == KEY_EVENT && rec.Event.KeyEvent.bKeyDown) {
                char c = (char)rec.Event.KeyEvent.uChar.AsciiChar;
                if (c) {
                    *out = (unsigned char)c;
                    return 1;
                }
            }
        }
        if (now_ms() >= deadline) return 0;
        Sleep(1);
    }
#else
    fd_set fds;
    struct timeval tv = {0, 0};
    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);
    if (timeout_ms > 0) {
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;
    }
    pump_synth();
    int sel;
    do {
        sel = select(STDIN_FILENO + 1, &fds, NULL, NULL, timeout_ms < 0 ? NULL : &tv);
    } while (sel < 0 && errno == EINTR);
    if (sel > 0 && FD_ISSET(STDIN_FILENO, &fds)) {
        ssize_t n;
        do {
            n = read(STDIN_FILENO, out, 1);
        } while (n < 0 && errno == EINTR);
        if (n > 0) return 1;
        return -1; /* EOF or a read error: waiting again would spin */
    }
    return 0;
#endif
}

static void emit_key(int code, const char *utf8, int down) {
    InputEvent ev;
    memset(&ev, 0, sizeof ev);
    ev.kind = down ? EV_KEY_DOWN : EV_KEY_UP;
    ev.code = code;
    if (utf8 && utf8[0]) strncpy(ev.utf8, utf8, sizeof ev.utf8 - 1);
    else     if (code >= 32 && code < 127) ev.utf8[0] = (char)code;
    if (!g_in.own_gui && code >= 0 && code < 65536) {
        if (down)
            g_in.key_down[code] = 1;
        else
            g_in.key_down[code] = 0;
    }
    q_push(&ev);
}

static int vt_nav_code(unsigned char final) {
    switch (final) {
    case 'A': return 0xff52;
    case 'B': return 0xff54;
    case 'C': return 0xff53;
    case 'D': return 0xff51;
    case 'H': return 0xff50;
    case 'F': return 0xff57;
    default: return 0;
    }
}

/* the size of the buffer each caller of decode_vt_byte keeps a partly read escape sequence in */
enum { PENDING_MAX = 256 };

static int decode_vt_byte(unsigned char c, unsigned char *pending, int *pn) {
    if (*pn == 0 && c == 27) {
        pending[0] = c;
        *pn = 1;
        return 2; /* consumed; sequence still open */
    }
    if (*pn > 0) {
        if (*pn == 1 && pending[0] == 27) {
            if (c == '[' || c == 'O') {
                pending[1] = c;
                *pn = 2;
                return 2;
            }
            *pn = 0;
            return decode_vt_byte(c, pending, pn);
        }
        if (pending[0] == 27 && pending[1] == 'O') {
            int code = vt_nav_code(c);
            *pn = 0;
            if (!code) return decode_vt_byte(c, pending, pn);
            emit_key(code, "", 1);
            emit_key(code, "", 0);
            return 1;
        }
        if (pending[0] == 27 && pending[1] == '[') {
            if (c >= 0x40 && c <= 0x7e) {
                int code = vt_nav_code(c);
                if (!code && c == '~' && *pn >= 3 && pending[2] == '3') code = 0xffff;
                *pn = 0;
                if (code) {
                    emit_key(code, "", 1);
                    emit_key(code, "", 0);
                }
                return 1;
            }
            if (c >= 0x20 && c <= 0x3f && *pn < PENDING_MAX - 1) {
                pending[(*pn)++] = c;
                return 2;
            }
            /* The sequence did not fit. Keep the bytes already read, then handle this one. */
            {
                unsigned char saved[PENDING_MAX];
                int nsave = *pn;
                if (nsave > PENDING_MAX) nsave = PENDING_MAX;
                if (nsave > 0) memcpy(saved, pending, (size_t)nsave);
                *pn = 0;
                for (int i = 0; i < nsave; i++) {
                    InputEvent ev;
                    memset(&ev, 0, sizeof ev);
                    ev.kind = EV_CHAR;
                    ev.code = saved[i];
                    if (saved[i] >= 32 && saved[i] < 127) ev.utf8[0] = (char)saved[i];
                    q_push(&ev);
                }
            }
            return decode_vt_byte(c, pending, pn);
        }
        *pn = 0;
        return decode_vt_byte(c, pending, pn);
    }
    if (c == '\r' || c == '\n') {
        char u[2] = {(char)c, 0};
        input_note_stop_key(c == '\r' ? 0xff0d : c, 1, u);
        if (g_in.active_streams > 0) {
            InputEvent ev;
            memset(&ev, 0, sizeof ev);
            ev.kind = EV_CHAR;
            ev.code = c;
            strncpy(ev.utf8, u, sizeof ev.utf8 - 1);
            q_push(&ev);
            emit_key(c == '\r' ? 0xff0d : c, u, 1);
            emit_key(c == '\r' ? 0xff0d : c, u, 0);
            return 1;
        }
        return 0;
    }
    if (c >= 32 && c < 127) {
        if (g_in.active_streams > 0) {
            char u[2] = {(char)c, 0};
            InputEvent ev;
            memset(&ev, 0, sizeof ev);
            ev.kind = EV_CHAR;
            ev.code = c;
            strncpy(ev.utf8, u, sizeof ev.utf8 - 1);
            q_push(&ev);
            emit_key((int)c, u, 1);
            emit_key((int)c, u, 0);
            return 1;
        }
        return 0;
    }
    return 0;
}

/* 0 when the wait ended, -1 when stdin is at end of input. */
static int tty_drain(int timeout_ms) {
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    if (!g_in.raw && is_tty()) raw_on();
#endif
    unsigned char *pending = g_in.vt_pending;
    int *pn = &g_in.vt_pn;
    double deadline = timeout_ms <= 0 ? now_ms() : now_ms() + (double)timeout_ms;
    int forever = timeout_ms < 0, got = 0;
    for (;;) {
        unsigned char c;
        /* a wait without limit ends once this call has queued an event: the rest of what has
         * arrived (the rest of a paste) is read without waiting, and an escape sequence already
         * begun is given up to 50 ms for its next byte, as a terminal's escape delay does */
        if (forever) timeout_ms = got ? 0 : -1;
        int wait = timeout_ms < 0 ? -1 : (int)(deadline - now_ms());
        if (timeout_ms == 0) wait = forever && *pn ? 500 : 0;
        if (wait < 0 && timeout_ms >= 0 && timeout_ms != 0 && now_ms() >= deadline) break;
        int rd = read_byte_timed(wait, &c);
        if (rd < 0) return -1;
        if (!rd) {
            if (timeout_ms == 0) break;
            if (timeout_ms > 0 && now_ms() >= deadline) break;
            if (timeout_ms < 0) continue;
            break;
        }
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
        raw_after_first();
#endif
        int qt = g_in.qt;
        if (!decode_vt_byte(c, pending, pn)) {
            if (c == '\r' || c == '\n') {
                char u[2] = {(char)c, 0};
                input_note_stop_key(c == '\r' ? 0xff0d : c, 1, u);
            } else if (c >= 32) {
                char u[2] = {(char)c, 0};
                InputEvent ev;
                memset(&ev, 0, sizeof ev);
                ev.kind = EV_CHAR;
                ev.code = c;
                strncpy(ev.utf8, u, sizeof ev.utf8 - 1);
                q_push(&ev);
                emit_key((int)c, u, 1);
                emit_key((int)c, u, 0);
            }
        }
        if (g_in.qt != qt) got = 1;
    }
    return 0;
}

/* A timed-out escape that never finished is the raw bytes, not a lost sequence. */
static void flush_vt_pending(void) {
    int n = g_in.vt_pn;
    unsigned char saved[PENDING_MAX];
    int i;
    if (n <= 0) return;
    if (n > PENDING_MAX) n = PENDING_MAX;
    memcpy(saved, g_in.vt_pending, (size_t)n);
    g_in.vt_pn = 0;
    for (i = 0; i < n; i++) {
        unsigned char c = saved[i];
        InputEvent ev;
        memset(&ev, 0, sizeof ev);
        ev.kind = EV_CHAR;
        ev.code = c;
        if (c >= 32 && c < 127) ev.utf8[0] = (char)c;
        q_push(&ev);
    }
}

void input_hub_pump(int timeout_ms) {
    input_hub_init();
    tty_drain(timeout_ms);
}

int input_hub_take_stop(void) {
    input_hub_init();
    if (!g_in.stop_latch) return 0;
    g_in.stop_latch = 0;
    return 1;
}

V *input_poll_ms(int ms) {
    input_hub_init();
    if (ms > 0) {
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
        if (is_tty()) raw_on();
#endif
        double end = now_ms() + (double)ms;
        while (now_ms() < end) {
            tty_drain(0);
            pump_synth();
        }
    } else {
        tty_drain(ms);
    }
    flush_vt_pending();
    V *out = v_list(0);
    InputEvent ev;
    while (q_pop(&ev)) {
        v_list_append(out, event_to_v(&ev));
    }
    return out;
}

V *input_wait_ms(int64_t ms) {
    input_hub_init();
    if (ms > INT_MAX) ms = INPUT_WAIT_FOREVER; /* a timeout no int holds waits as a negative one does */
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    if (is_tty() && (ms < 0 || ms == INPUT_WAIT_FOREVER)) raw_wait_first();
    else if (is_tty()) raw_on();
#endif
    if (ms < 0 || ms == INPUT_WAIT_FOREVER) {
        for (;;) {
            if (tty_drain(-1) < 0) break;
            if (!q_empty()) break;
        }
    } else if (ms == 0) {
        tty_drain(0);
    } else {
        tty_drain((int)ms);
    }
    return input_poll_ms(0);
}

V *v_input_stream(int mode, const char *prompt) {
    input_hub_init();
    V *v = (V *)calloc(1, sizeof(V));
    if (!v) return v_err("input: oom");
    v->t = T_INPUT;
    v->rc = 1;
    v->j = mode;
    if (prompt && prompt[0]) v->s = strdup(prompt);
    g_in.active_streams++;
    if (mode == INPUT_STREAM_RAW || mode == INPUT_STREAM_KEY)
        input_set_own_gui(1);
    return v;
}

V *input_readline(const char *prompt) {
    input_hub_init();
    if (!is_tty()) {
        if (prompt && prompt[0]) {
            printf("%s", prompt);
            fflush(stdout);
        }
        char buf[4096];
        if (!fgets(buf, sizeof buf, stdin)) return v_str("");
        size_t l = strlen(buf);
        if (l > 0 && buf[l - 1] == '\n') buf[l - 1] = 0;
        return v_str(buf);
    }
    char *rl = input_hub_readline_repl(prompt ? prompt : "");
    return rl ? v_str(rl) : v_str("");
}

static int stream_wait_event(InputEvent *ev) {
    for (;;) {
        if (q_pop(ev)) return 1;
        tty_drain(g_in.hz > 0 ? (1000 / g_in.hz) : 16);
        pump_synth();
    }
}

V *input_stream_next(V *stream) {
    if (stream && stream->t == T_SUBPROCESS) return subprocess_next(stream, 0.0);
    if (!stream || stream->t != T_INPUT) return v_err("input_stream_next: bad stream");
    input_hub_init();
    if (stream->j == INPUT_STREAM_LINE) {
        return input_readline(stream->s ? stream->s : "");
    }
    if (stream->j != INPUT_STREAM_RAW && stream->j != INPUT_STREAM_KEY) return v_nil();
    /* a terminal key queues a character event, a key down and a key up (input(ms) gives all
       three), a window key its key down and up: input(1) gives each key down's text, input(2)
       each key down and up */
    InputEvent ev;
    for (;;) {
        if (!stream_wait_event(&ev)) return v_nil();
        if (stream->j == INPUT_STREAM_RAW && ev.kind == EV_KEY_DOWN) return v_str(ev.utf8);
        if (stream->j == INPUT_STREAM_KEY && ev.kind != EV_CHAR) {
            const char *kind = ev.kind == EV_KEY_UP ? "up" : "down";
            return input_event_dict(ev.code, ev.modifiers, ev.utf8, kind);
        }
    }
}

/* drop the key down and key up queued right behind a typed byte's character event (decode_vt_byte
   and tty_drain queue the three together; Enter's key code differs from its character's, its text
   does not), so a stream, input(ms) or wait does not see a key the line editor has read */
static void q_drop_keys_of(const InputEvent *ch) {
    for (int kind = EV_KEY_DOWN; kind <= EV_KEY_UP; kind++) {
        if (q_empty()) return;
        const InputEvent *n = &g_in.q[g_in.qh];
        if (n->kind != kind || strcmp(n->utf8, ch->utf8) != 0) return;
        g_in.qh = (g_in.qh + 1) % INPUT_QCAP;
    }
}

int input_hub_read_char(char *out) {
    input_hub_init();
    InputEvent ev;
    /* a typed byte queues a character event and its key down and up (for input(2)): the line
       editor takes the character event only, so each character is typed once */
    while (q_pop(&ev)) {
        if (ev.kind == EV_CHAR && ev.utf8[0]) {
            *out = ev.utf8[0];
            q_drop_keys_of(&ev);
            return 1;
        }
    }
    unsigned char c;
    if (!read_byte_timed(-1, &c)) return 0;
    unsigned char pending[PENDING_MAX];
    int pn = 0;
    decode_vt_byte(c, pending, &pn);
    /* keys a window sent while we waited are ahead of this byte's events: pass over them too */
    while (q_pop(&ev)) {
        if (ev.kind == EV_CHAR && ev.utf8[0]) {
            *out = ev.utf8[0];
            q_drop_keys_of(&ev);
            return 1;
        }
    }
    *out = (char)c;
    return 1;
}

/* columns taken by n bytes of UTF-8 text: one per character, so continuation bytes (10xxxxxx)
   take none (both line editors place the cursor with it) */
int input_utf8_cols(const char *s, int n) {
    int cols = 0;
    for (int i = 0; i < n; i++)
        if (((unsigned char)s[i] & 0xc0) != 0x80) cols++;
    return cols;
}

char *input_hub_readline_repl(const char *prompt) {
    static char buf[65536];
    int len = 0, pos = 0;
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
    raw_on();
#endif
    if (prompt && prompt[0]) {
        printf("\r%s", prompt);
        fflush(stdout);
    }
    for (;;) {
        char c;
        if (!input_hub_read_char(&c)) {
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
            raw_off();
#endif
            return NULL;
        }
        if (c == '\r' || c == '\n') {
            buf[len] = 0;
            printf("\r\n");
            fflush(stdout);
#if !defined(_WIN32) && !defined(__EMSCRIPTEN__)
            raw_off();
#endif
            return buf;
        }
        if (c == 27) {
            char s0 = 0, s1 = 0;
            if (!input_hub_read_char(&s0) || !input_hub_read_char(&s1)) continue;
            if (s0 == '[') {
                if (s1 == 'D' && pos > 0) {
                    pos--;
                    while (pos > 0 && ((unsigned char)buf[pos] & 0xc0) == 0x80) pos--;
                } else if (s1 == 'C' && pos < len) {
                    pos++;
                    while (pos < len && ((unsigned char)buf[pos] & 0xc0) == 0x80) pos++;
                }                 else if (s1 == 'H') pos = 0;
                else if (s1 == 'F') pos = len;
                else if (s1 == '3') {
                    char s2 = 0;
                    if (!input_hub_read_char(&s2) || s2 != '~' || pos >= len) continue;
                    int p = pos + 1;
                    while (p < len && ((unsigned char)buf[p] & 0xc0) == 0x80) p++;
                    memmove(buf + pos, buf + p, (size_t)(len - p));
                    len -= p - pos;
                } else continue;
            } else continue;
        } else
        if (c == 127 || c == 8) {
            if (pos > 0) {
                /* the whole character: back over its continuation bytes to its first byte */
                int p = pos - 1;
                while (p > 0 && ((unsigned char)buf[p] & 0xc0) == 0x80) p--;
                memmove(buf + p, buf + pos, (size_t)(len - pos));
                len -= pos - p;
                pos = p;
            }
        } else if ((unsigned char)c >= 32 && len + 1 < (int)sizeof buf) {
            memmove(buf + pos + 1, buf + pos, (size_t)(len - pos));
            buf[pos] = c;
            pos++;
            len++;
        } else {
            continue;
        }
        buf[len] = 0;
        printf("\r\033[K%s%s", prompt ? prompt : "", buf);
        int col = (prompt ? input_utf8_cols(prompt, (int)strlen(prompt)) : 0) + input_utf8_cols(buf, pos);
        if (col > 0)
            printf("\r\033[%dC", col);
        else
            printf("\r");
        fflush(stdout);
    }
}
