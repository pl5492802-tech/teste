#ifndef ONLINE_H
#define ONLINE_H
#include <stdint.h>

/* Camada de transporte TCP para o relay Buckshot Online.
   O servidor apenas encaminha mensagens; o console que criou a sala valida
   as jogadas e continua sendo a autoridade do estado da partida. */
#define ONLINE_HOST_MAX 128
#define ONLINE_LINE_MAX 4096

typedef enum { ONL_NONE=0, ONL_CONNECTED=1, ONL_PEER_LEFT=2, ONL_ERROR=-1 } OnlineResult;
typedef struct { int socket_fd; int connected; int is_host; char room[7]; char rx[ONLINE_LINE_MAX]; unsigned rx_len; } Online;

int online_init(Online *o);
void online_close(Online *o);
int online_host(Online *o, const char *host, unsigned short port);
int online_join(Online *o, const char *host, unsigned short port, const char *room);
int online_send_action(Online *o, int action);
int online_send_state(Online *o, const void *data, unsigned size);
/* Retorna 1 quando uma linha completa foi recebida, 0 quando ainda não há dados, -1 em erro/desconexão. */
int online_poll(Online *o, char *line, unsigned capacity);
#endif
