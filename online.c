#ifndef _XBOX
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200112L
#endif
#endif
#include "online.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Para compilar SEM rede (so se o SDK realmente nao tiver sockets), defina
   ONLINE_FORCE_NO_NET no projeto. Por padrao a rede fica LIGADA. */
#if defined(ONLINE_FORCE_NO_NET)
   /* sem rede */
#elif defined(_XBOX)
#  define ONLINE_TEM_REDE 1
#elif defined(__has_include)
#  if __has_include(<sys/socket.h>) && __has_include(<netinet/in.h>) && __has_include(<arpa/inet.h>) && \
      __has_include(<sys/select.h>) && __has_include(<fcntl.h>) && __has_include(<unistd.h>) && __has_include(<signal.h>)
#    define ONLINE_TEM_REDE 1
#  endif
#endif

#ifdef ONLINE_TEM_REDE
#ifdef _XBOX
#include <xtl.h>                 /* no XDK o xtl.h ja traz o Winsock */
#define close_socket closesocket
typedef int slen_t;
#define WOULD_BLOCK() (WSAGetLastError() == WSAEWOULDBLOCK)
#define IN_PROGRESS() (WSAGetLastError() == WSAEWOULDBLOCK)
#define MSG_NOSIGNAL 0
#define os_snprintf _snprintf
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#define SOCKET int
#define INVALID_SOCKET (-1)
#define close_socket close
typedef socklen_t slen_t;
#define WOULD_BLOCK() (errno == EAGAIN || errno == EWOULDBLOCK)
#define IN_PROGRESS() (errno == EINPROGRESS)
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#define os_snprintf snprintf
#endif

#ifndef ONLINE_BCAST_ADDR
#define ONLINE_BCAST_ADDR "255.255.255.255"
#endif

#define CONNECT_MS 4000     /* tempo maximo para conectar no host */
#define AUTH_MS 3000        /* tempo maximo esperando o "OK" do host */
#define AUTH_POLLS 600      /* ~10 s a 60 quadros/s para o host receber a senha */
#define DISCOVER_TRIES 3    /* tentativas de achar a sala (1 s cada) */

static void set_nonblocking(int fd)
{
#ifdef _XBOX
    u_long nb = 1; ioctlsocket((SOCKET)fd, FIONBIO, &nb);
#else
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
#endif
}

/* espera o socket ficar legivel (for_write=0) ou gravavel (for_write=1).
   Para escrita tambem acorda em caso de erro de conexao (Windows/Xbox avisa por "except"). */
static int wait_fd(int fd, int for_write, int ms)
{
    fd_set s, e; struct timeval tv;
    FD_ZERO(&s); FD_SET((SOCKET)fd, &s);
    FD_ZERO(&e); FD_SET((SOCKET)fd, &e);
    tv.tv_sec = ms / 1000; tv.tv_usec = (ms % 1000) * 1000;
    return select(fd + 1, for_write ? 0 : &s, for_write ? &s : 0, for_write ? &e : 0, &tv) > 0;
}

static int valid_pass(const char *p)
{
    unsigned i;
    if (!p || strlen(p) != ONLINE_PASS_LEN) return 0;
    for (i = 0; i < ONLINE_PASS_LEN; i++) {
        char c = p[i];
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) return 0;
    }
    return 1;
}

static int send_all(int fd, const char *p, unsigned n)
{
    while (n) {
        int k = send((SOCKET)fd, p, (int)n, MSG_NOSIGNAL);
        if (k > 0) { p += k; n -= (unsigned)k; continue; }
        if (k < 0 && WOULD_BLOCK()) { if (!wait_fd(fd, 1, 2000)) return 0; continue; }
        return 0;
    }
    return 1;
}

/* le uma linha do outro jogador: 1 = linha completa, 0 = sem dados ainda, -1 = erro/fechou */
static int poll_line(Online *o, char *line, unsigned cap)
{
    char c; int n;
    if (o->socket_fd < 0 || !line || cap < 2) return -1;
    for (;;) {
        n = recv((SOCKET)o->socket_fd, &c, 1, 0);
        if (n == 0) return -1;
        if (n < 0) return WOULD_BLOCK() ? 0 : -1;
        if (c == '\r') continue;
        if (c == '\n') {
            unsigned k = o->rx_len; if (k >= cap) k = cap - 1;
            memcpy(line, o->rx, k); line[k] = 0; o->rx_len = 0; return 1;
        }
        if (o->rx_len + 1 < sizeof o->rx) o->rx[o->rx_len++] = c; else return -1;
    }
}

static void drop_peer(Online *o)
{
    if (o->socket_fd >= 0) close_socket((SOCKET)o->socket_fd);
    o->socket_fd = -1; o->rx_len = 0; o->pending = 0;
}

/* tira \r \n do fim e devolve o novo tamanho */
static int trim_end(char *b, int n)
{
    while (n > 0 && (b[n - 1] == '\n' || b[n - 1] == '\r')) n--;
    b[n] = 0;
    return n;
}

int online_init(Online *o)
{
    if (!o) return 0;
    memset(o, 0, sizeof *o); o->socket_fd = -1; o->listen_fd = -1; o->disc_fd = -1;
#ifdef _XBOX
    {
        WSADATA wd; XNetStartupParams xnsp;
        memset(&xnsp, 0, sizeof xnsp);
        xnsp.cfgSizeOfStruct = sizeof xnsp;
        /* Dev kit: sockets comuns com IP. Em console retail e preciso usar a rede segura (XNADDR). */
        xnsp.cfgFlags = XNET_STARTUP_BYPASS_SECURITY;
        if (XNetStartup(&xnsp) != 0) return 0;
        if (WSAStartup(MAKEWORD(2, 2), &wd) != 0) { XNetCleanup(); return 0; }
    }
#else
    signal(SIGPIPE, SIG_IGN);
#endif
    o->inited = 1;
    return 1;
}

void online_close(Online *o)
{
    if (!o || !o->inited) return;
    if (o->socket_fd >= 0) close_socket((SOCKET)o->socket_fd);
    if (o->listen_fd >= 0) close_socket((SOCKET)o->listen_fd);
    if (o->disc_fd >= 0) close_socket((SOCKET)o->disc_fd);
    o->socket_fd = o->listen_fd = o->disc_fd = -1; o->connected = 0; o->inited = 0;
#ifdef _XBOX
    WSACleanup();
    XNetCleanup();
#endif
}

int online_listen(Online *o, unsigned short port, const char *password)
{
    struct sockaddr_in a; int one = 1; SOCKET s, d;
    if (!o || !o->inited || !valid_pass(password)) { online_close(o); return 0; }
    s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == INVALID_SOCKET) { online_close(o); return 0; }
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&one, sizeof one);
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_ANY); a.sin_port = htons(port);
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0 || listen(s, 1) != 0) {
        close_socket(s); online_close(o); return 0;
    }
    o->listen_fd = (int)s; set_nonblocking(o->listen_fd);
    o->is_host = 1;
    memcpy(o->pass, password, ONLINE_PASS_LEN); o->pass[ONLINE_PASS_LEN] = 0;

    /* UDP de descoberta: quem digitar a senha acha esta sala sem saber o IP.
       Se falhar, a sala continua valendo para entrada direta por IP. */
    d = socket(AF_INET, SOCK_DGRAM, 0);
    if (d != INVALID_SOCKET) {
        setsockopt(d, SOL_SOCKET, SO_REUSEADDR, (const char *)&one, sizeof one);
        if (bind(d, (struct sockaddr *)&a, sizeof a) == 0) { o->disc_fd = (int)d; set_nonblocking(o->disc_fd); }
        else close_socket(d);
    }
    return 1;
}

/* responde pedidos "FIND <senha>" com "HERE <senha>" */
static void answer_discovery(Online *o)
{
    char buf[64], rep[32]; struct sockaddr_in from; slen_t fl; int n, i, len;
    if (o->disc_fd < 0) return;
    for (i = 0; i < 4; i++) {
        fl = sizeof from;
        n = recvfrom((SOCKET)o->disc_fd, buf, (int)sizeof buf - 1, 0, (struct sockaddr *)&from, &fl);
        if (n <= 0) return;
        buf[n] = 0; trim_end(buf, n);
        if (strncmp(buf, "FIND ", 5) == 0 && strcmp(buf + 5, o->pass) == 0) {
            len = os_snprintf(rep, sizeof rep, "HERE %s", o->pass);
            if (len > 0) sendto((SOCKET)o->disc_fd, rep, len, 0, (struct sockaddr *)&from, fl);
        }
    }
}

int online_host_poll(Online *o)
{
    char line[64]; int r;
    if (!o || !o->inited || o->listen_fd < 0) return -1;
    if (o->socket_fd < 0) {
        SOCKET c;
        answer_discovery(o);
        c = accept((SOCKET)o->listen_fd, 0, 0);
        if (c == INVALID_SOCKET) return WOULD_BLOCK() ? 0 : -1;
        o->socket_fd = (int)c; set_nonblocking(o->socket_fd);
        o->rx_len = 0; o->pending = 0;
    }
    r = poll_line(o, line, sizeof line);
    if (r == 0) { if (++o->pending > AUTH_POLLS) drop_peer(o); return 0; }
    if (r < 0) { drop_peer(o); return 0; }          /* quem conectou desistiu: volta a esperar */
    if (strncmp(line, "JOIN ", 5) == 0 && strcmp(line + 5, o->pass) == 0) {
        if (!send_all(o->socket_fd, "OK\n", 3)) { drop_peer(o); return 0; }
        close_socket((SOCKET)o->listen_fd); o->listen_fd = -1;   /* sala fechada: so 2 jogadores */
        if (o->disc_fd >= 0) { close_socket((SOCKET)o->disc_fd); o->disc_fd = -1; }
        o->connected = 1;
        return 1;
    }
    send_all(o->socket_fd, "ERR\n", 4);               /* senha errada: derruba e continua esperando */
    drop_peer(o);
    return 0;
}

/* conecta no host (addr ja em ordem de rede) e faz a autenticacao */
static int join_addr(Online *o, unsigned long addr, unsigned short port, const char *password)
{
    struct sockaddr_in a; SOCKET s; char msg[32]; int i, n, r = 0;
    s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == INVALID_SOCKET) { online_close(o); return 0; }
    o->socket_fd = (int)s; o->is_host = 0; set_nonblocking(o->socket_fd);
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_addr.s_addr = (unsigned)addr; a.sin_port = htons(port);
    if (connect(s, (struct sockaddr *)&a, sizeof a) != 0) {
        int err = 0; slen_t l = sizeof err;
        if (!IN_PROGRESS() || !wait_fd(o->socket_fd, 1, CONNECT_MS)) { online_close(o); return 0; }
        getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&err, &l);
        if (err) { online_close(o); return 0; }
    }
    n = os_snprintf(msg, sizeof msg, "JOIN %s\n", password);
    if (n <= 0 || !send_all(o->socket_fd, msg, (unsigned)n)) { online_close(o); return 0; }
    for (i = 0; i < AUTH_MS / 200 && r == 0; i++) {
        if (wait_fd(o->socket_fd, 0, 200)) r = poll_line(o, msg, sizeof msg);
    }
    if (r != 1 || strcmp(msg, "OK") != 0) { online_close(o); return 0; }
    o->connected = 1;
    return 1;
}

int online_join(Online *o, const char *ip, unsigned short port, const char *password)
{
    unsigned long addr;
    if (!o || !o->inited || !ip || !valid_pass(password)) { online_close(o); return 0; }
    addr = (unsigned long)inet_addr(ip);
    if (addr == (unsigned long)INADDR_NONE) { online_close(o); return 0; }
    return join_addr(o, addr, port, password);
}

/* acha a sala pela senha (broadcast UDP na rede local) e entra */
int online_join_password(Online *o, unsigned short port, const char *password)
{
    struct sockaddr_in to, from; SOCKET u; slen_t fl; char msg[32]; int i, k, n, one = 1;
    unsigned long found = 0;
    if (!o || !o->inited || !valid_pass(password)) { online_close(o); return 0; }
    u = socket(AF_INET, SOCK_DGRAM, 0);
    if (u == INVALID_SOCKET) { online_close(o); return 0; }
    setsockopt(u, SOL_SOCKET, SO_BROADCAST, (const char *)&one, sizeof one);
    memset(&to, 0, sizeof to);
    to.sin_family = AF_INET; to.sin_port = htons(port); to.sin_addr.s_addr = inet_addr(ONLINE_BCAST_ADDR);
    n = os_snprintf(msg, sizeof msg, "FIND %s", password);
    if (n <= 0) { close_socket(u); online_close(o); return 0; }
    for (i = 0; i < DISCOVER_TRIES && !found; i++) {
        sendto(u, msg, n, 0, (struct sockaddr *)&to, sizeof to);
        for (k = 0; k < 5 && !found; k++) {
            if (wait_fd((int)u, 0, 200)) {
                char rep[64]; int m;
                fl = sizeof from;
                m = recvfrom(u, rep, (int)sizeof rep - 1, 0, (struct sockaddr *)&from, &fl);
                if (m > 0) {
                    rep[m] = 0; trim_end(rep, m);
                    if (strncmp(rep, "HERE ", 5) == 0 && strcmp(rep + 5, password) == 0)
                        found = (unsigned long)from.sin_addr.s_addr;
                }
            }
        }
    }
    close_socket(u);
    if (!found) { online_close(o); return 0; }
    return join_addr(o, found, port, password);
}

int online_send_action(Online *o, int action)
{
    char b[32]; int n;
    if (!o || !o->connected || action < 0 || action > 255) return 0;
    n = os_snprintf(b, sizeof b, "ACT %d\n", action);
    if (n <= 0) return 0;
    return send_all(o->socket_fd, b, (unsigned)n);
}

int online_send_state(Online *o, const void *data, unsigned size)
{
    static const char hex[] = "0123456789ABCDEF"; const unsigned char *p = (const unsigned char *)data;
    char head[32], chunk[512]; unsigned i, used; int n;
    if (!o || !o->connected || !o->is_host || size > 1500) return 0;
    n = os_snprintf(head, sizeof head, "STATE %u ", size);
    if (n <= 0 || !send_all(o->socket_fd, head, (unsigned)n)) return 0;
    used = 0;
    for (i = 0; i < size; i++) {
        chunk[used++] = hex[p[i] >> 4]; chunk[used++] = hex[p[i] & 15];
        if (used > 500) { if (!send_all(o->socket_fd, chunk, used)) return 0; used = 0; }
    }
    if (used && !send_all(o->socket_fd, chunk, used)) return 0;
    return send_all(o->socket_fd, "\n", 1);
}

int online_poll(Online *o, char *line, unsigned cap)
{
    int r;
    if (!o || !o->connected) return -1;
    r = poll_line(o, line, cap);
    if (r < 0) o->connected = 0;
    return r;
}

#else  /* ---- sem rede neste SDK: o jogo compila, mas o online sempre falha ---- */

int online_init(Online *o) { if (o) { memset(o, 0, sizeof *o); o->socket_fd = o->listen_fd = o->disc_fd = -1; } return 0; }
void online_close(Online *o) { (void)o; }
int online_listen(Online *o, unsigned short port, const char *password) { (void)o; (void)port; (void)password; return 0; }
int online_host_poll(Online *o) { (void)o; return -1; }
int online_join(Online *o, const char *ip, unsigned short port, const char *password) { (void)o; (void)ip; (void)port; (void)password; return 0; }
int online_join_password(Online *o, unsigned short port, const char *password) { (void)o; (void)port; (void)password; return 0; }
int online_send_action(Online *o, int action) { (void)o; (void)action; return 0; }
int online_send_state(Online *o, const void *data, unsigned size) { (void)o; (void)data; (void)size; return 0; }
int online_poll(Online *o, char *line, unsigned capacity) { (void)o; (void)line; (void)capacity; return -1; }

#endif
