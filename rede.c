// System Link: partidas pela rede local, em UDP.
// Um console cria a partida e responde as buscas; o outro procura (broadcast), escolhe e entra.
// Depois so trafegam as jogadas: o jogo e deterministico (mesma semente, mesmas acoes na mesma
// ordem), entao os dois lados chegam sempre ao mesmo estado.
// Uma thread propria fica lendo o socket (recvfrom bloqueante); o laco do jogo nunca espera a rede.
#include <stdint.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>

#include "rede.h"

#ifdef REDE_PC
#include <pthread.h>
#include <stdlib.h>
#define LOG(t) fprintf(stderr, "%s\n", (t))
#else
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/thread.h"
#define LOG(t) xsdk_log_write(t)
#endif

enum {
    VERSAO = 1, CAB = 6,                          /* "BKSL", versao, tipo */
    T_BUSCA = 1, T_ANUNCIO, T_ENTRAR, T_ACEITO, T_RECUSA, T_ACAO, T_ACK, T_PING, T_SAIR,
    MAX_PARTIDAS = 8, RX_ANEL = 32, RX_MAX = 64, FILA = 16, MSG_ANEL = 8,
    /* tempos em quadros (60 por segundo) */
    BUSCA_CADA = 60, PARTIDA_VALE = 240, ENTRAR_CADA = 30, ENTRAR_LIMITE = 300,
    REENVIO = 12, PING_CADA = 30, SILENCIO = 300,
};

typedef struct { uint8_t b[RX_MAX]; int n; uint32_t ip; uint16_t porta; } Pacote;
typedef struct { uint16_t seq; uint8_t tipo, acao, slot; uint32_t seed; } Envio;
typedef struct { RedePartida p; uint32_t visto; } Achada;

static Pacote anel[RX_ANEL];                      /* escrito pela thread, lido pelo jogo */
static volatile uint32_t escrita, leitura;
static volatile int rx_morto;

static int sock = -1, thread_ativa;
static char falha_txt[64] = "Não foi possível abrir a rede.";
static uint16_t minha_porta;
static int estado = R_FECHADO, erro;
static uint32_t agora, sala_id, seed_jogo;
static uint32_t peer_ip, peer_sala;
static uint16_t peer_porta;
static uint32_t t_busca, t_entrar, t_ping, ultimo_rx;
static uint32_t alvo_ip = 0xFFFFFFFFu;            /* para onde vai a busca: broadcast, em geral */
static uint16_t alvo_porta = REDE_PORTA;

static Achada achadas[MAX_PARTIDAS];
static int n_achadas;

static Envio fila[FILA];                          /* jogadas ainda nao confirmadas */
static int fila_ini, fila_n, fila_t;
static uint16_t tx_seq, rx_esperado;
static RedeMsg msgs[MSG_ANEL];                    /* jogadas recebidas, em ordem */
static int msg_ini, msg_n;

#ifdef REDE_PC
static int perda_pct;
static uint32_t xs = 2463534242u;
static uint32_t xorshift(void) { xs ^= xs << 13; xs ^= xs >> 17; xs ^= xs << 5; return xs; }
void rede_teste_perda(int p) { perda_pct = p; }
#endif

/* host <-> rede; o console e big-endian, o PC dos testes nao */
static uint16_t h16(uint16_t v)
{
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    return (uint16_t)(v << 8 | v >> 8);
#else
    return v;
#endif
}

static uint32_t h32(uint32_t v)
{
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    return v >> 24 | (v >> 8 & 0xFF00u) | (v << 8 & 0xFF0000u) | v << 24;
#else
    return v;
#endif
}

/* dentro dos pacotes: sempre big-endian, byte a byte */
static void p16(uint8_t *b, uint16_t v) { b[0] = (uint8_t)(v >> 8); b[1] = (uint8_t)v; }
static void p32(uint8_t *b, uint32_t v) { p16(b, (uint16_t)(v >> 16)); p16(b + 2, (uint16_t)v); }
static uint16_t g16(const uint8_t *b) { return (uint16_t)(b[0] << 8 | b[1]); }
static uint32_t g32(const uint8_t *b) { return (uint32_t)g16(b) << 16 | g16(b + 2); }

static int cabecalho(uint8_t *b, int tipo)
{
    b[0] = 'B'; b[1] = 'K'; b[2] = 'S'; b[3] = 'L'; b[4] = VERSAO; b[5] = (uint8_t)tipo;
    return CAB;
}

static void enviar_para(uint32_t ip, uint16_t porta, const uint8_t *b, int n)
{
    if (sock < 0) return;
#ifdef REDE_PC
    if (perda_pct && (int)(xorshift() % 100) < perda_pct) return;
#endif
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = h16(porta);
    a.sin_addr.s_addr = h32(ip);
    (void)sendto(sock, b, (size_t)n, 0, (struct sockaddr *)&a, sizeof a);
}

static void enviar_par(const uint8_t *b, int n) { enviar_para(peer_ip, peer_porta, b, n); }

/* ---- thread de leitura ---- */

static uint32_t receptor(void *contexto)
{
    (void)contexto;
    int falhas = 0;
    for (;;) {
        uint8_t b[RX_MAX];
        struct sockaddr_in de;
        socklen_t tam = sizeof de;
        int r = (int)recvfrom(sock, b, sizeof b, 0, (struct sockaddr *)&de, &tam);
        if (r < CAB) {
            if (r < 0 && ++falhas > 200) { rx_morto = 1; return 0; }
            continue;
        }
        falhas = 0;
#ifdef REDE_PC
        if (perda_pct && (int)(xorshift() % 100) < perda_pct) continue;
#endif
        if (b[0] != 'B' || b[1] != 'K' || b[2] != 'S' || b[3] != 'L' || b[4] != VERSAO) continue;
        uint32_t prox = (escrita + 1) % RX_ANEL;
        if (prox == leitura) continue;                    /* anel cheio: descarta */
        Pacote *p = &anel[escrita];
        memcpy(p->b, b, (size_t)r);
        p->n = r;
        p->ip = h32(de.sin_addr.s_addr);
        p->porta = h16(de.sin_port);
        __sync_synchronize();
        escrita = prox;
    }
}

#ifdef REDE_PC
static pthread_t th;
static void *receptor_pc(void *c) { receptor(c); return 0; }
static int abrir_thread(void) { return pthread_create(&th, 0, receptor_pc, 0) == 0; }
#else
static HANDLE th;
static int abrir_thread(void) { return NT_SUCCESS(xsdk_thread_create_on(&th, 64 * 1024, receptor, 0, 5)); }
#endif

static int ler_pacote(Pacote *p)
{
    if (leitura == escrita) return 0;
    __sync_synchronize();
    *p = anel[leitura];
    __sync_synchronize();
    leitura = (leitura + 1) % RX_ANEL;
    return 1;
}

const char *rede_falha(void) { return falha_txt; }

static void falhou(const char *etapa)
{
    snprintf(falha_txt, sizeof falha_txt, "Rede: %s (erro %d)", etapa, errno);
    LOG(falha_txt);
}

int rede_iniciar(uint16_t porta)
{
    if (sock < 0) {
        errno = 0;
        int s = socket(AF_INET, SOCK_DGRAM, 0);
        if (s < 0) { falhou("socket falhou"); return 0; }
        int sim = 1;
        (void)setsockopt(s, SOL_SOCKET, SO_BROADCAST, &sim, sizeof sim);
        struct sockaddr_in a;
        memset(&a, 0, sizeof a);
        a.sin_family = AF_INET;
        a.sin_port = h16(porta);
        a.sin_addr.s_addr = 0;
        errno = 0;
        if (bind(s, (struct sockaddr *)&a, sizeof a) < 0) { falhou("bind falhou"); return 0; }
        sock = s;
        minha_porta = porta;
    }
    if (!thread_ativa) {
        errno = 0;
        if (!abrir_thread()) { falhou("thread falhou"); return 0; }
        thread_ativa = 1;
    }
    if (estado == R_FECHADO) estado = R_OCIOSO;
    return 1;
}

/* ---- sessao ---- */

static void zerar(void)
{
    n_achadas = 0;
    fila_ini = fila_n = msg_ini = msg_n = 0;
    tx_seq = rx_esperado = 0;
    peer_ip = peer_sala = 0;
    peer_porta = 0;
    erro = ERRO_NENHUM;
    leitura = escrita;                                /* joga fora o que sobrou */
}

void rede_cancelar(void)
{
    if (estado == R_JOGANDO) {
        uint8_t b[CAB];
        int n = cabecalho(b, T_SAIR);
        for (int i = 0; i < 3; i++) enviar_par(b, n);
    }
    zerar();
    estado = sock >= 0 ? R_OCIOSO : R_FECHADO;
}

void rede_hospedar(uint32_t semente)
{
    if (sock < 0) return;
    zerar();
    sala_id = semente * 2654435761u ^ 0x5BD1E995u;
    if (!sala_id) sala_id = 1;
    estado = R_ESPERANDO;
}

void rede_buscar_em(uint32_t ip, uint16_t porta)
{
    if (sock < 0) return;
    zerar();
    alvo_ip = ip;
    alvo_porta = porta;
    estado = R_BUSCANDO;
    t_busca = agora - BUSCA_CADA;                     /* manda a primeira ja */
}

void rede_buscar(void) { rede_buscar_em(0xFFFFFFFFu, REDE_PORTA); }

int rede_partidas(RedePartida *v, int max)
{
    int n = n_achadas < max ? n_achadas : max;
    for (int i = 0; i < n; i++) v[i] = achadas[i].p;
    return n;
}

static void enviar_entrar(void)
{
    uint8_t b[CAB + 4];
    int n = cabecalho(b, T_ENTRAR);
    p32(b + n, peer_sala);
    enviar_par(b, n + 4);
}

void rede_entrar(int i)
{
    if (estado != R_BUSCANDO || i < 0 || i >= n_achadas) return;
    peer_ip = achadas[i].p.ip;
    peer_porta = achadas[i].p.porta;
    peer_sala = achadas[i].p.sala;
    estado = R_ENTRANDO;
    t_entrar = agora;
    enviar_entrar();
}

int rede_estado(void) { return estado; }
int rede_erro(void) { return erro; }
uint32_t rede_seed(void) { return seed_jogo; }

void rede_ip_texto(uint32_t ip, char *saida, size_t n)
{
    snprintf(saida, n, "%u.%u.%u.%u", (unsigned)(ip >> 24), (unsigned)(ip >> 16 & 255),
             (unsigned)(ip >> 8 & 255), (unsigned)(ip & 255));
}

/* ---- jogadas: entrega garantida (para-e-espera, com reenvio) ---- */

static void enviar_cabeca(void)
{
    const Envio *e = &fila[fila_ini];
    uint8_t b[CAB + 9];
    int n = cabecalho(b, T_ACAO);
    p16(b + n, e->seq); n += 2;
    b[n++] = e->tipo; b[n++] = e->acao; b[n++] = e->slot;
    p32(b + n, e->seed); n += 4;
    enviar_par(b, n);
    fila_t = (int)agora;
}

int rede_enviar(int tipo, int acao, int slot, uint32_t seed)
{
    if (estado != R_JOGANDO || fila_n == FILA) return 0;
    Envio *e = &fila[(fila_ini + fila_n) % FILA];
    e->seq = tx_seq++;
    e->tipo = (uint8_t)tipo; e->acao = (uint8_t)acao; e->slot = (uint8_t)slot; e->seed = seed;
    if (++fila_n == 1) enviar_cabeca();
    return 1;
}

int rede_receber(RedeMsg *m)
{
    if (!msg_n) return 0;
    *m = msgs[msg_ini];
    msg_ini = (msg_ini + 1) % MSG_ANEL;
    msg_n--;
    return 1;
}

/* ---- pacotes recebidos ---- */

static int do_par(const Pacote *p) { return p->ip == peer_ip && p->porta == peer_porta; }

static void anotar(const Pacote *p)
{
    if (p->n < CAB + 20) return;
    int i;
    for (i = 0; i < n_achadas; i++)
        if (achadas[i].p.ip == p->ip && achadas[i].p.porta == p->porta) break;
    if (i == n_achadas) {
        if (n_achadas == MAX_PARTIDAS) return;
        n_achadas++;
    }
    achadas[i].p.ip = p->ip;
    achadas[i].p.porta = p->porta;
    achadas[i].p.sala = g32(p->b + CAB);
    memcpy(achadas[i].p.nome, p->b + CAB + 4, 15);
    achadas[i].p.nome[15] = 0;
    achadas[i].visto = agora;
}

static void enviar_aceito(void)
{
    uint8_t b[CAB + 8];
    int n = cabecalho(b, T_ACEITO);
    p32(b + n, sala_id); p32(b + n + 4, seed_jogo);
    enviar_par(b, n + 8);
}

static void falhar(int e) { erro = e; estado = R_ERRO; }

static void tratar(const Pacote *p)
{
    int tipo = p->b[5];
    const uint8_t *d = p->b + CAB;
    int dn = p->n - CAB;

    if (estado == R_JOGANDO && do_par(p)) ultimo_rx = agora;

    if (tipo == T_BUSCA) {
        if (estado != R_ESPERANDO) return;
        uint8_t b[CAB + 20];
        int n = cabecalho(b, T_ANUNCIO);
        p32(b + n, sala_id);
        memset(b + n + 4, 0, 16);
        snprintf((char *)b + n + 4, 16, "Console %04X", (unsigned)(sala_id & 0xFFFF));
        enviar_para(p->ip, p->porta, b, n + 20);
    } else if (tipo == T_ANUNCIO) {
        if (estado == R_BUSCANDO) anotar(p);
    } else if (tipo == T_ENTRAR) {
        if (dn < 4 || g32(d) != sala_id) return;
        if (estado == R_ESPERANDO) {
            peer_ip = p->ip; peer_porta = p->porta;
            seed_jogo = sala_id * 1664525u + 1013904223u + agora;
            fila_ini = fila_n = msg_ini = msg_n = 0;
            tx_seq = rx_esperado = 0;
            estado = R_JOGANDO;
            ultimo_rx = t_ping = agora;
            enviar_aceito();
        } else if (estado == R_JOGANDO) {
            if (do_par(p)) enviar_aceito();           /* o ACEITO se perdeu */
            else {
                uint8_t b[CAB + 4];
                int n = cabecalho(b, T_RECUSA);
                p32(b + n, sala_id);
                enviar_para(p->ip, p->porta, b, n + 4);
            }
        }
    } else if (tipo == T_ACEITO) {
        if (estado == R_ENTRANDO && do_par(p) && dn >= 8 && g32(d) == peer_sala) {
            seed_jogo = g32(d + 4);
            fila_ini = fila_n = msg_ini = msg_n = 0;
            tx_seq = rx_esperado = 0;
            estado = R_JOGANDO;
            ultimo_rx = t_ping = agora;
        }
    } else if (tipo == T_RECUSA) {
        if (estado == R_ENTRANDO && do_par(p)) falhar(ERRO_CHEIA);
    } else if (tipo == T_ACAO) {
        if (estado != R_JOGANDO || !do_par(p) || dn < 9) return;
        uint16_t seq = g16(d);
        int16_t dif = (int16_t)(seq - rx_esperado);
        if (dif == 0) {
            if (msg_n == MSG_ANEL) return;            /* cheio: sem ACK, o outro lado reenvia */
            RedeMsg *m = &msgs[(msg_ini + msg_n++) % MSG_ANEL];
            m->tipo = d[2]; m->acao = d[3]; m->slot = d[4]; m->seed = g32(d + 5);
            rx_esperado++;
        } else if (dif > 0) {
            return;                                   /* pulou uma: espera o reenvio da certa */
        }
        uint8_t b[CAB + 2];
        int n = cabecalho(b, T_ACK);
        p16(b + n, seq);
        enviar_par(b, n + 2);
    } else if (tipo == T_ACK) {
        if (estado == R_JOGANDO && do_par(p) && dn >= 2 && fila_n && g16(d) == fila[fila_ini].seq) {
            fila_ini = (fila_ini + 1) % FILA;
            if (--fila_n) enviar_cabeca();
        }
    } else if (tipo == T_SAIR) {
        if (estado == R_JOGANDO && do_par(p)) falhar(ERRO_SAIU);
    }
    /* T_PING: so serve para ultimo_rx, la em cima */
}

void rede_atualizar(void)
{
    agora++;
    if (rx_morto && estado != R_FECHADO && estado != R_ERRO) falhar(ERRO_SOCKET);
    Pacote p;
    while (ler_pacote(&p)) tratar(&p);

    if (estado == R_BUSCANDO) {
        if (agora - t_busca >= BUSCA_CADA) {
            uint8_t b[CAB];
            int n = cabecalho(b, T_BUSCA);
            enviar_para(alvo_ip, alvo_porta, b, n);
            t_busca = agora;
        }
        for (int i = 0; i < n_achadas;)               /* esquece quem parou de anunciar */
            if (agora - achadas[i].visto > PARTIDA_VALE) achadas[i] = achadas[--n_achadas];
            else i++;
    } else if (estado == R_ENTRANDO) {
        if (agora - t_entrar > ENTRAR_LIMITE) falhar(ERRO_TEMPO);
        else if ((agora - t_entrar) % ENTRAR_CADA == 0) enviar_entrar();
    } else if (estado == R_JOGANDO) {
        if (agora - ultimo_rx > SILENCIO) { falhar(ERRO_TEMPO); return; }
        if (fila_n && (int)agora - fila_t >= REENVIO) enviar_cabeca();
        if (agora - t_ping >= PING_CADA) {
            uint8_t b[CAB];
            int n = cabecalho(b, T_PING);
            enviar_par(b, n);
            t_ping = agora;
        }
    }
}
