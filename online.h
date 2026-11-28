#ifndef ONLINE_H
#define ONLINE_H
#include <stdint.h>

/* Conexao DIRETA entre dois consoles (sem servidor relay).
   - O console que cria a sala escuta uma porta TCP (online_listen).
   - O outro console conecta no IP do host e envia a senha (online_join).
   - O host valida as jogadas e e a autoridade do estado da partida. */
#define ONLINE_LINE_MAX 4096
#define ONLINE_PASS_LEN 6
#define ONLINE_CHARS "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"

typedef struct {
    int socket_fd;      /* conexao com o outro jogador (-1 se nao ha) */
    int listen_fd;      /* socket de escuta do host (-1 se nao ha) */
    int connected;      /* 1 depois que a senha foi aceita */
    int is_host;
    int inited;
    unsigned pending;   /* quadros esperando a senha de quem acabou de conectar */
    char pass[ONLINE_PASS_LEN + 1];
    char rx[ONLINE_LINE_MAX];
    unsigned rx_len;
} Online;

int online_init(Online *o);
void online_close(Online *o);   /* seguro chamar varias vezes */

/* Host: abre a porta e espera. Retorna 1 se abriu. */
int online_listen(Online *o, unsigned short port, const char *password);
/* Host: chamar a cada quadro. 1 = jogador entrou com a senha certa, 0 = ainda esperando, -1 = erro. */
int online_host_poll(Online *o);
/* Convidado: ip no formato "a.b.c.d". Bloqueia por alguns segundos. Retorna 1 se entrou. */
int online_join(Online *o, const char *ip, unsigned short port, const char *password);

int online_send_action(Online *o, int action);
int online_send_state(Online *o, const void *data, unsigned size);
/* Retorna 1 quando uma linha completa foi recebida, 0 quando ainda nao ha dados, -1 em erro/desconexao. */
int online_poll(Online *o, char *line, unsigned capacity);
#endif
