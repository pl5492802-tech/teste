#ifndef ONLINE_H
#define ONLINE_H

#ifdef __cplusplus
extern "C" {
#endif

#define ONLINE_PASS_LEN 6      /* tamanho fixo da senha (letras e numeros) */
/* A porta (TCP do jogo + UDP de descoberta) e definida no main.c: ONLINE_PORT 27840 */

/* Usadas pelo main.c do jogo. Se o seu online.h original tinha outros valores, ajuste aqui. */
#ifndef ONLINE_CHARS
#define ONLINE_CHARS "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"   /* caracteres permitidos na senha */
#endif
#ifndef ONLINE_LINE_MAX
#define ONLINE_LINE_MAX 4096   /* tamanho do buffer para online_poll */
#endif

typedef struct Online {
    int inited;
    int is_host;
    int connected;
    int socket_fd;             /* conexao com o outro jogador */
    int listen_fd;             /* host: socket TCP esperando o outro entrar */
    int disc_fd;               /* host: socket UDP que responde "quem tem essa senha?" */
    int pending;
    unsigned rx_len;
    char rx[4096];             /* linha em montagem (cabe STATE de 1500 bytes = ~3000 hex) */
    char pass[ONLINE_PASS_LEN + 1];
} Online;

int  online_init(Online *o);
void online_close(Online *o);

/* HOST: cria a sala com a senha. Chame online_host_poll() todo quadro. */
int  online_listen(Online *o, unsigned short port, const char *password);
/* HOST: 1 = outro jogador entrou, 0 = esperando, -1 = erro */
int  online_host_poll(Online *o);

/* CONVIDADO: acha a sala pela SENHA (mesma rede local) e entra. Bloqueia ate ~12 s. */
int  online_join_password(Online *o, unsigned short port, const char *password);
/* CONVIDADO: entra direto pelo IP do host (funciona tambem pela internet com porta aberta). */
int  online_join(Online *o, const char *ip, unsigned short port, const char *password);

int  online_send_action(Online *o, int action);
int  online_send_state(Online *o, const void *data, unsigned size);
/* 1 = linha recebida ("ACT n" ou "STATE tam HEX..."), 0 = nada ainda, -1 = desconectou.
   Use um buffer de pelo menos 4096 bytes em 'line'. */
int  online_poll(Online *o, char *line, unsigned cap);

#ifdef __cplusplus
}
#endif
#endif
