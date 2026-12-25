/* (Triforce) The Archipelago connector: NetPlay's Connectors > Archipelago page's Connect.

   The room's server (the page's Host, Port and Password, connectors_options.ini; archipelago.gg and 38281 when they are empty) over a websocket: wss:// first (Mbed TLS 3.6.2,
   third_party/mbedtls, Apache-2.0; the system's root certificates check the server), ws:// when the server takes no TLS
   (a room on a player's own computer), as Archipelago's own clients try them; "wss://" or "ws://" before the address keeps to
   that one. Archipelago's messages are JSON (cJSON 1.7.18, third_party/cjson, MIT), each frame a list of commands:
   RoomInfo comes first, Connect answers it with the page's Player as the slot's name and the game Triforce (our apworld,
   multiworld/triforce.apworld: its own game beside the official OOTRR world), and Connected brings the slot's data, the
   whole of its patch with it (02-triforce-archipelago.patch), kept here for the slot's file to be built from; or
   ConnectionRefused says why not.

   The menu asks (HOS_OPT_AP_CONNECT_ASK: 1 connect, 2 disconnect) and is told the state (HOS_OPT_AP_STATE, a HOS_AP_*) at
   the game's present (hos_ap_client_frame); the connection is a thread of its own.

   The page's Console: the room's log (the last AP_LINES lines: the connection's own words, and each PrintJSON the server sends,
   its players', items' and locations' ids named from Connected's slot_info and the room's DataPackage, asked for once
   connected), and a line typed there sent as Say (chat, or a server command such as !hint). The menu reads and sends them
   through the NetPlay host call (HOS_NETPLAY_AP_LOG, HOS_NETPLAY_AP_SAY: host/netplay.c hands them here). */
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <wincrypt.h>
typedef SOCKET ApSock;
#define AP_BAD INVALID_SOCKET
#define ap_poll WSAPoll
#define ap_sock_close closesocket
#endif
#include "hos_paths.h"   /* (hos_game_path_a, and windows.h) */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int ApSock;
#define AP_BAD (-1)
#define ap_poll poll
#define ap_sock_close close
#endif
#include "../gpu/vk/vk_api.h"
#include "save_files.h"   /* (this run's file: an Archipelago one connects again by itself) */
#include "cJSON.h"
#include "mbedtls/base64.h"
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
#include "mbedtls/error.h"
#include "mbedtls/net_sockets.h"   /* (its error codes alone: the socket is ours) */
#include "mbedtls/sha1.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "psa/crypto.h"
/* (the websocket's compressed messages, permessage-deflate: stb_image's raw deflate decoder, public domain, third_party/stb_image;
   its own copy here, every name of it hidden in this file) */
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_SIMD
#define STB_IMAGE_IMPLEMENTATION
#include "../third_party/stb_image/stb_image.h"

void hos_log(const char *fmt, ...);
void hos_ap_seed_offer(const char *key, const char *patch_json);   /* host/ap_seed.c: the room's slot's file */
void hos_ap_seed_forget(void);
void hos_ap_game_room(const char *key, const cJSON *sd, const cJSON *checked);   /* host/ap_game.c: the slot played */
void hos_ap_game_death_link(int on);   /* host/ap_game.c: Death Link, its deaths queued and told */
int hos_ap_game_death_link_on(void);
void hos_ap_game_death_in(void);
int hos_ap_game_death_take(void);
static volatile LONG death_tags_due;   /* (the DeathLink tag to tell the room again: Connected with it on, or /deathlink) */
void hos_ap_game_items(int index, const cJSON *items);
void hos_ap_game_checked(const cJSON *checked);
void hos_ap_game_reset(void);
int hos_ap_game_take(int64_t *ids, int cap, int *goal);
int hos_ap_game_got(int64_t *item, int *player);
int hos_ap_game_waiting(int *idx, int cap, int *skipped_n);   /* host/ap_game.c: the Console's recovery commands */
int hos_ap_game_had(int *idx, int cap);
int hos_ap_game_entry(int i, int64_t *item, int *player, int *skipped);
int hos_ap_game_on(void);
int hos_ap_game_paused(void);
void hos_ap_game_pause(int on);
int hos_ap_game_skip(int i);
int hos_ap_game_unskip(void);
int hos_ap_game_resend(int i);
int hos_ap_game_link(int keep);
void hos_save_share_say(int row, const char *text);   /* host/save_share.c: the line at the foot of the screen */
int rx_option(int id, int otherwise);
void rx_option_set(int id, int value);

enum { AP_TEXT = 256, AP_MOST = 64 << 20 };   /* (a message's size at most: a room's data package can be large) */

static volatile LONG ap_state, ap_want, ap_running;

/* ---- the Console: the log, and what is to be said ---- */
enum { AP_LINES = 200, AP_LINE = 320, AP_SAYS = 16 };
static SRWLOCK log_lock = SRWLOCK_INIT;
static char log_text[AP_LINES][AP_LINE];
static unsigned log_n;           /* (lines written in all: the last AP_LINES of them kept) */
static char says[AP_SAYS][AP_LINE];
static unsigned say_w, say_r;    /* (under log_lock: lines typed and not sent yet) */

static void ap_note(const char *fmt, ...) {
    char t[AP_LINE];
    va_list a;
    va_start(a, fmt);
    vsnprintf(t, sizeof t, fmt, a);
    va_end(a);
    for (char *c = t; *c; c++) if (*c == '\n' || *c == '\r' || *c == '\t') *c = ' ';
    AcquireSRWLockExclusive(&log_lock);
    snprintf(log_text[log_n % AP_LINES], AP_LINE, "%s", t), log_n++;
    ReleaseSRWLockExclusive(&log_lock);
}

/* ---- the notices (the menu slides each in at the screen's right: gpu/vk/vk_menu.cpp draw_ap_toasts) ---- */
enum { AP_TOASTS = 32 };
static char toast_text[AP_TOASTS][AP_LINE];
static unsigned toast_n;   /* (under log_lock: made in all; the last AP_TOASTS kept) */
static void ap_toast(const char *text) {
    AcquireSRWLockExclusive(&log_lock);
    snprintf(toast_text[toast_n % AP_TOASTS], AP_LINE, "%s", text), toast_n++;
    ReleaseSRWLockExclusive(&log_lock);
}
/* host/netplay.c HOS_NETPLAY_AP_TOAST: the count made; notice k's text into out while it is kept */
int hos_ap_client_toast(int k, char *out, int cap) {
    AcquireSRWLockShared(&log_lock);
    const unsigned n = toast_n;
    if (out && cap > 0) {
        out[0] = 0;
        if (k >= 0 && (unsigned)k < n && n - (unsigned)k <= AP_TOASTS) snprintf(out, (size_t)cap, "%s", toast_text[(unsigned)k % AP_TOASTS]);
    }
    ReleaseSRWLockShared(&log_lock);
    return (int)n;
}

/* host/netplay.c HOS_NETPLAY_AP_LOG: the log's last lines, oldest first, a line each, as many as fit cap; their count */
int hos_ap_client_log(char *out, int cap) {
    if (!out || cap <= 0) return 0;
    out[0] = 0;
    AcquireSRWLockShared(&log_lock);
    const unsigned have = log_n < AP_LINES ? log_n : AP_LINES;
    unsigned from = log_n - have;
    size_t total = 0;   /* (the newest lines that fit: counted back from the last) */
    for (unsigned k = log_n; k > from; k--) {
        const size_t l = strlen(log_text[(k - 1) % AP_LINES]) + 1;
        if (total + l + 1 > (size_t)cap) {
            from = k;
            break;
        }
        total += l;
    }
    size_t at = 0;
    for (unsigned k = from; k < log_n; k++) at += (size_t)snprintf(out + at, (size_t)cap - at, "%s%s", at ? "\n" : "", log_text[k % AP_LINES]);
    ReleaseSRWLockShared(&log_lock);
    return (int)(log_n - from);
}
/* host/netplay.c HOS_NETPLAY_AP_SAY: a line typed at the Console, sent once connected (1 taken; 0 not connected, or too many waiting) */
int hos_ap_client_say(const char *text) {
    if (text && text[0] == '/' && InterlockedCompareExchange(&ap_state, 0, 0) != HOS_AP_CONNECTED) {   /* (the game's own: a room's slot first) */
        ap_note("> %s", text);
        ap_note("Connect to the room first: the game's commands work on its slot.");
        return 1;
    }
    if (!text || !text[0] || InterlockedCompareExchange(&ap_state, 0, 0) != HOS_AP_CONNECTED) return 0;
    if (text[0] == '/') ap_note("> %s", text);   /* (the room echoes its own lines; ours are shown here) */
    AcquireSRWLockExclusive(&log_lock);
    const int room = say_w - say_r < AP_SAYS;
    if (room) snprintf(says[say_w % AP_SAYS], AP_LINE, "%s", text), say_w++;
    ReleaseSRWLockExclusive(&log_lock);
    return room;
}
static SRWLOCK ap_lock = SRWLOCK_INIT;
static char *slot_data;          /* (Connected's slot_data, as JSON: the slot's file is built from its patch; under ap_lock) */
static char slot_seen[AP_TEXT];  /* (the slot's name it was for) */

/* ---- the connection: a socket, and Mbed TLS over it for wss:// ---- */
typedef struct {
    ApSock fd;
    int tls;
    mbedtls_ssl_context ssl;
    mbedtls_ssl_config conf;
    mbedtls_ctr_drbg_context drbg;
    mbedtls_entropy_context entropy;
    mbedtls_x509_crt roots;
} Conn;

static int bio_send(void *ctx, const unsigned char *buf, size_t n) {
    const ApSock fd = *(ApSock *)ctx;
    const int r = (int)send(fd, (const char *)buf, (int)n, 0);
    return r >= 0 ? r : MBEDTLS_ERR_NET_SEND_FAILED;
}
static int bio_recv(void *ctx, unsigned char *buf, size_t n) {
    const ApSock fd = *(ApSock *)ctx;
    const int r = (int)recv(fd, (char *)buf, (int)n, 0);
    return r > 0 ? r : r == 0 ? MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY : MBEDTLS_ERR_NET_RECV_FAILED;
}

/* the system's root certificates into the chain: Windows' ROOT store, or the first bundle a Linux system keeps. 1 when any */
static int load_roots(mbedtls_x509_crt *roots) {
    int any = 0;
#ifdef _WIN32
    HCERTSTORE store = CertOpenSystemStoreA(0, "ROOT");
    if (store) {
        PCCERT_CONTEXT c = NULL;
        while ((c = CertEnumCertificatesInStore(store, c)))
            if (c->dwCertEncodingType == X509_ASN_ENCODING && !mbedtls_x509_crt_parse_der(roots, c->pbCertEncoded, c->cbCertEncoded)) any = 1;
        CertCloseStore(store, 0);
    }
#else
    static const char *const bundles[] = {"/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt",
                                          "/etc/ssl/ca-bundle.pem", "/etc/ssl/cert.pem", "/etc/pki/ca-trust/extracted/pem/tls-ca-bundle.pem"};
    for (size_t i = 0; i < sizeof bundles / sizeof *bundles && !any; i++)
        if (mbedtls_x509_crt_parse_file(roots, bundles[i]) >= 0 && roots->version) any = 1;
#endif
    return any;
}

static ApSock dial(const char *host, const char *port) {
    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC, hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, port, &hints, &res) || !res) return AP_BAD;
    ApSock fd = AP_BAD;
    for (struct addrinfo *a = res; a && fd == AP_BAD; a = a->ai_next) {
        fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd == AP_BAD) continue;
        if (connect(fd, a->ai_addr, (int)a->ai_addrlen)) ap_sock_close(fd), fd = AP_BAD;
    }
    freeaddrinfo(res);
    if (fd != AP_BAD) {
        int one = 1;
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one);
    }
    return fd;
}

static void conn_end(Conn *c) {
    if (c->tls) {
        mbedtls_ssl_close_notify(&c->ssl);
        mbedtls_ssl_free(&c->ssl), mbedtls_ssl_config_free(&c->conf), mbedtls_ctr_drbg_free(&c->drbg);
        mbedtls_entropy_free(&c->entropy), mbedtls_x509_crt_free(&c->roots);
        c->tls = 0;
    }
    if (c->fd != AP_BAD) ap_sock_close(c->fd), c->fd = AP_BAD;
}

/* the TLS handshake over c->fd for host: 1 done; 0 not (*why: no TLS there, or the server's certificate not trusted) */
static int tls_start(Conn *c, const char *host, const char **why) {
    c->tls = 1;
    mbedtls_ssl_init(&c->ssl), mbedtls_ssl_config_init(&c->conf), mbedtls_ctr_drbg_init(&c->drbg);
    mbedtls_entropy_init(&c->entropy), mbedtls_x509_crt_init(&c->roots);
    if (psa_crypto_init() != PSA_SUCCESS ||
        mbedtls_ctr_drbg_seed(&c->drbg, mbedtls_entropy_func, &c->entropy, (const unsigned char *)"triforce-ap", 11) ||
        mbedtls_ssl_config_defaults(&c->conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT))
        return *why = "tls", 0;
    if (!load_roots(&c->roots)) {
        hos_log("archipelago: no root certificates were found on this system: a wss:// server cannot be checked");
        return *why = "roots", 0;
    }
    mbedtls_ssl_conf_authmode(&c->conf, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&c->conf, &c->roots, NULL);
    mbedtls_ssl_conf_rng(&c->conf, mbedtls_ctr_drbg_random, &c->drbg);
    if (mbedtls_ssl_setup(&c->ssl, &c->conf) || mbedtls_ssl_set_hostname(&c->ssl, host)) return *why = "tls", 0;
    mbedtls_ssl_set_bio(&c->ssl, &c->fd, bio_send, bio_recv, NULL);
    int r;
    while ((r = mbedtls_ssl_handshake(&c->ssl)) == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE) {}
    if (r) {
        char e[160];
        mbedtls_strerror(r, e, sizeof e);
        const uint32_t flags = mbedtls_ssl_get_verify_result(&c->ssl);
        hos_log("archipelago: the TLS handshake with %s failed: %s%s", host, e, flags && flags != (uint32_t)-1 ? " (its certificate is not trusted)" : "");
        return *why = flags && flags != (uint32_t)-1 ? "cert" : "notls", 0;
    }
    return 1;
}

static int io_send(Conn *c, const uint8_t *p, size_t n) {
    while (n) {
        int r = c->tls ? mbedtls_ssl_write(&c->ssl, p, n) : (int)send(c->fd, (const char *)p, (int)n, 0);
        if (c->tls && (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE)) continue;
        if (r <= 0) return 0;
        p += r, n -= (size_t)r;
    }
    return 1;
}
/* up to cap bytes: >0 their count, 0 none within wait_ms, -1 the connection ended */
static int io_recv(Conn *c, uint8_t *p, size_t cap, int wait_ms) {
    if (!(c->tls && mbedtls_ssl_get_bytes_avail(&c->ssl))) {
        struct pollfd pf = {c->fd, POLLIN, 0};
        const int got = ap_poll(&pf, 1, wait_ms);
        if (got == 0) return 0;
        if (got < 0) return -1;
    }
    for (;;) {
        const int r = c->tls ? mbedtls_ssl_read(&c->ssl, p, cap) : (int)recv(c->fd, (char *)p, (int)cap, 0);
        if (c->tls && (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE)) {
            struct pollfd pf = {c->fd, POLLIN, 0};
            if (ap_poll(&pf, 1, wait_ms) <= 0) return 0;
            continue;
        }
        if (c->tls && r == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET) continue;   /* (TLS 1.3's tickets: nothing for us) */
        return r > 0 ? r : -1;
    }
}

/* ---- the websocket (RFC 6455): its upgrade, and its frames (ours masked, as a client's must be) ---- */
static mbedtls_ctr_drbg_context *ws_rng;   /* (the connection's: our frames' masks) */
static int ws_frame(Conn *c, mbedtls_ctr_drbg_context *rng, int op, const uint8_t *p, size_t n);
static void says_send(Conn *c);
static int my_slot;   /* (Connected's slot: the items' names are of its game) */
static int ws_deflate;   /* (the server took permessage-deflate: its messages may come compressed, each one alone) */
static uint8_t inbuf[16384];
static size_t in_at, in_n;   /* (bytes read and not taken yet: inbuf[in_at..in_n]) */

/* n bytes into out, waiting while the connection lives and is wanted: 1 got, 0 not */
static int take(Conn *c, uint8_t *out, size_t n) {
    while (n) {
        if (in_at == in_n) {
            int r;
            do {
                r = io_recv(c, inbuf, sizeof inbuf, 200);
                if (r == 0) says_send(c);   /* (while it waits: what the Console typed) */
            } while (r == 0 && InterlockedCompareExchange(&ap_want, 1, 1));
            if (r <= 0) return 0;
            in_at = 0, in_n = (size_t)r;
        }
        size_t k = in_n - in_at < n ? in_n - in_at : n;
        memcpy(out, inbuf + in_at, k), in_at += k, out += k, n -= k;
    }
    return 1;
}

static int ws_frame(Conn *c, mbedtls_ctr_drbg_context *rng, int op, const uint8_t *p, size_t n) {
    uint8_t head[14], mask[4];
    size_t h = 0;
    head[h++] = (uint8_t)(0x80 | op);
    if (n < 126) head[h++] = (uint8_t)(0x80 | n);
    else if (n < 65536) head[h++] = 0x80 | 126, head[h++] = (uint8_t)(n >> 8), head[h++] = (uint8_t)n;
    else {
        head[h++] = 0x80 | 127;
        for (int i = 7; i >= 0; i--) head[h++] = (uint8_t)((uint64_t)n >> (8 * i));
    }
    mbedtls_ctr_drbg_random(rng, mask, 4);
    memcpy(head + h, mask, 4), h += 4;
    uint8_t *body = (uint8_t *)malloc(n ? n : 1);
    if (!body) return 0;
    for (size_t i = 0; i < n; i++) body[i] = p[i] ^ mask[i & 3];
    const int ok = io_send(c, head, h) && io_send(c, body, n);
    free(body);
    return ok;
}

/* the next whole message (its fragments joined; a ping answered, a pong passed over): *out malloc'd, NUL-ended, its
   length; -1 the connection ended (or closed) */
static long ws_message(Conn *c, mbedtls_ctr_drbg_context *rng, char **out) {
    char *msg = NULL;
    size_t len = 0;
    int packed = 0;   /* (the message's first frame had RSV1: it is compressed, permessage-deflate) */
    for (;;) {
        uint8_t h[2], ext[8];
        if (!take(c, h, 2)) break;
        const int fin = h[0] & 0x80, op = h[0] & 0x0f;
        if ((op == 0x1 || op == 0x2) && (h[0] & 0x40)) packed = ws_deflate;
        uint64_t n = h[1] & 0x7f;
        if (n == 126) {
            if (!take(c, ext, 2)) break;
            n = (uint64_t)ext[0] << 8 | ext[1];
        } else if (n == 127) {
            if (!take(c, ext, 8)) break;
            n = 0;
            for (int i = 0; i < 8; i++) n = n << 8 | ext[i];
        }
        uint8_t mask[4] = {0, 0, 0, 0};
        if ((h[1] & 0x80) && !take(c, mask, 4)) break;
        if (n > AP_MOST || len + n > AP_MOST) {
            hos_log("archipelago: a message of %llu bytes, more than we take", (unsigned long long)(len + n));
            break;
        }
        uint8_t *body = (uint8_t *)malloc((size_t)n + 1);
        if (!body || !take(c, body, (size_t)n)) {
            free(body);
            break;
        }
        for (size_t i = 0; (h[1] & 0x80) && i < n; i++) body[i] ^= mask[i & 3];
        if (op == 0x8) {   /* (close: answered, and the end) */
            ws_frame(c, rng, 0x8, body, n >= 2 ? 2 : 0);
            free(body);
            break;
        }
        if (op == 0x9) {   /* (ping: pong with its bytes) */
            const int ok = ws_frame(c, rng, 0xA, body, (size_t)n);
            free(body);
            if (!ok) break;
            continue;
        }
        if (op == 0xA) {
            free(body);
            continue;
        }
        char *grown = (char *)realloc(msg, len + (size_t)n + 1);
        if (!grown) {
            free(body);
            break;
        }
        msg = grown, memcpy(msg + len, body, (size_t)n), len += (size_t)n, msg[len] = 0;
        free(body);
        if (fin && packed) {   /* (raw deflate, its flush's tail taken off by the server: put back, and a last empty block to end it) */
            char *whole = (char *)realloc(msg, len + 7);
            if (!whole) break;
            msg = whole, memcpy(msg + len, "\x00\x00\xff\xff\x03\x00", 6);
            int plain_n = 0;
            char *plain = stbi_zlib_decode_noheader_malloc(msg, (int)len + 6, &plain_n);
            free(msg), msg = NULL;
            if (!plain || plain_n < 0 || plain_n > AP_MOST) {
                hos_log("archipelago: a compressed message (%zu bytes) did not inflate", len);
                free(plain);
                return -1;
            }
            char *text = (char *)realloc(plain, (size_t)plain_n + 1);
            if (!text) {
                free(plain);
                return -1;
            }
            text[plain_n] = 0;
            *out = text;
            return (long)plain_n;
        }
        if (fin) {
            *out = msg;
            return (long)len;
        }
    }
    free(msg);
    return -1;
}

/* the HTTP upgrade to a websocket, its answer's Sec-WebSocket-Accept checked: 1 upgraded */
static int ws_upgrade(Conn *c, mbedtls_ctr_drbg_context *rng, const char *host, const char *port) {
    uint8_t nonce[16];
    unsigned char key[32], want[64], sha[20];
    size_t kn = 0, wn = 0;
    mbedtls_ctr_drbg_random(rng, nonce, sizeof nonce);
    mbedtls_base64_encode(key, sizeof key, &kn, nonce, sizeof nonce);
    key[kn] = 0;
    char req[640];
    const int rn = snprintf(req, sizeof req,
                            "GET / HTTP/1.1\r\nHost: %s:%s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: %s\r\n"
                            "Sec-WebSocket-Version: 13\r\nSec-WebSocket-Extensions: permessage-deflate; client_no_context_takeover; "
                            "server_no_context_takeover\r\nUser-Agent: Triforce\r\n\r\n", host, port, (const char *)key);
    if (rn <= 0 || rn >= (int)sizeof req || !io_send(c, (const uint8_t *)req, (size_t)rn)) return 0;
    char resp[4096];
    size_t got = 0;
    in_at = in_n = 0;
    while (got + 1 < sizeof resp) {   /* (a byte at a time to the head's end: what follows is the first frame) */
        if (!take(c, (uint8_t *)resp + got, 1)) return 0;
        got++, resp[got] = 0;
        if (got >= 4 && !memcmp(resp + got - 4, "\r\n\r\n", 4)) break;
    }
    if (strncmp(resp, "HTTP/1.1 101", 12)) {
        resp[strcspn(resp, "\r\n")] = 0;
        hos_log("archipelago: the server did not take the websocket: %s", resp);
        return 0;
    }
    char cat[96];
    snprintf(cat, sizeof cat, "%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11", (const char *)key);
    mbedtls_sha1((const unsigned char *)cat, strlen(cat), sha);
    mbedtls_base64_encode(want, sizeof want, &wn, sha, sizeof sha);
    want[wn] = 0;
    for (char *l = resp; *l; l++) *l = (char)(*l >= 'A' && *l <= 'Z' ? *l + 32 : *l);   /* (its header names in any case) */
    {   /* (permessage-deflate taken: only without the server's context kept between messages, each one inflated alone) */
        const char *ext = strstr(resp, "sec-websocket-extensions:");
        ws_deflate = 0;
        if (ext) {
            char line[256];
            snprintf(line, sizeof line, "%s", ext);
            line[strcspn(line, "\r\n")] = 0;
            if (strstr(line, "permessage-deflate")) {
                if (!strstr(line, "server_no_context_takeover")) {
                    hos_log("archipelago: the server's compression keeps its context between messages: not taken (%s)", line);
                    return 0;
                }
                ws_deflate = 1;
            }
        }
    }
    const char *acc = strstr(resp, "sec-websocket-accept:");
    if (!acc) return 0;
    acc += 21;
    while (*acc == ' ') acc++;
    char lower[64];
    for (size_t i = 0; i <= wn; i++) lower[i] = (char)(want[i] >= 'A' && want[i] <= 'Z' ? want[i] + 32 : want[i]);
    return !strncmp(acc, lower, wn);
}

/* ---- JSON written back as OOTRR reads it: cJSON prints a large whole number in exponent form (a location's id, 4407790333565980,
   as 4.40779033356598e+15), which OOTRR's patch reader does not take as a number; here each whole number is its digits ---- */
typedef struct {
    char *p;
    size_t n, cap;
    int bad;
} JBuf;
static void jput(JBuf *b, const char *t, size_t n) {
    if (b->bad) return;
    if (b->n + n + 1 > b->cap) {
        size_t c = b->cap ? b->cap : 4096;
        while (b->n + n + 1 > c) c *= 2;
        char *g = (char *)realloc(b->p, c);
        if (!g) {
            b->bad = 1;
            return;
        }
        b->p = g, b->cap = c;
    }
    memcpy(b->p + b->n, t, n), b->n += n, b->p[b->n] = 0;
}
static void jstr(JBuf *b, const char *s) {
    jput(b, "\"", 1);
    for (const unsigned char *c = (const unsigned char *)s; *c; c++) {
        char e[8];
        if (*c == '"' || *c == '\\') e[0] = '\\', e[1] = (char)*c, jput(b, e, 2);
        else if (*c < 0x20) snprintf(e, sizeof e, "\\u%04x", *c), jput(b, e, 6);
        else jput(b, (const char *)c, 1);
    }
    jput(b, "\"", 1);
}
static void jval(JBuf *b, const cJSON *v) {
    char t[40];
    if (cJSON_IsObject(v) || cJSON_IsArray(v)) {
        const int obj = cJSON_IsObject(v);
        jput(b, obj ? "{" : "[", 1);
        const cJSON *e;
        int k = 0;
        cJSON_ArrayForEach(e, v) {
            if (k++) jput(b, ",", 1);
            if (obj) jstr(b, e->string ? e->string : ""), jput(b, ":", 1);
            jval(b, e);
        }
        jput(b, obj ? "}" : "]", 1);
    } else if (cJSON_IsString(v)) jstr(b, v->valuestring);
    else if (cJSON_IsNumber(v)) {
        const double d = v->valuedouble;
        if (d == (double)(long long)d && d > -9007199254740992.0 && d < 9007199254740992.0) snprintf(t, sizeof t, "%lld", (long long)d);
        else snprintf(t, sizeof t, "%.17g", d);
        jput(b, t, strlen(t));
    } else if (cJSON_IsTrue(v)) jput(b, "true", 4);
    else if (cJSON_IsFalse(v)) jput(b, "false", 5);
    else jput(b, "null", 4);
}
/* v as JSON text (malloc'd; NULL when out of memory) */
static char *json_exact(const cJSON *v) {
    JBuf b = {NULL, 0, 0, 0};
    jval(&b, v);
    if (b.bad) free(b.p), b.p = NULL;
    return b.p;
}

/* ---- connected again by itself: archipelago_connected.txt beside the game, 1 from a room's letting us in until Disconnect ---- */
static int flag_path(char *out, size_t cap) {
    char game[MAX_PATH];
    if (!hos_game_path_a(game, MAX_PATH)) return 0;
    char *s = strrchr(game, '\\') > strrchr(game, '/') ? strrchr(game, '\\') : strrchr(game, '/');
    if (!s) return 0;
    s[1] = 0;
    return snprintf(out, cap, "%sarchipelago_connected.txt", game) < (int)cap;
}
static void flag_set(int on) {
    char p[MAX_PATH + 32];
    if (!flag_path(p, sizeof p)) return;
    FILE *f = fopen(p, "wb");
    if (f) fprintf(f, "%d\n", on), fclose(f);
}
static int flag_on(void) {
    char p[MAX_PATH + 32], t[8] = "";
    FILE *f = flag_path(p, sizeof p) ? fopen(p, "rb") : NULL;
    if (!f) return 0;
    if (!fgets(t, sizeof t, f)) t[0] = 0;
    fclose(f);
    return t[0] == '1';
}

/* ---- Archipelago ---- */
static void say_state(int st) {
    InterlockedExchange(&ap_state, st);
}

static void read_fields(char *host, size_t hcap, char *port, size_t pcap, char *slot, size_t scap, char *pass, size_t wcap, int *scheme) {
    char path[MAX_PATH + 64], game[MAX_PATH], line[512];
    host[0] = port[0] = slot[0] = pass[0] = 0, *scheme = 0;
    if (!hos_game_path_a(game, MAX_PATH)) return;
    char *s = strrchr(game, '\\') > strrchr(game, '/') ? strrchr(game, '\\') : strrchr(game, '/');
    if (!s) return;
    s[1] = 0;
    snprintf(path, sizeof path, "%sconnectors_options.ini", game);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, "ap_ip=", 6)) snprintf(host, hcap, "%s", line + 6);
        else if (!strncmp(line, "ap_port=", 8)) snprintf(port, pcap, "%s", line + 8);
        else if (!strncmp(line, "ap_player=", 10)) snprintf(slot, scap, "%s", line + 10);
        else if (!strncmp(line, "ap_password=", 12)) snprintf(pass, wcap, "%s", line + 12);
    }
    fclose(f);
    if (!host[0]) snprintf(host, hcap, "archipelago.gg");   /* (the page's Host left empty: the public server) */
    while (*host == ' ') memmove(host, host + 1, strlen(host));
    if (!strncmp(host, "wss://", 6)) *scheme = 2, memmove(host, host + 6, strlen(host + 6) + 1);
    else if (!strncmp(host, "ws://", 5)) *scheme = 1, memmove(host, host + 5, strlen(host + 5) + 1);
    char *colon = strrchr(host, ':');   /* ("archipelago.gg:38281" in the address: its port, unless the Port row has one) */
    if (colon && !strchr(colon, ']') && strchr(host, ':') == colon) {
        if (!port[0]) snprintf(port, pcap, "%s", colon + 1);
        *colon = 0;
    }
    char *slash = strchr(host, '/');
    if (slash) *slash = 0;
    if (!port[0]) snprintf(port, pcap, "38281");
}

/* Connect's command for the slot, as RoomInfo's server takes it (its version said back) */
static char *connect_cmd(const cJSON *room, const char *slot, const char *pass, mbedtls_ctr_drbg_context *rng) {
    uint8_t u[16];
    char uuid[33];
    mbedtls_ctr_drbg_random(rng, u, sizeof u);
    for (int i = 0; i < 16; i++) snprintf(uuid + 2 * i, 3, "%02x", u[i]);
    cJSON *list = cJSON_CreateArray(), *cmd = cJSON_CreateObject();
    cJSON_AddStringToObject(cmd, "cmd", "Connect");
    cJSON_AddStringToObject(cmd, "password", pass);
    cJSON_AddStringToObject(cmd, "game", "Ocarina of Time NX2");   /* (our apworld's game: Triforce's own, beside the official OOTRR world) */
    cJSON_AddStringToObject(cmd, "name", slot);
    cJSON_AddStringToObject(cmd, "uuid", uuid);
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(room, "version");
    cJSON *ver = v ? cJSON_Duplicate(v, 1) : cJSON_CreateObject();
    if (!v) cJSON_AddNumberToObject(ver, "major", 0), cJSON_AddNumberToObject(ver, "minor", 6), cJSON_AddNumberToObject(ver, "build", 0);
    if (!cJSON_GetObjectItemCaseSensitive(ver, "class")) cJSON_AddStringToObject(ver, "class", "Version");
    cJSON_AddItemToObject(cmd, "version", ver);
    cJSON_AddNumberToObject(cmd, "items_handling", 5);   /* (others' items, and our own given back after a reconnect: OOTRR's 0b101) */
    cJSON_AddItemToObject(cmd, "tags", cJSON_CreateArray());
    cJSON_AddBoolToObject(cmd, "slot_data", 1);
    cJSON_AddItemToArray(list, cmd);
    char *text = cJSON_PrintUnformatted(list);
    cJSON_Delete(list);
    return text;
}

static int refused_state(const cJSON *args) {
    const cJSON *errs = cJSON_GetObjectItemCaseSensitive(args, "errors"), *e;
    int st = HOS_AP_REFUSED;
    cJSON_ArrayForEach(e, errs) {
        if (!cJSON_IsString(e)) continue;
        hos_log("archipelago: refused: %s", e->valuestring);
        if (!strcmp(e->valuestring, "InvalidSlot")) st = HOS_AP_NO_SLOT;
        else if (!strcmp(e->valuestring, "InvalidGame")) st = HOS_AP_WRONG_GAME;
        else if (!strcmp(e->valuestring, "InvalidPassword")) st = HOS_AP_PASSWORD;
        else if (!strcmp(e->valuestring, "IncompatibleVersion")) st = HOS_AP_VERSION;
    }
    return st;
}

/* ---- the room's names: its players (Connected's players and slot_info) and its games' items and locations (DataPackage) ---- */
static cJSON *players, *slots, *names;   /* (the network thread's alone) */

static void names_reset(void) {
    cJSON_Delete(players), cJSON_Delete(slots), cJSON_Delete(names);
    players = slots = NULL, names = cJSON_CreateObject();
}
static const char *player_name(int slot) {
    const cJSON *p;
    cJSON_ArrayForEach(p, players) {
        const cJSON *n = cJSON_GetObjectItemCaseSensitive(p, "slot"), *a = cJSON_GetObjectItemCaseSensitive(p, "alias");
        if (cJSON_IsNumber(n) && n->valueint == slot && cJSON_IsString(a)) return a->valuestring;
    }
    return NULL;
}
static const char *slot_game(int slot) {
    char k[16];
    snprintf(k, sizeof k, "%d", slot);
    const cJSON *g = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(slots, k), "game");
    return cJSON_IsString(g) ? g->valuestring : NULL;
}
/* an item's or a location's name in a slot's game ('i' items, 'l' locations), from its id's text; NULL not known */
static const char *id_name(int slot, char kind, const char *id) {
    const char *game = slot_game(slot);
    const cJSON *g = game ? cJSON_GetObjectItemCaseSensitive(names, game) : NULL;
    const cJSON *n = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(g, kind == 'i' ? "i" : "l"), id);
    return cJSON_IsString(n) ? n->valuestring : NULL;
}
/* DataPackage's games: each one's names by id, kept */
static void take_data_package(const cJSON *cmd) {
    const cJSON *games = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(cmd, "data"), "games"), *g;
    int n = 0;
    cJSON_ArrayForEach(g, games) {
        cJSON *both = cJSON_CreateObject(), *items = cJSON_AddObjectToObject(both, "i"), *locs = cJSON_AddObjectToObject(both, "l");
        const cJSON *e;
        char k[32];
        cJSON_ArrayForEach(e, cJSON_GetObjectItemCaseSensitive(g, "item_name_to_id"))
            if (cJSON_IsNumber(e)) snprintf(k, sizeof k, "%.0f", e->valuedouble), cJSON_AddStringToObject(items, k, e->string);
        cJSON_ArrayForEach(e, cJSON_GetObjectItemCaseSensitive(g, "location_name_to_id"))
            if (cJSON_IsNumber(e)) snprintf(k, sizeof k, "%.0f", e->valuedouble), cJSON_AddStringToObject(locs, k, e->string);
        cJSON_DeleteItemFromObjectCaseSensitive(names, g->string);
        cJSON_AddItemToObject(names, g->string, both);
        n++;
    }
    hos_log("archipelago: the room's names: %d games", n);
}
/* a PrintJSON's parts as a line: each id named (a player's alias, an item's or a location's name in its player's game) */
static void print_json(const cJSON *cmd) {
    char line[AP_LINE];
    size_t at = 0;
    const cJSON *part;
    line[0] = 0;
    cJSON_ArrayForEach(part, cJSON_GetObjectItemCaseSensitive(cmd, "data")) {
        const cJSON *t = cJSON_GetObjectItemCaseSensitive(part, "text"), *ty = cJSON_GetObjectItemCaseSensitive(part, "type"),
                    *pl = cJSON_GetObjectItemCaseSensitive(part, "player");
        if (!cJSON_IsString(t)) continue;
        const char *type = cJSON_IsString(ty) ? ty->valuestring : "text", *shown = t->valuestring;
        const int owner = cJSON_IsNumber(pl) ? pl->valueint : 0;
        if (!strcmp(type, "player_id")) shown = player_name(atoi(t->valuestring)) ? player_name(atoi(t->valuestring)) : t->valuestring;
        else if (!strcmp(type, "item_id")) shown = id_name(owner, 'i', t->valuestring) ? id_name(owner, 'i', t->valuestring) : t->valuestring;
        else if (!strcmp(type, "location_id")) shown = id_name(owner, 'l', t->valuestring) ? id_name(owner, 'l', t->valuestring) : t->valuestring;
        if (at < sizeof line) at += (size_t)snprintf(line + at, sizeof line - at, "%s", shown);
    }
    if (line[0]) ap_note("%s", line);
    /* (one of ours found for another player: a notice too, "Sent <item> to <player>") */
    const cJSON *ty = cJSON_GetObjectItemCaseSensitive(cmd, "type"), *it = cJSON_GetObjectItemCaseSensitive(cmd, "item"),
                *to = cJSON_GetObjectItemCaseSensitive(cmd, "receiving");
    const cJSON *from = cJSON_GetObjectItemCaseSensitive(it, "player"), *id = cJSON_GetObjectItemCaseSensitive(it, "item");
    if (cJSON_IsString(ty) && !strcmp(ty->valuestring, "ItemSend") && cJSON_IsNumber(from) && cJSON_IsNumber(to) && cJSON_IsNumber(id) &&
        my_slot && from->valueint == my_slot && to->valueint != my_slot) {
        char k[32], t[AP_LINE];
        snprintf(k, sizeof k, "%.0f", id->valuedouble);
        const char *what = id_name(to->valueint, 'i', k), *who = player_name(to->valueint);
        snprintf(t, sizeof t, "Sent %s to %s", what ? what : "an item", who ? who : "another player");
        ap_toast(t);
    }
}

static void send_cmd(Conn *c, cJSON *cmd) {   /* (one command, sent and freed) */
    cJSON *list = cJSON_CreateArray();
    cJSON_AddItemToArray(list, cmd);
    char *out = json_exact(list);
    cJSON_Delete(list);
    if (out && ws_rng) ws_frame(c, ws_rng, 0x1, (const uint8_t *)out, strlen(out));
    free(out);
}

/* what the game found (host/ap_game.c): its checks as LocationChecks, the goal as StatusUpdate; and each item it took, told */
static void death_send(Conn *c) {
    if (InterlockedExchange(&death_tags_due, 0)) {   /* (the room's DeathLink tag, on or off: ConnectUpdate) */
        cJSON *cmd = cJSON_CreateObject(), *tags = cJSON_AddArrayToObject(cmd, "tags");
        cJSON_AddStringToObject(cmd, "cmd", "ConnectUpdate");
        if (hos_ap_game_death_link_on()) cJSON_AddItemToArray(tags, cJSON_CreateString("DeathLink"));
        send_cmd(c, cmd);
    }
    if (!hos_ap_game_death_take()) return;
    char who[AP_TEXT], cause[AP_LINE];
    AcquireSRWLockExclusive(&ap_lock);
    snprintf(who, sizeof who, "%s", slot_seen);
    ReleaseSRWLockExclusive(&ap_lock);
    snprintf(cause, sizeof cause, "%s died.", who);
    cJSON *cmd = cJSON_CreateObject(), *tags = cJSON_AddArrayToObject(cmd, "tags"), *data = cJSON_AddObjectToObject(cmd, "data");
    cJSON_AddStringToObject(cmd, "cmd", "Bounce");
    cJSON_AddItemToArray(tags, cJSON_CreateString("DeathLink"));
    cJSON_AddNumberToObject(data, "time", (double)time(NULL));
    cJSON_AddStringToObject(data, "source", who);
    cJSON_AddStringToObject(data, "cause", cause);
    send_cmd(c, cmd);
    ap_note("Death Link: your death was sent to the room.");
}

static void game_send(Conn *c) {
    death_send(c);
    int64_t ids[256];
    int goal = 0, n;
    while ((n = hos_ap_game_take(ids, 256, &goal)) > 0 || goal) {
        if (n > 0) {
            cJSON *cmd = cJSON_CreateObject(), *arr = cJSON_AddArrayToObject(cmd, "locations");
            cJSON_AddStringToObject(cmd, "cmd", "LocationChecks");
            for (int i = 0; i < n; i++) cJSON_AddItemToArray(arr, cJSON_CreateNumber((double)ids[i]));
            send_cmd(c, cmd);
            hos_log("archipelago: %d checks sent", n);
        }
        if (goal) {
            cJSON *cmd = cJSON_CreateObject();
            cJSON_AddStringToObject(cmd, "cmd", "StatusUpdate");
            cJSON_AddNumberToObject(cmd, "status", 30);   /* (ClientStatus.CLIENT_GOAL) */
            send_cmd(c, cmd);
            ap_note("Your goal is complete: the room is told.");
            goal = 0;
        }
        if (n < 256) break;
    }
    int64_t item;
    int from;
    while (hos_ap_game_got(&item, &from)) {
        char k[32], t[AP_LINE];
        snprintf(k, sizeof k, "%lld", (long long)item);
        const char *what = id_name(my_slot, 'i', k), *who = from == -2 ? "your starting items" : from == -1 ? "the server"
                                                                 : player_name(from) ? player_name(from) : "another player";
        snprintf(t, sizeof t, "Received %s from %s", what ? what : "an item", who);
        ap_note("%s", t);
        ap_toast(t);
    }
}

/* an entry's item and sender as words, for the Console */
static void entry_words(int i, char *out, size_t cap) {
    int64_t item;
    int from, skipped;
    if (!hos_ap_game_entry(i, &item, &from, &skipped)) {
        snprintf(out, cap, "?");
        return;
    }
    char k[32];
    snprintf(k, sizeof k, "%lld", (long long)item);
    const char *what = id_name(my_slot, 'i', k), *who = from == -2 ? "your starting items" : from == -1 ? "the server"
                                                     : player_name(from) ? player_name(from) : "another player";
    snprintf(out, cap, "%s from %s%s", what ? what : "an item", who, skipped ? " (skipped)" : "");
}

/* a Console line begun with '/': the game's own recovery commands, answered in the log; 1 when it was one */
static int console_command(const char *t) {
    if (t[0] != '/') return 0;
    char cmd[32] = "", arg[32] = "";
    sscanf(t + 1, "%31s %31s", cmd, arg);
    for (char *p = cmd; *p; p++) *p = (char)(*p >= 'A' && *p <= 'Z' ? *p + 32 : *p);
    const int n = arg[0] ? atoi(arg) : 0;
    char line[AP_LINE];
    int idx[64];
    if (!hos_ap_game_on() && strcmp(cmd, "help")) {
        ap_note("No room's slot to work on: connect to the room first.");
        return 1;
    }
    if (!strcmp(cmd, "queue") || !strcmp(cmd, "items")) {
        int skipped = 0;
        const int w = hos_ap_game_waiting(idx, 64, &skipped);
        if (!w) ap_note("No items are waiting.");
        else {
            ap_note("%d items are waiting%s%s:", w, skipped ? ", some skipped" : "", hos_ap_game_paused() ? " (items are paused: /resume)" : "");
            for (int k = 0; k < w && k < 10; k++) entry_words(idx[k], line, sizeof line), ap_note("  %d. %s", k + 1, line);
            if (w > 10) ap_note("  ...and %d more.", w - 10);
        }
    } else if (!strcmp(cmd, "pause")) {
        hos_ap_game_pause(1), ap_note("Items are paused: checks are still sent. Type /resume to get them.");
    } else if (!strcmp(cmd, "resume")) {
        hos_ap_game_pause(0), ap_note("Items are handed over again.");
    } else if (!strcmp(cmd, "skip")) {
        int pick = -1;
        if (n > 0) {
            const int w = hos_ap_game_waiting(idx, 64, NULL);
            pick = n <= w && n <= 64 ? idx[n - 1] : -2;
        }
        const int got = pick == -2 ? -1 : hos_ap_game_skip(pick);
        if (got < 0) ap_note(n ? "No waiting item %d (type /queue to see them)." : "No item to skip.", n);
        else entry_words(got, line, sizeof line), ap_note("Skipped: %s. Type /unskip to get it again.", line);
    } else if (!strcmp(cmd, "unskip")) {
        const int u = hos_ap_game_unskip();
        ap_note(u ? "%d skipped items are offered again." : "No item is skipped.", u);
    } else if (!strcmp(cmd, "resend")) {
        const int h = hos_ap_game_had(idx, 10);
        if (!n) {
            if (!h) ap_note("This save has received no items yet.");
            else {
                ap_note("The last items this save received (/resend 2 hands the 2nd over again):");
                for (int k = 0; k < h; k++) entry_words(idx[k], line, sizeof line), ap_note("  %d. %s", k + 1, line);
            }
        } else if (n > h || !hos_ap_game_resend(idx[n - 1])) ap_note("No received item %d (type /resend to see them).", n);
        else entry_words(idx[n - 1], line, sizeof line), ap_note("Handing over again: %s.", line);
    } else if (!strcmp(cmd, "deathlink")) {
        const int on = !strcmp(arg, "on") ? 1 : !strcmp(arg, "off") ? 0 : !hos_ap_game_death_link_on();
        hos_ap_game_death_link(on), InterlockedExchange(&death_tags_due, 1);
        ap_note(on ? "Death Link is on for this session: deaths in the room reach you, and yours reach them."
                   : "Death Link is off for this session.");
    } else if (!strcmp(cmd, "link")) {
        const int keep = !strcmp(arg, "keep");
        if (arg[0] && !keep) ap_note("/link, or /link keep.");
        else if (hos_ap_game_link(keep)) ap_note(keep ? "Linking this save, the items sent so far counted as had..." : "Linking this save...");
    } else {
        if (strcmp(cmd, "help")) ap_note("Not a command: %s", t);
        ap_note("The game's commands: /queue (waiting items), /pause and /resume (items), /skip [n] and /unskip (an item that "
                "crashes), /resend [n] (an item again), /link [keep] (a save not started on this file), /deathlink [on|off]. Other lines go to the room "
                "(!hint, !help...).");
    }
    return 1;
}

/* the Console's lines, each as Say (the server: chat, or a command such as !hint), or one of the game's own ('/') */
static void says_send(Conn *c) {
    game_send(c);
    for (;;) {
        char t[AP_LINE];
        AcquireSRWLockExclusive(&log_lock);
        const int any = say_r != say_w;
        if (any) snprintf(t, sizeof t, "%s", says[say_r % AP_SAYS]), say_r++;
        ReleaseSRWLockExclusive(&log_lock);
        if (!any || !ws_rng) return;
        if (console_command(t)) continue;
        cJSON *list = cJSON_CreateArray(), *cmd = cJSON_CreateObject();
        cJSON_AddStringToObject(cmd, "cmd", "Say");
        cJSON_AddStringToObject(cmd, "text", t);
        cJSON_AddItemToArray(list, cmd);
        char *out = cJSON_PrintUnformatted(list);
        cJSON_Delete(list);
        if (out) ws_frame(c, ws_rng, 0x1, (const uint8_t *)out, strlen(out));
        free(out);
    }
}

static DWORD WINAPI ap_main(void *unused) {
    (void)unused;
    char host[AP_TEXT], port[32], slot[AP_TEXT], pw[AP_TEXT];
    int scheme;
    read_fields(host, sizeof host, port, sizeof port, slot, sizeof slot, pw, sizeof pw, &scheme);
    if (!slot[0]) {
        hos_log("archipelago: no slot's name (the page's Player)");
        ap_note("Set your Player (Multiworld Settings) first: it is your slot's name in the room.");
        say_state(HOS_AP_NO_FIELDS);
        InterlockedExchange(&ap_running, 0);
        return 0;
    }
    say_state(HOS_AP_CONNECTING);
    Conn c;
    memset(&c, 0, sizeof c);
    c.fd = AP_BAD;
    int ended = HOS_AP_UNREACHABLE;
    mbedtls_ctr_drbg_context rng;
    mbedtls_entropy_context rng_e;
    mbedtls_ctr_drbg_init(&rng), mbedtls_entropy_init(&rng_e);
    const int rng_ok = !mbedtls_ctr_drbg_seed(&rng, mbedtls_entropy_func, &rng_e, (const unsigned char *)"triforce-ap-ws", 14);
    ws_rng = rng_ok ? &rng : NULL;
    names_reset();
    ap_note("Connecting to %s:%s as %s...", host, port, slot);
    for (int pass = scheme == 1 ? 1 : 0; rng_ok && pass < 2 && InterlockedCompareExchange(&ap_want, 1, 1); pass++) {
        if (pass == 1 && scheme == 2) break;
        c.fd = dial(host, port);
        if (c.fd == AP_BAD) {
            hos_log("archipelago: %s:%s did not answer", host, port);
            ended = HOS_AP_UNREACHABLE;
            break;
        }
        const char *why = "";
        if (pass == 0 && !tls_start(&c, host, &why)) {
            conn_end(&c);
            if (!strcmp(why, "cert") || !strcmp(why, "roots")) {
                ended = HOS_AP_UNTRUSTED;
                break;
            }
            continue;   /* (no TLS there: ws:// next) */
        }
        if (!ws_upgrade(&c, &rng, host, port)) {
            conn_end(&c);
            ended = HOS_AP_UNREACHABLE;
            continue;
        }
        hos_log("archipelago: connected to %s://%s:%s as the slot \"%s\"%s", c.tls ? "wss" : "ws", host, port, slot,
                ws_deflate ? " (its messages compressed)" : "");
        ap_note("Reached the server (%s).", c.tls ? "secure" : "not secure: a room on this network");
        ended = HOS_AP_LOST;
        for (;;) {
            char *msg = NULL;
            const long n = ws_message(&c, &rng, &msg);
            if (n < 0) break;
            cJSON *list = cJSON_ParseWithLength(msg, (size_t)n), *cmd;
            if (!list) hos_log("archipelago: a message that is not JSON (%ld bytes)", n);
            cJSON_ArrayForEach(cmd, list) {
                const cJSON *name = cJSON_GetObjectItemCaseSensitive(cmd, "cmd");
                if (!cJSON_IsString(name)) continue;
                if (!strcmp(name->valuestring, "RoomInfo")) {
                    const cJSON *seed = cJSON_GetObjectItemCaseSensitive(cmd, "seed_name");
                    hos_log("archipelago: the room's seed %s: Connect as \"%s\"", cJSON_IsString(seed) ? seed->valuestring : "?", slot);
                    const cJSON *needs = cJSON_GetObjectItemCaseSensitive(cmd, "password");
                    if (cJSON_IsTrue(needs) && !pw[0]) ap_note("This room has a password: set it under Archipelago > Password.");
                    char *ask = connect_cmd(cmd, slot, pw, &rng);
                    if (!ask || !ws_frame(&c, &rng, 0x1, (const uint8_t *)ask, strlen(ask))) hos_log("archipelago: Connect could not be sent");
                    free(ask);
                } else if (!strcmp(name->valuestring, "Connected")) {
                    const cJSON *sd = cJSON_GetObjectItemCaseSensitive(cmd, "slot_data");
                    const cJSON *patch = cJSON_GetObjectItemCaseSensitive(sd, "patch"), *num = cJSON_GetObjectItemCaseSensitive(cmd, "slot");
                    char *text = sd ? cJSON_PrintUnformatted(sd) : NULL;
                    hos_log("archipelago: connected as slot %d \"%s\": its slot data %zu bytes, %s", cJSON_IsNumber(num) ? num->valueint : -1, slot,
                            text ? strlen(text) : (size_t)0, patch ? "its patch in it" : "no patch in it (another apworld than this game's)");
                    AcquireSRWLockExclusive(&ap_lock);
                    free(slot_data), slot_data = text, snprintf(slot_seen, sizeof slot_seen, "%s", slot);
                    ReleaseSRWLockExclusive(&ap_lock);
                    say_state(patch ? HOS_AP_CONNECTED : HOS_AP_NO_PATCH);
                    cJSON_Delete(players), cJSON_Delete(slots);
                    players = cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(cmd, "players"), 1);
                    slots = cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(cmd, "slot_info"), 1);
                    ap_note(patch ? "Connected as %s." : "Connected as %s, but this slot is not a Triforce one: its game cannot be played here.", slot);
                    if (patch) flag_set(1);   /* (a start on the room's file connects again by itself) */
                    if (patch) {   /* (Death Link: the room's setting for this slot) */
                        const int dl = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(sd, "death_link"));
                        hos_ap_game_death_link(dl);
                        if (dl) InterlockedExchange(&death_tags_due, 1), ap_note("Death Link is on in this room.");
                    }
                    my_slot = cJSON_IsNumber(num) ? num->valueint : 0;
                    if (patch) hos_ap_game_room(cJSON_IsString(cJSON_GetObjectItemCaseSensitive(sd, "seed_key"))
                                                    ? cJSON_GetObjectItemCaseSensitive(sd, "seed_key")->valuestring : NULL,
                                                sd, cJSON_GetObjectItemCaseSensitive(cmd, "checked_locations"));
                    if (patch) {   /* (the slot's file: made from its patch when there is none, host/ap_seed.c) */
                        const cJSON *key = cJSON_GetObjectItemCaseSensitive(sd, "seed_key");
                        char *ptext = json_exact(patch);   /* (its ids as digits: OOTRR's reader) */
                        hos_ap_seed_offer(cJSON_IsString(key) ? key->valuestring : NULL, ptext);
                        free(ptext);
                    }
                    {   /* (the games' names, for the log's lines) */
                        cJSON *ask = cJSON_CreateArray(), *gd = cJSON_CreateObject(), *games = cJSON_AddArrayToObject(gd, "games");
                        const cJSON *si;
                        cJSON_AddStringToObject(gd, "cmd", "GetDataPackage");
                        cJSON_ArrayForEach(si, slots) {
                            const cJSON *g = cJSON_GetObjectItemCaseSensitive(si, "game");
                            int dup = 0;
                            const cJSON *have;
                            cJSON_ArrayForEach(have, games) dup |= cJSON_IsString(g) && !strcmp(have->valuestring, g->valuestring);
                            if (cJSON_IsString(g) && !dup) cJSON_AddItemToArray(games, cJSON_CreateString(g->valuestring));
                        }
                        cJSON_AddItemToArray(ask, gd);
                        char *t = cJSON_PrintUnformatted(ask);
                        cJSON_Delete(ask);
                        if (t) ws_frame(&c, &rng, 0x1, (const uint8_t *)t, strlen(t));
                        free(t);
                    }
                } else if (!strcmp(name->valuestring, "ReceivedItems")) {
                    const cJSON *ix = cJSON_GetObjectItemCaseSensitive(cmd, "index");
                    hos_ap_game_items(cJSON_IsNumber(ix) ? ix->valueint : 0, cJSON_GetObjectItemCaseSensitive(cmd, "items"));
                } else if (!strcmp(name->valuestring, "RoomUpdate")) {
                    hos_ap_game_checked(cJSON_GetObjectItemCaseSensitive(cmd, "checked_locations"));
                } else if (!strcmp(name->valuestring, "DataPackage")) {
                    take_data_package(cmd);
                } else if (!strcmp(name->valuestring, "Bounced")) {   /* (Death Link: another player's death) */
                    const cJSON *tags = cJSON_GetObjectItemCaseSensitive(cmd, "tags"), *t, *data = cJSON_GetObjectItemCaseSensitive(cmd, "data");
                    int dl = 0;
                    cJSON_ArrayForEach(t, tags) dl |= cJSON_IsString(t) && !strcmp(t->valuestring, "DeathLink");
                    const cJSON *src = cJSON_GetObjectItemCaseSensitive(data, "source"), *why = cJSON_GetObjectItemCaseSensitive(data, "cause");
                    if (dl && hos_ap_game_death_link_on() && !(cJSON_IsString(src) && !strcmp(src->valuestring, slot))) {
                        char t2[AP_LINE];
                        const char *who = cJSON_IsString(src) ? src->valuestring : "Someone";
                        if (cJSON_IsString(why) && why->valuestring[0]) snprintf(t2, sizeof t2, "Death Link: %s", why->valuestring);
                        else snprintf(t2, sizeof t2, "Death Link: %s died", who);
                        ap_note("%s", t2), ap_toast(t2);
                        hos_ap_game_death_in();
                    }
                } else if (!strcmp(name->valuestring, "PrintJSON")) {
                    print_json(cmd);
                } else if (!strcmp(name->valuestring, "ConnectionRefused")) {
                    ended = refused_state(cmd);
                    ap_note("The room refused %s: %s.", slot, ended == HOS_AP_NO_SLOT ? "no slot of that name" : ended == HOS_AP_WRONG_GAME
                            ? "that slot is not a Triforce one" : ended == HOS_AP_PASSWORD ? "it needs a password" : ended == HOS_AP_VERSION
                            ? "its version" : "see the game's log");
                    InterlockedExchange(&ap_want, 0);
                }
            }
            cJSON_Delete(list);
            free(msg);
            if (!InterlockedCompareExchange(&ap_want, 1, 1)) break;
        }
        if (!InterlockedCompareExchange(&ap_want, 1, 1) && ended == HOS_AP_LOST) ended = HOS_AP_OFF;
        if (c.fd != AP_BAD) ws_frame(&c, &rng, 0x8, (const uint8_t *)"\x03\xe8", 2);
        conn_end(&c);
        break;
    }
    if (!InterlockedCompareExchange(&ap_want, 1, 1) && ended == HOS_AP_UNREACHABLE) ended = HOS_AP_OFF;
    mbedtls_ctr_drbg_free(&rng), mbedtls_entropy_free(&rng_e);
    hos_log("archipelago: disconnected (%d)", ended);
    if (ended == HOS_AP_UNREACHABLE) ap_note("The server at %s:%s did not answer.", host, port);
    else if (ended == HOS_AP_UNTRUSTED) ap_note("The server's certificate is not trusted: not connected.");
    else if (ended == HOS_AP_LOST) ap_note("The connection was lost.");
    else if (ended == HOS_AP_OFF) ap_note("Disconnected.");
    ws_rng = NULL;
    hos_ap_seed_forget();
    hos_ap_game_reset();
    say_state(ended);
    InterlockedExchange(&ap_want, 0);
    InterlockedExchange(&ap_running, 0);
    return 0;
}

/* host/nvn_native.c, at each present: the menu's Connect or Disconnect taken, the state told to it */
void hos_ap_client_frame(void) {
    static LONG told = -1;
    const LONG now = InterlockedCompareExchange(&ap_state, 0, 0);
    if (now != told) told = now, rx_option_set(HOS_OPT_AP_STATE, (int)now);
    int ask = rx_option(HOS_OPT_AP_CONNECT_ASK, 0);
    static int first = 1;
    if (first && hos_save_files_on()) {   /* (once the save files are known: an Archipelago file left connected connects again) */
        first = 0;
        if (!ask && flag_on() && hos_save_files_mode() == SAVE_MODE_AP) {
            hos_log("archipelago: connecting by itself (this Archipelago file was left connected; Disconnect stops that)");
            ap_note("Connecting again by itself: this file was left connected.");
            ask = 1;
        }
    }
    if (ask == 2) InterlockedExchange(&ap_want, 0), flag_set(0);
    if (ask != 1 || InterlockedCompareExchange(&ap_running, 1, 1)) return;
#ifdef _WIN32
    static int wsa;
    if (!wsa) {
        WSADATA d;
        wsa = !WSAStartup(MAKEWORD(2, 2), &d);
    }
#endif
    InterlockedExchange(&ap_want, 1), InterlockedExchange(&ap_running, 1);
    HANDLE t = CreateThread(NULL, 0, ap_main, NULL, 0, NULL);
    if (!t) InterlockedExchange(&ap_running, 0), InterlockedExchange(&ap_want, 0), say_state(HOS_AP_UNREACHABLE);
    else CloseHandle(t);
}

/* the slot's data from the last Connected (JSON, malloc'd: the caller frees it), and its slot's name; NULL none */
char *hos_ap_client_slot_data(char *slot, size_t cap) {
    AcquireSRWLockShared(&ap_lock);
    char *copy = slot_data ? strdup(slot_data) : NULL;
    if (slot && cap) snprintf(slot, cap, "%s", slot_seen);
    ReleaseSRWLockShared(&ap_lock);
    return copy;
}

/* host/ap_seed.c: a line for the Console's log (what became of the room's file) */
void hos_ap_client_note(const char *text) { ap_note("%s", text); }
