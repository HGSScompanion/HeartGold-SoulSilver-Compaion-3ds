/* phonesend.h: "Sync with phone" (Settings). Sends the save and the app's own ticks to the Android
   companion app over Wi-Fi and takes back the ticks changed on the phone.
   Shared by the HGSS, DPPt and BW apps: keep the three copies identical (and shared/tools/phonesend.h).

   Protocol (the phone side is android/savecore Protocol.kt and Sync.kt), TCP port PH_PORT, big-endian:
     3DS -> phone  "3DSV", version (1 = save only, 2 = save + sync), app (1 HGSS, 2 DPPt, 3 BW),
                   flags (bit 0: rebuilt image), 0, pairing code u32, save size u32, CRC-32 u32,
                   name length u8, name (ASCII)
     phone -> 3DS  status u8 (0 = send it), message length u8, message (ASCII)
     3DS -> phone  the save; version 2: then sync length u32, sync data, CRC-32 u32 of the sync data
     phone -> 3DS  status u8 (0 = received and read), message length u8, message;
                   version 2 and status 0: then length u32, the merged sync data, CRC-32 u32
   Sync data: u32 sender's clock (seconds), u8 list count, then per list: str id, str title, u16 item
   count, items: u32 key, u8 value, u8 flags (PH_AUTO / PH_HEADER / PH_LOCKED), u32 change time
   (sender's clock, 0 = never changed), str label, str detail. str = u8 length + ASCII.
   The phone keeps the newest change of every tick and sends back the merged values in the 3DS's clock.
   Finding the phone (UDP, so only the pairing code has to be typed): tag = CRC-32 of "DSC1" + code (u32).
     3DS -> broadcast, port PH_FIND_PORT    "DSCQ", tag u32, app u8                 (asked every 400 ms)
     phone -> the asking 3DS                 "DSCA", tag u32, TCP port u16
     phone -> broadcast, port PH_BEACON_PORT "DSCB", tag u32, TCP port u16           (every second)
   The first answer or beacon with the right tag gives the phone's address; after PH_FIND_MS without one,
   the typed / remembered address is used if there is one.
   Everything is non-blocking: phStep() is called once per frame, so the screen keeps drawing and B cancels.
   Built on the PC with -DPH_HOST for the tests (plain POSIX sockets, no libctru). */
#ifndef PHONESEND_H
#define PHONESEND_H
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
/* every function may go unused in one of the apps: no -Wunused-function warnings */
#define PH_FN static __attribute__((unused))
#ifdef PH_HOST
PH_FN unsigned long long phNowMs(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (unsigned long long)t.tv_sec * 1000ull + (unsigned long long)(t.tv_nsec / 1000000); }
#else
#include <malloc.h>
PH_FN unsigned long long phNowMs(void) { return (unsigned long long)osGetTime(); }
#endif
/* the clock that tick change times use (seconds); the phone corrects for the difference to its own clock */
PH_FN unsigned long phNowSec(void) { return (unsigned long)time(NULL) & 0xFFFFFFFFul; }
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
#ifndef PH_FIND_MS
#define PH_FIND_MS    2500      /* looking for the phone before the typed address is tried */
#endif
#ifndef PH_FIND_PORT
#define PH_FIND_PORT  PH_PORT          /* UDP: the phone answers "DSCQ" here */
#endif
#ifndef PH_BEACON_PORT
#define PH_BEACON_PORT (PH_PORT + 1)   /* UDP: the phone's "DSCB" beacons arrive here */
#endif
#define PH_SAVE_SIZE  0x80000
#define PH_MAX_REPLY  0x40000   /* largest sync answer taken from the phone */
enum { PH_OFF, PH_CONNECT, PH_HEADER, PH_WAIT_GO, PH_DATA, PH_WAIT_DONE, PH_WAIT_SYNC, PH_OK, PH_FAIL, PH_FIND };

typedef struct {
    int state, sock, ver;
    const unsigned char *data;
    unsigned long size, sent;
    unsigned char *tail;        /* version 2: sync length, sync data, CRC, sent after the save */
    unsigned long tailLen, tailSent;
    unsigned char hdr[96];
    int hdrLen, hdrSent;
    unsigned char rep[84];
    int repLen;
    unsigned char *reply;       /* version 2: the phone's merged sync data (+ 4 bytes CRC while reading) */
    unsigned long replyLen, replyGot;
    unsigned long long t;       /* deadline of the current step */
    struct sockaddr_in sa;      /* the phone */
    char msg[96];               /* what to show: progress, the phone's answer or the error */
    int usock, bsock;           /* finding the phone: query socket, beacon socket (-1 = none) */
    unsigned long tag, fallback;/* the code's tag; the typed address (network order, 0 = none) */
    int port;                   /* the TCP port to use when the phone does not say */
    unsigned long long findEnd, nextQ;
    unsigned char app;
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

/* ---- sync data: writing ---- */
typedef struct { unsigned char *b; unsigned long n, cap; int bad; } PhBuf;
PH_FN void phBufFree(PhBuf *o) { free(o->b); memset(o, 0, sizeof *o); }
PH_FN void phPutBytes(PhBuf *o, const void *s, unsigned long n) {
    if (o->bad || !n) return;
    if (o->n + n > o->cap) {
        unsigned long c = o->cap ? o->cap : 4096;
        while (c < o->n + n) c *= 2;
        unsigned char *nb = (unsigned char *)realloc(o->b, c);
        if (!nb) { o->bad = 1; return; }
        o->b = nb; o->cap = c;
    }
    memcpy(o->b + o->n, s, n); o->n += n;
}
PH_FN void phPut8(PhBuf *o, unsigned long v) { unsigned char c = (unsigned char)(v & 255); phPutBytes(o, &c, 1); }
PH_FN void phPut16(PhBuf *o, unsigned long v) { phPut8(o, v >> 8); phPut8(o, v); }
PH_FN void phPut32(PhBuf *o, unsigned long v) { phPut16(o, (v >> 16) & 0xFFFF); phPut16(o, v & 0xFFFF); }
PH_FN void phPutStr(PhBuf *o, const char *s) {
    unsigned long l = s ? (unsigned long)strlen(s) : 0;
    if (l > 255) l = 255;
    phPut8(o, l); phPutBytes(o, s, l);
}

#define PH_AUTO   1     /* done according to the save (shown ticked; not a stored tick) */
#define PH_HEADER 2     /* a heading row (chapter), not a tick */
#define PH_LOCKED 4     /* ticks itself from the save; cannot be ticked by hand */
typedef struct { unsigned long key; unsigned char value, flags; unsigned long time; const char *label, *detail; } PhItem;
/* starts the sync data: this 3DS's clock and how many lists follow */
PH_FN void phSyncBegin(PhBuf *o, int lists) { phPut32(o, phNowSec()); phPut8(o, (unsigned long)lists); }
PH_FN void phSyncList(PhBuf *o, const char *id, const char *title, const PhItem *it, int n) {
    phPutStr(o, id); phPutStr(o, title); phPut16(o, (unsigned long)n);
    for (int i = 0; i != n; i++) {
        phPut32(o, it[i].key); phPut8(o, it[i].value); phPut8(o, it[i].flags); phPut32(o, it[i].time);
        phPutStr(o, it[i].label); phPutStr(o, it[i].detail);
    }
}
/* the key of a walkthrough step: CRC-32 of its title, plus how many earlier steps have the same title */
PH_FN unsigned long phKey(const char *title, int occurrence) {
    return (phCrc32((const unsigned char *)title, (unsigned long)strlen(title)) + (unsigned long)occurrence) & 0xFFFFFFFFul;
}

/* ---- sync data: reading (the phone's answer) ---- */
typedef struct { const unsigned char *p; unsigned long n, at; int bad; } PhRd;
PH_FN unsigned long phGet8(PhRd *r) { if (r->at + 1 > r->n) { r->bad = 1; return 0; } return r->p[r->at++]; }
PH_FN unsigned long phGet16(PhRd *r) { unsigned long a = phGet8(r); return (a << 8) | phGet8(r); }
PH_FN unsigned long phGet32(PhRd *r) { unsigned long a = phGet16(r); return ((a << 16) | phGet16(r)) & 0xFFFFFFFFul; }
PH_FN void phGetStr(PhRd *r, char *out, unsigned long n) {
    unsigned long l = phGet8(r);
    if (r->at + l > r->n) { r->bad = 1; l = 0; }
    unsigned long c = l < n ? l : n - 1;
    memcpy(out, r->p + r->at, c); out[c] = 0;
    r->at += l;
}
/* called for every tick of the answer (not for headings) */
typedef void (*PhApplyFn)(const char *list, unsigned long key, unsigned value, unsigned long time, void *ctx);
/* checks the whole answer first, then hands each tick to f. 0 = done, -1 = the data is damaged (nothing applied) */
PH_FN int phSyncRead(const unsigned char *p, unsigned long n, PhApplyFn f, void *ctx) {
    for (int pass = 0; pass != 2; pass++) {
        PhRd r = { p, n, 0, 0 };
        char id[40], skip[256];
        phGet32(&r);
        unsigned long nl = phGet8(&r);
        for (unsigned long l = 0; l != nl && !r.bad; l++) {
            phGetStr(&r, id, sizeof id); phGetStr(&r, skip, sizeof skip);
            unsigned long ni = phGet16(&r);
            for (unsigned long i = 0; i != ni && !r.bad; i++) {
                unsigned long key = phGet32(&r), v = phGet8(&r), fl = phGet8(&r), t = phGet32(&r);
                phGetStr(&r, skip, sizeof skip); phGetStr(&r, skip, sizeof skip);
                if (pass && !r.bad && !(fl & PH_HEADER)) f(id, key, (unsigned)v, t, ctx);
            }
        }
        if (r.bad) return -1;
    }
    return 0;
}

/* ---- change times of ticks: <file>.time next to the tick file, u32 (little-endian) per tick ---- */
PH_FN void phTimesLoad(const char *path, unsigned long *t, int n) {
    memset(t, 0, sizeof *t * (size_t)n);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    unsigned char b[4];
    for (int i = 0; i != n && fread(b, 1, 4, f) == 4; i++)
        t[i] = (unsigned long)b[0] | ((unsigned long)b[1] << 8) | ((unsigned long)b[2] << 16) | ((unsigned long)b[3] << 24);
    fclose(f);
}
PH_FN void phTimesSave(const char *path, const unsigned long *t, int n) {
    FILE *f = fopen(path, "wb");
    if (!f) return;
    for (int i = 0; i != n; i++) {
        unsigned char b[4] = { (unsigned char)(t[i] & 255), (unsigned char)((t[i] >> 8) & 255), (unsigned char)((t[i] >> 16) & 255), (unsigned char)((t[i] >> 24) & 255) };
        if (fwrite(b, 1, 4, f) != 4) break;
    }
    fclose(f);
}
/* Called just before a tick file is rewritten: every tick that differs from what the file holds gets the
   time of now. text: the file is '0' / '1' per tick (walk.cfg); else one byte per tick from byte skip,
   compared under mask (dexmarks.cfg). */
PH_FN void phStamp(const char *file, int text, long skip, unsigned mask, const char *timeFile, const unsigned char *cur, int n) {
    unsigned char *old = (unsigned char *)calloc((size_t)n, 1);
    unsigned long *t = (unsigned long *)calloc((size_t)n, sizeof *t);
    if (!old || !t) { free(old); free(t); return; }
    FILE *f = fopen(file, "rb");
    if (f) {
        size_t got = fseek(f, skip, SEEK_SET) == 0 ? fread(old, 1, (size_t)n, f) : 0;
        if (text) for (size_t i = got; i < (size_t)n; i++) old[i] = '0';
        fclose(f);
    } else if (text) memset(old, '0', (size_t)n);
    phTimesLoad(timeFile, t, n);
    unsigned long now = phNowSec();
    int ch = 0;
    for (int i = 0; i != n; i++) {
        int was = text ? old[i] == '1' : (int)(old[i] & mask), is = text ? cur[i] != 0 : (int)(cur[i] & mask);
        if (was != is) { t[i] = now; ch = 1; }
    }
    if (ch) phTimesSave(timeFile, t, n);
    free(old); free(t);
}

/* ---- the transfer ---- */
PH_FN void phCloseFind(PhSend *p) {
    if (p->usock >= 0) { close(p->usock); p->usock = -1; }
    if (p->bsock >= 0) { close(p->bsock); p->bsock = -1; }
}
PH_FN void phClose(PhSend *p) { if (p->sock >= 0) { close(p->sock); p->sock = -1; } phCloseFind(p); }
/* frees the buffers of a finished transfer (call after the answer was used) */
PH_FN void phRelease(PhSend *p) { free(p->tail); free(p->reply); p->tail = p->reply = NULL; p->tailLen = p->replyLen = 0; }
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

/* Starts a transfer; app: 1 HGSS, 2 DPPt, 3 BW; flags bit 0: rebuilt image. sync (may be NULL): the app's
   ticks, sent after the save (protocol version 2); the phone's answer is in p->reply / p->replyLen once
   the state is PH_OK. Then call phStep() every frame, and phRelease() when done. */
/* the tag of a pairing code: CRC-32 of "DSC1" and the code (u32, big-endian) */
PH_FN unsigned long phTag(unsigned long code) {
    unsigned char b[8] = { 'D', 'S', 'C', '1', (unsigned char)(code >> 24), (unsigned char)(code >> 16), (unsigned char)(code >> 8), (unsigned char)code };
    return phCrc32(b, 8);
}
/* opens the TCP connection to addr:port (network order address) */
PH_FN int phConnectTo(PhSend *p, unsigned long addr, int port) {
    phCloseFind(p);
    p->sock = socket(AF_INET, SOCK_STREAM, 0);
    if (p->sock < 0) return phFail(p, "Could not open a network socket");
    fcntl(p->sock, F_SETFL, fcntl(p->sock, F_GETFL, 0) | O_NONBLOCK);
    memset(&p->sa, 0, sizeof p->sa);
    p->sa.sin_family = AF_INET; p->sa.sin_port = htons((unsigned short)port); p->sa.sin_addr.s_addr = (uint32_t)addr;
    unsigned long a = ntohl((uint32_t)addr);
    snprintf(p->msg, sizeof p->msg, "Connecting to %lu.%lu.%lu.%lu ...   B: cancel", (a >> 24) & 255, (a >> 16) & 255, (a >> 8) & 255, a & 255);
    p->t = phNowMs() + PH_CONNECT_MS;
    if (connect(p->sock, (struct sockaddr *)&p->sa, sizeof p->sa) == 0) return p->state = PH_HEADER;
    if (errno != EINPROGRESS && errno != EWOULDBLOCK && errno != EALREADY) return phErrFail(p, errno);
    return p->state = PH_CONNECT;
}
/* a non-blocking UDP socket, bound to port (0 = any); -1 if it can't be made */
PH_FN int phUdp(int port) {
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return -1;
    int one = 1;
#if defined(SO_BROADCAST) && SO_BROADCAST != 0      /* libctru: not needed (defined as 0) */
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, &one, sizeof one);
#endif
#ifdef SO_REUSEADDR
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
#endif
    (void)one;
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons((unsigned short)port); a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0) { close(s); return -1; }
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
    return s;
}
/* the addresses the query goes to: everyone (255.255.255.255) and this network's broadcast address */
PH_FN int phFindTargets(unsigned long *t) {
    int n = 0;
#ifdef PH_FIND_ADDR
    unsigned long a; if (phParseIp(PH_FIND_ADDR, &a)) t[n++] = a;
#else
    t[n++] = htonl(INADDR_BROADCAST);
#ifndef PH_HOST
    unsigned long own = ntohl((uint32_t)gethostid());
    if (own) t[n++] = htonl((uint32_t)((own & 0xFFFFFF00ul) | 0xFF));
#endif
#endif
    return n;
}
/* one frame of looking: 1 when found (connecting), 0 still looking, -1 failed */
PH_FN int phFindStep(PhSend *p) {
    unsigned long long now = phNowMs();
    if (p->usock >= 0 && now >= p->nextQ) {
        unsigned char q[9] = { 'D', 'S', 'C', 'Q', (unsigned char)(p->tag >> 24), (unsigned char)(p->tag >> 16), (unsigned char)(p->tag >> 8), (unsigned char)p->tag, p->app };
        unsigned long t[2]; int nt = phFindTargets(t);
        for (int i = 0; i != nt; i++) {
            struct sockaddr_in d; memset(&d, 0, sizeof d);
            d.sin_family = AF_INET; d.sin_port = htons((unsigned short)PH_FIND_PORT); d.sin_addr.s_addr = (uint32_t)t[i];
            sendto(p->usock, q, sizeof q, 0, (struct sockaddr *)&d, sizeof d);
        }
        p->nextQ = now + 400;
    }
    for (int k = 0; k != 2; k++) {
        int s = k ? p->bsock : p->usock;
        if (s < 0) continue;
        for (int guard = 0; guard != 16; guard++) {
            unsigned char b[32]; struct sockaddr_in from; socklen_t fl = sizeof from;
            int n = (int)recvfrom(s, b, sizeof b, 0, (struct sockaddr *)&from, &fl);
            if (n <= 0) break;
            if (n < 10 || memcmp(b, k ? "DSCB" : "DSCA", 4) != 0) continue;
            unsigned long tag = ((unsigned long)b[4] << 24) | ((unsigned long)b[5] << 16) | ((unsigned long)b[6] << 8) | b[7];
            if (tag != p->tag) continue;
            int port = (b[8] << 8) | b[9];
            phConnectTo(p, (unsigned long)from.sin_addr.s_addr, port ? port : p->port);
            return p->state == PH_FAIL ? -1 : 1;
        }
    }
    if (now < p->findEnd) return 0;
    if (p->fallback) { phConnectTo(p, p->fallback, p->port); return p->state == PH_FAIL ? -1 : 1; }
    phFail(p, "Phone not found: same Wi-Fi? Phone app open? Hold R: new code, L: address");
    return -1;
}

PH_FN int phStartSync(PhSend *p, const char *ip, int port, unsigned long code, int app, int flags, const char *name,
                      const unsigned char *data, unsigned long size, const unsigned char *sync, unsigned long syncLen) {
    memset(p, 0, sizeof *p);
    p->sock = p->usock = p->bsock = -1; p->data = data; p->size = size; p->ver = sync ? 2 : 1;
    unsigned long addr = 0;
    if (ip && ip[0] && !phParseIp(ip, &addr)) addr = 0;     /* a half-typed address: look for the phone instead */
    p->fallback = addr; p->port = port; p->tag = phTag(code); p->app = (unsigned char)app;
    if (sync) {
        p->tail = (unsigned char *)malloc(syncLen + 8);
        if (!p->tail) return phFail(p, "Out of memory");
        unsigned long sc = phCrc32(sync, syncLen);
        for (int i = 0; i != 4; i++) { p->tail[i] = (unsigned char)(syncLen >> (24 - 8 * i)); p->tail[syncLen + 4 + i] = (unsigned char)(sc >> (24 - 8 * i)); }
        if (syncLen) memcpy(p->tail + 4, sync, syncLen);
        p->tailLen = syncLen + 8;
    }
    size_t nl = strlen(name); if (nl > 63) nl = 63;
    unsigned long crc = phCrc32(data, size);
    unsigned char *h = p->hdr;
    memcpy(h, "3DSV", 4); h[4] = (unsigned char)p->ver; h[5] = (unsigned char)app; h[6] = (unsigned char)flags; h[7] = 0;
    for (int i = 0; i != 4; i++) {
        h[8 + i] = (unsigned char)(code >> (24 - 8 * i));
        h[12 + i] = (unsigned char)(size >> (24 - 8 * i));
        h[16 + i] = (unsigned char)(crc >> (24 - 8 * i));
    }
    h[20] = (unsigned char)nl; memcpy(h + 21, name, nl);
    p->hdrLen = 21 + (int)nl;
    if (PH_FIND_MS > 0) {
        p->usock = phUdp(0);
        p->bsock = phUdp(PH_BEACON_PORT);
    }
    if (p->usock < 0 && p->bsock < 0) {                 /* no finding: the typed address only */
        if (!addr) return phFail(p, "Not an IP address: type it as the phone shows it");
        return phConnectTo(p, addr, port);
    }
    snprintf(p->msg, sizeof p->msg, "Looking for the phone ...   B: cancel");
    p->findEnd = phNowMs() + PH_FIND_MS; p->nextQ = 0;
    p->state = PH_FIND;
    phFindStep(p);
    return p->state;
}
/* the save only (protocol version 1) */
PH_FN int phStart(PhSend *p, const char *ip, int port, unsigned long code, int app, int flags, const char *name, const unsigned char *data, unsigned long size) {
    return phStartSync(p, ip, port, code, app, flags, name, data, size, NULL, 0);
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
/* sends from buf until it is all out or the socket is full; 0 = go on, -1 = failed (state set) */
PH_FN int phSendSome(PhSend *p, const unsigned char *buf, unsigned long len, unsigned long *done, unsigned long *budget) {
    while (*done < len && *budget) {
        unsigned long c = len - *done; if (c > 0x4000) c = 0x4000;
        int n = (int)send(p->sock, buf + *done, (size_t)c, MSG_NOSIGNAL);
        if (n > 0) { *done += (unsigned long)n; *budget = *budget > (unsigned long)n ? *budget - (unsigned long)n : 0; p->t = phNowMs() + PH_IDLE_MS; continue; }
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
        char m[64]; snprintf(m, sizeof m, "Connection lost (%d%% sent)", phPercent(p)); phFail(p, m); return -1;
    }
    return 0;
}

/* one frame of work; returns the state (PH_OK / PH_FAIL when finished) */
PH_FN int phStep(PhSend *p) {
    switch (p->state) {
    case PH_FIND:
        phFindStep(p);
        return p->state;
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
        if (phSendSome(p, p->data, p->size, &p->sent, &budget) < 0) return p->state;
        if (p->sent == p->size && p->tail && phSendSome(p, p->tail, p->tailLen, &p->tailSent, &budget) < 0) return p->state;
        if (p->sent < p->size || p->tailSent < p->tailLen) {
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
        if (p->rep[0] != 0) { phClose(p); return p->state = PH_FAIL; }
        if (p->ver < 2) { phClose(p); return p->state = PH_OK; }
        p->replyLen = p->replyGot = 0;
        p->t = phNowMs() + PH_REPLY_MS;
        p->state = PH_WAIT_SYNC;
    }   /* FALLTHROUGH */
    case PH_WAIT_SYNC:
        for (;;) {
            /* first the 4 length bytes (into rep), then length + 4 bytes (data and CRC) into reply */
            unsigned char *dst; unsigned long need;
            if (!p->reply) { dst = p->rep + p->replyGot; need = 4 - p->replyGot; }
            else { dst = p->reply + p->replyGot; need = p->replyLen + 4 - p->replyGot; }
            if (!need) {
                if (!p->reply) {
                    p->replyLen = ((unsigned long)p->rep[0] << 24) | ((unsigned long)p->rep[1] << 16) | ((unsigned long)p->rep[2] << 8) | p->rep[3];
                    if (p->replyLen > PH_MAX_REPLY) return phFail(p, "The phone's answer is too large");
                    p->reply = (unsigned char *)malloc(p->replyLen + 4);
                    if (!p->reply) return phFail(p, "Out of memory");
                    p->replyGot = 0;
                    continue;
                }
                const unsigned char *c = p->reply + p->replyLen;
                unsigned long crc = ((unsigned long)c[0] << 24) | ((unsigned long)c[1] << 16) | ((unsigned long)c[2] << 8) | c[3];
                if (crc != phCrc32(p->reply, p->replyLen)) return phFail(p, "The phone's answer arrived damaged: sync again");
                phClose(p);
                return p->state = PH_OK;
            }
            int n = (int)recv(p->sock, dst, (size_t)need, 0);
            if (n > 0) { p->replyGot += (unsigned long)n; p->t = phNowMs() + PH_REPLY_MS; continue; }
            if (n == 0) return phFail(p, "The phone closed the connection");
            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
            return phErrFail(p, errno);
        }
        if (phNowMs() > p->t) return phFail(p, "No reply from the phone");
        return p->state;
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
/* the pairing code: the remembered one is used without asking (the system keyboard takes a moment to open);
   it is asked the first time, with R held (a new code) and with L held, which asks the phone's address too
   (used when the phone is not found on the Wi-Fi). 1 = confirmed */
PH_FN int phAsk(char *ip, size_t ipn, char *code, size_t cn) {
    char b[32];
    SwkbdState kb;
    hidScanInput();
    u32 held = hidKeysHeld();
    if (phParseCode(code) >= 0 && !(held & (KEY_L | KEY_R))) return 1;
    if (held & KEY_L) {
        if (!ip[0]) {                                   /* first time: the 3DS's own network, e.g. "192.168.1." */
            unsigned long a = ntohl((uint32_t)phOwnIp());
            snprintf(ip, ipn, "%lu.%lu.%lu.", (a >> 24) & 255, (a >> 16) & 255, (a >> 8) & 255);
        }
        swkbdInit(&kb, SWKBD_TYPE_NUMPAD, 2, 15);
        swkbdSetNumpadKeys(&kb, '.', 0);
        swkbdSetHintText(&kb, "Phone address (shown in the phone app)");
        swkbdSetInitialText(&kb, ip);
        swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
        if (swkbdInputText(&kb, b, sizeof b) != SWKBD_BUTTON_CONFIRM || !b[0]) return 0;
        phCopy(ip, ipn, b);
    }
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
