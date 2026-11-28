#ifndef SAVE_H
#define SAVE_H

#ifdef __cplusplus
extern "C" {
#endif

/* Onde o arquivo de save fica. Troque no projeto com -DSAVE_PATH="\"caminho\"" se precisar. */
#ifndef SAVE_PATH
#define SAVE_PATH "save.txt"
#endif

/* O que e guardado. Para guardar mais coisas, adicione campos aqui e em save.c. */
typedef struct SaveJogo {
    unsigned partidas;        /* partidas contra o coelho */
    unsigned vitorias;        /* ... ganhas pelo jogador */
    unsigned derrotas;        /* ... perdidas */
    unsigned melhor_rodada;   /* mais rodadas vencidas numa partida contra o coelho */
    unsigned duelos;          /* partidas de 2 jogadores */
    unsigned duelos_j1;       /* ... ganhas pelo Jogador 1 (as outras sao do Jogador 2) */
} SaveJogo;

void save_zerar(SaveJogo *s);

/* Le o save. 1 = carregou. 0 = nao existe ou esta corrompido (nesse caso 's' fica zerado). */
int  save_carregar(SaveJogo *s);

/* Grava o save com seguranca (escreve num arquivo temporario e troca). 1 = ok. */
int  save_gravar(const SaveJogo *s);

/* Chame ao FIM de cada partida: atualiza os numeros e ja grava. 1 = gravou. */
int  save_registrar_partida(SaveJogo *s, int duelo, int jogador1_venceu, unsigned rodadas_vencidas);

/* Versoes com caminho explicito (usadas nos testes). */
int  save_carregar_de(SaveJogo *s, const char *caminho);
int  save_gravar_em(const SaveJogo *s, const char *caminho);

#ifdef __cplusplus
}
#endif
#endif
