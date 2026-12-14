/* phonesend.h: "Send save to phone" (Settings). Sends the save to the Android companion app over Wi-Fi.
   Shared by the HGSS, DPPt and BW apps: keep the three copies identical.

   Protocol version 1 (the phone side is android/savecore Protocol.kt), TCP port PH_PORT, big-endian:
     3DS -> phone  "3DSV", version 1, app (1 HGSS, 2 DPPt, 3 BW), flags (bit 0: rebuilt image), 0,
                   pairing code u32, save size u32, CRC-32 u32, name length u8, name (ASCII)
     phone -> 3DS  status u8 (0 = send it), message length u8, message (ASCII)
     3DS -> phone  the save
     phone -> 3DS  status u8 (0 = received and read), message length u8, message
   Everything is non-blocking: phStep() is called once per frame, so the screen keeps drawing and B cancels.
   Built on the PC with -DPH_HOST for the tests (plain POSIX sockets, no libctru). */
#ifndef PHONESEND_H
#define PHONESEND_H
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
/* every function may go unused in one of the apps: no -Wunused-function warnings */
#define PH_FN static __attribute__((unused))
#ifdef PH_HOST
#include <time.h>
PH_FN unsigned long long phNowMs(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (unsigned long long)t.tv_sec * 1000ull + (unsigned long long)(t.tv_nsec / 1000000); }
#else
#include <malloc.h>
PH_FN unsigned long long phNowMs(void) { return (unsigned long long)osGetTime(); }
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

#define PH_PORT       47474
#ifndef PH_CONNECT_MS
#define PH_CONNECT_MS 6000      /* no answer to the connection */
#endif
#ifndef PH_REPLY_MS
#define PH_REPLY_MS   15000     /* the phone reads the save before its last reply */
#endif
#define PH_IDLE_MS    10000     /* nothing moved while sending */
#define PH_SAVE_SIZE  0x80000
enum { PH_OFF, PH_CONNECT, PH_HEADER, PH_WAIT_GO, PH_DATA, PH_WAIT_DONE, PH_OK, PH_FAIL };

typedef struct {
    int state, sock;
    const unsigned char *data;
    unsigned long size, sent;
    unsigned char hdr[96];
    int hdrLen, hdrSent;
    unsigned char rep[84];
    int repLen;
    unsigned long long t;       /* deadline of the current step */
    struct sockaddr_in sa;      /* the phone */
    char msg[96];               /* what to show: progress, the phone's answer or the error */
} PhSend;

/* CRC-32 (zlib / java.util.zip.CRC32) */
PH_FN unsigned long phCrc32(const unsigned char *d, unsigned long n) {
    static unsigned long tab[256];
    static int ready = 0;
    if (!ready) {
        for (unsigned long i = 0; i != 256; i++) {
            unsigned long c = i;
            for (int k = 0; k != 8; k++) c = (c & 1) ? 0xEDB88320ul ^ (c >> 1) : c >> 1;
            tab[i] = c;
        }
        ready = 1;
    }
    unsigned long c = 0xFFFFFFFFul;
    for (unsigned long i = 0; i != n; i++) c = tab[(c ^ d[i]) & 0xFF] ^ (c >> 8);
    return (c ^ 0xFFFFFFFFul) & 0xFFFFFFFFul;
}

/* "192.168.1.23" -> address in network order; 0 if the text is not an IPv4 address */
PH_FN int phParseIp(const char *s, unsigned long *out) {
    unsigned long a = 0;
    for (int part = 0; part != 4; part++) {
        if (*s < '0' || *s > '9') return 0;
        unsigned v = 0; int nd = 0;
        while (*s >= '0' && *s <= '9') { v = v * 10 + (unsigned)(*s++ - '0'); if (++nd > 3 || v > 255) return 0; }
        a = (a << 8) | v;
        if (part != 3 && *s++ != '.') return 0;
    }
    while (*s == ' ') s++;
    if (*s) return 0;
    *out = htonl((uint32_t)a);
    return 1;
}

/* the digits of the pairing code ("482 913" -> 482913); -1 if there are none or too many */
PH_FN long phParseCode(const char *s) {
    long v = 0; int nd = 0;
    for (; *s; s++) {
        if (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); if (++nd > 6) return -1; }
        else if (*s != ' ' && *s != '-') return -1;
    }
    return nd ? v : -1;
}

/* a 512 KB save image from the blocks an app keeps: 0xFF everywhere else (erased flash) */
typedef struct { unsigned long off; const unsigned char *p; unsigned long n; } PhBlock;
PH_FN unsigned char *phRebuild(const PhBlock *b, int nb, unsigned long size) {
    unsigned char *img = (unsigned char *)malloc(size);
    if (!img) return NULL;
    memset(img, 0xFF, size);
    for (int i = 0; i != nb; i++) if (b[i].p && b[i].off + b[i].n <= size) memcpy(img + b[i].off, b[i].p, b[i].n);
    return img;
}

PH_FN void phClose(PhSend *p) { if (p->sock >= 0) { close(p->sock); p->sock = -1; } }
PH_FN int phFail(PhSend *p, const char *m) { snprintf(p->msg, sizeof p->msg, "%s", m); phClose(p); return p->state = PH_FAIL; }
PH_FN int phPercent(const PhSend *p) { return p->size ? (int)(p->sent * 100ull / p->size) : 0; }
PH_FN int phBusy(const PhSend *p) { return p->state != PH_OFF && p->state != PH_OK && p->state != PH_FAIL; }

PH_FN int phErrFail(PhSend *p, int e) {
    if (e == ECONNREFUSED) return phFail(p, "The phone did not answer: open Receive in the phone app");
    if (e == ENETUNREACH || e == EHOSTUNREACH) return phFail(p, "Can't reach that address: same Wi-Fi as the phone?");
    if (e == ETIMEDOUT) return phFail(p, "No answer from the phone: same Wi-Fi? Address right?");
    if (e == ENETDOWN) return phFail(p, "Wi-Fi is off or not connected");
    if (e == ECONNRESET || e == ENOTCONN || e == EPIPE) return phFail(p, "The phone closed the connection");
    char m[80]; snprintf(m, sizeof m, "Could not connect (error %d): same Wi-Fi as the phone?", e); return phFail(p, m);
}

/* starts sending; app: 1 HGSS, 2 DPPt, 3 BW; flags bit 0: rebuilt image. Then call phStep() every frame */
PH_FN int phStart(PhSend *p, const char *ip, int port, unsigned long code, int app, int flags, const char *name, const unsigned char *data, unsigned long size) {
    memset(p, 0, sizeof *p);
    p->sock = -1; p->data = data; p->size = size;
    unsigned long addr;
    if (!phParseIp(ip, &addr)) return phFail(p, "Not an IP address: type it as the phone shows it");
    size_t nl = strlen(name); if (nl > 63) nl = 63;
    unsigned long crc = phCrc32(data, size);
    unsigned char *h = p->hdr;
    memcpy(h, "3DSV", 4); h[4] = 1; h[5] = (unsigned char)app; h[6] = (unsigned char)flags; h[7] = 0;
    for (int i = 0; i != 4; i++) {
        h[8 + i] = (unsigned char)(code >> (24 - 8 * i));
        h[12 + i] = (unsigned char)(size >> (24 - 8 * i));
        h[16 + i] = (unsigned char)(crc >> (24 - 8 * i));
    }
    h[20] = (unsigned char)nl; memcpy(h + 21, name, nl);
    p->hdrLen = 21 + (int)nl;
    p->sock = socket(AF_INET, SOCK_STREAM, 0);
    if (p->sock < 0) return phFail(p, "Could not open a network socket");
    fcntl(p->sock, F_SETFL, fcntl(p->sock, F_GETFL, 0) | O_NONBLOCK);
    p->sa.sin_family = AF_INET; p->sa.sin_port = htons((unsigned short)port); p->sa.sin_addr.s_addr = (uint32_t)addr;
    snprintf(p->msg, sizeof p->msg, "Connecting to %s ...   B: cancel", ip);
    p->t = phNowMs() + PH_CONNECT_MS;
    if (connect(p->sock, (struct sockaddr *)&p->sa, sizeof p->sa) == 0) return p->state = PH_HEADER;
    if (errno != EINPROGRESS && errno != EWOULDBLOCK && errno != EALREADY) return phErrFail(p, errno);
    return p->state = PH_CONNECT;
}

/* reads a status + message reply; 1 when complete, 0 waiting, -1 failed (state set) */
PH_FN int phReply(PhSend *p) {
    for (;;) {
        int need = p->repLen < 2 ? 2 : 2 + p->rep[1];
        if (p->repLen >= need) return 1;
        int n = (int)recv(p->sock, p->rep + p->repLen, (size_t)(need - p->repLen), 0);
        if (n > 0) { p->repLen += n; continue; }
        if (n == 0) { phFail(p, "The phone closed the connection"); return -1; }
        if (errno == EAGAIN || errno == EWOULDBLOCK) break;
        phErrFail(p, errno); return -1;
    }
    if (phNowMs() > p->t) { phFail(p, "No reply from the phone"); return -1; }
    return 0;
}
PH_FN void phReplyMsg(PhSend *p) {
    int n = p->rep[1];
    if (n > (int)sizeof p->msg - 1) n = (int)sizeof p->msg - 1;
    memcpy(p->msg, p->rep + 2, (size_t)n); p->msg[n] = 0;
    for (int i = 0; i != n; i++) if ((unsigned char)p->msg[i] < 32 || (unsigned char)p->msg[i] > 126) p->msg[i] = '?';
}

/* one frame of work; returns the state (PH_OK / PH_FAIL when finished) */
PH_FN int phStep(PhSend *p) {
    switch (p->state) {
    case PH_CONNECT:
        /* Is the connection up? connect() again: done = EISCONN, still trying = EALREADY / EINPROGRESS.
           (poll + SO_ERROR is not used: on the 3DS SO_ERROR gives the console's own error numbers,
           e.g. 26 = "in progress", and the first test build failed with "error 26".) */
        if (connect(p->sock, (struct sockaddr *)&p->sa, sizeof p->sa) != 0 && errno != EISCONN) {
            int e = errno;
            if (e != EALREADY && e != EINPROGRESS && e != EAGAIN && e != EWOULDBLOCK && e != EINTR) return phErrFail(p, e);
            if (phNowMs() > p->t) return phErrFail(p, ETIMEDOUT);
            return p->state;
        }
        p->state = PH_HEADER;
        /* FALLTHROUGH: connected */
    case PH_HEADER:
        while (p->hdrSent < p->hdrLen) {
            int n = (int)send(p->sock, p->hdr + p->hdrSent, (size_t)(p->hdrLen - p->hdrSent), MSG_NOSIGNAL);
            if (n > 0) { p->hdrSent += n; continue; }
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return p->state;
            return phErrFail(p, n < 0 ? errno : ECONNREFUSED);
        }
        snprintf(p->msg, sizeof p->msg, "Waiting for the phone ...   B: cancel");
        p->t = phNowMs() + PH_REPLY_MS; p->repLen = 0;
        return p->state = PH_WAIT_GO;
    case PH_WAIT_GO: {
        int r = phReply(p);
        if (r <= 0) return p->state;
        if (p->rep[0] != 0) { phReplyMsg(p); phClose(p); return p->state = PH_FAIL; }
        p->t = phNowMs() + PH_IDLE_MS; p->repLen = 0;
        p->state = PH_DATA;
    }   /* FALLTHROUGH */
    case PH_DATA: {
        unsigned long budget = 0x40000;      /* per frame at most */
        while (p->sent < p->size && budget) {
            unsigned long c = p->size - p->sent; if (c > 0x4000) c = 0x4000;
            int n = (int)send(p->sock, p->data + p->sent, (size_t)c, MSG_NOSIGNAL);
            if (n > 0) { p->sent += (unsigned long)n; budget = budget > (unsigned long)n ? budget - (unsigned long)n : 0; p->t = phNowMs() + PH_IDLE_MS; continue; }
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
            char m[64]; snprintf(m, sizeof m, "Connection lost (%d%% sent)", phPercent(p)); return phFail(p, m);
        }
        if (p->sent < p->size) {
            if (phNowMs() > p->t) { char m[64]; snprintf(m, sizeof m, "The phone stopped taking data (%d%% sent)", phPercent(p)); return phFail(p, m); }
            snprintf(p->msg, sizeof p->msg, "Sending to the phone ... %d%%   B: cancel", phPercent(p));
            return p->state;
        }
        snprintf(p->msg, sizeof p->msg, "Sent: the phone is reading the save ...");
        p->t = phNowMs() + PH_REPLY_MS;
        return p->state = PH_WAIT_DONE;
    }
    case PH_WAIT_DONE: {
        int r = phReply(p);
        if (r <= 0) return p->state;
        phReplyMsg(p);
        phClose(p);
        return p->state = p->rep[0] == 0 ? PH_OK : PH_FAIL;
    }
    default:
        return p->state;
    }
}

/* ---- remembered phone address and code (sdmc:/3ds/<app>/phone.cfg: two lines) ---- */
PH_FN void phCfgLoad(const char *path, char *ip, size_t ipn, char *code, size_t cn) {
    ip[0] = code[0] = 0;
    FILE *f = fopen(path, "r");
    if (!f) return;
    if (fgets(ip, (int)ipn, f)) ip[strcspn(ip, "\r\n")] = 0;
    if (fgets(code, (int)cn, f)) code[strcspn(code, "\r\n")] = 0;
    fclose(f);
}
PH_FN void phCfgSave(const char *path, const char *ip, const char *code) {
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "%s\n%s\n", ip, code);
    fclose(f);
}

#ifndef PH_HOST
/* ---- 3DS only: network service, own address, keyboards ---- */
#define PH_SOC_SIZE 0x100000
static u32 *phSocBuf = NULL;
/* starts the network service; NULL when ready, else a message */
PH_FN const char *phNetUp(void) {
    if (phSocBuf) return NULL;
    phSocBuf = (u32 *)memalign(0x1000, PH_SOC_SIZE);
    if (!phSocBuf) return "Out of memory";
    if (R_FAILED(socInit(phSocBuf, PH_SOC_SIZE))) { free(phSocBuf); phSocBuf = NULL; return "Could not start the network service"; }
    return NULL;
}
PH_FN void phNetDown(void) {
    if (!phSocBuf) return;
    socExit();
    free(phSocBuf); phSocBuf = NULL;
}
/* 0 when the 3DS is not on a Wi-Fi network */
PH_FN unsigned long phOwnIp(void) { return (unsigned long)gethostid(); }

/* copies text that may be longer than the destination (cut short, always ended) */
PH_FN void phCopy(char *d, size_t n, const char *s) {
    size_t l = strlen(s);
    if (l >= n) l = n - 1;
    memcpy(d, s, l);
    d[l] = 0;
}
/* asks for the phone's address and the pairing code (pre-filled with the last ones). 1 = confirmed */
PH_FN int phAsk(char *ip, size_t ipn, char *code, size_t cn) {
    char b[32];
    if (!ip[0]) {                                   /* first time: the 3DS's own network, e.g. "192.168.1." */
        unsigned long a = ntohl((uint32_t)phOwnIp());
        snprintf(ip, ipn, "%lu.%lu.%lu.", (a >> 24) & 255, (a >> 16) & 255, (a >> 8) & 255);
    }
    SwkbdState kb;
    swkbdInit(&kb, SWKBD_TYPE_NUMPAD, 2, 15);
    swkbdSetNumpadKeys(&kb, '.', 0);
    swkbdSetHintText(&kb, "Phone address (shown in the phone app)");
    swkbdSetInitialText(&kb, ip);
    swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    if (swkbdInputText(&kb, b, sizeof b) != SWKBD_BUTTON_CONFIRM || !b[0]) return 0;
    phCopy(ip, ipn, b);
    swkbdInit(&kb, SWKBD_TYPE_NUMPAD, 2, 6);
    swkbdSetHintText(&kb, "Pairing code (shown in the phone app)");
    swkbdSetInitialText(&kb, code);
    swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    if (swkbdInputText(&kb, b, sizeof b) != SWKBD_BUTTON_CONFIRM || !b[0]) return 0;
    phCopy(code, cn, b);
    return 1;
}
#endif
#endif
