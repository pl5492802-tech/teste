// Salvamento: um arquivo pequeno com cabecalho, versao e soma de verificacao.
#include <stdio.h>
#include <string.h>

#include "save.h"
#include "xsdk/log.h"

#define MAGIA 0x42524C54u        /* "BRLT" */
#define VERSAO 1u
#define NCONT 9                  /* contadores de 32 bits */
#define TAM (4 + 4 + NCONT * 4 + 4 + 4)   /* magia, versao, contadores, config, soma */

/* caminhos tentados, em ordem: a pasta do jogo e depois a particao do disco */
#ifndef SAVE_CAMINHO_1
#define SAVE_CAMINHO_1 "game:\\buckshot.sav"
#endif
#ifndef SAVE_CAMINHO_2
#define SAVE_CAMINHO_2 "\\Device\\Harddisk0\\Partition1\\buckshot.sav"
#endif
static const char *const caminhos[] = { SAVE_CAMINHO_1, SAVE_CAMINHO_2 };

/* o console e big-endian; gravamos byte a byte para o formato nao depender disso */
static void p32(uint8_t *b, int *o, uint32_t v)
{
    b[(*o)++] = (uint8_t)(v >> 24); b[(*o)++] = (uint8_t)(v >> 16);
    b[(*o)++] = (uint8_t)(v >> 8);  b[(*o)++] = (uint8_t)v;
}

static uint32_t l32(const uint8_t *b, int *o)
{
    uint32_t v = (uint32_t)b[*o] << 24 | (uint32_t)b[*o + 1] << 16 | (uint32_t)b[*o + 2] << 8 | b[*o + 3];
    *o += 4;
    return v;
}

static uint32_t soma(const uint8_t *b, int n)   /* Fletcher-like simples */
{
    uint32_t a = 1, c = 0;
    for (int i = 0; i < n; i++) { a = (a + b[i]) % 65521u; c = (c + a) % 65521u; }
    return c << 16 | a;
}

static void padrao(Save *s)
{
    memset(s, 0, sizeof *s);
    s->velocidade = 1; s->vibracao = 1; s->musica = 2; s->efeitos = 3;   /* iguais aos de main.c */
}

void save_carregar(Save *s)
{
    padrao(s);
    for (unsigned i = 0; i < sizeof caminhos / sizeof *caminhos; i++) {
        FILE *f = fopen(caminhos[i], "rb");
        if (!f) continue;
        uint8_t b[TAM + 1];
        size_t n = fread(b, 1, sizeof b, f);
        fclose(f);
        if (n != TAM) continue;
        int o = 0;
        if (l32(b, &o) != MAGIA || l32(b, &o) != VERSAO) continue;
        uint32_t c[NCONT];
        for (int k = 0; k < NCONT; k++) c[k] = l32(b, &o);
        uint32_t cfg = l32(b, &o);
        if (l32(b, &o) != soma(b, TAM - 4)) continue;     /* arquivo corrompido */
        Save t;
        padrao(&t);
        t.solo_jogadas = c[0]; t.solo_vitorias = c[1]; t.solo_derrotas = c[2];
        t.coop_jogadas = c[3]; t.coop_vitorias_j1 = c[4]; t.coop_vitorias_j2 = c[5];
        t.rodadas_ganhas = c[6]; t.rodadas_perdidas = c[7];
        t.sequencia = c[8] >> 16; t.melhor_sequencia = c[8] & 0xFFFF;
        t.velocidade = (uint8_t)(cfg >> 24); t.vibracao = (uint8_t)(cfg >> 16);
        t.musica = (uint8_t)(cfg >> 8); t.efeitos = (uint8_t)cfg;
        if (t.velocidade > 2 || t.vibracao > 1 || t.musica > 3 || t.efeitos > 3) continue;
        *s = t;
        return;
    }
}

int save_gravar(const Save *s)
{
    uint8_t b[TAM];
    int o = 0;
    p32(b, &o, MAGIA);
    p32(b, &o, VERSAO);
    p32(b, &o, s->solo_jogadas); p32(b, &o, s->solo_vitorias); p32(b, &o, s->solo_derrotas);
    p32(b, &o, s->coop_jogadas); p32(b, &o, s->coop_vitorias_j1); p32(b, &o, s->coop_vitorias_j2);
    p32(b, &o, s->rodadas_ganhas); p32(b, &o, s->rodadas_perdidas);
    p32(b, &o, (s->sequencia & 0xFFFFu) << 16 | (s->melhor_sequencia & 0xFFFFu));
    p32(b, &o, (uint32_t)s->velocidade << 24 | (uint32_t)s->vibracao << 16 |
               (uint32_t)s->musica << 8 | s->efeitos);
    p32(b, &o, soma(b, o));
    for (unsigned i = 0; i < sizeof caminhos / sizeof *caminhos; i++) {
        FILE *f = fopen(caminhos[i], "wb");
        if (!f) continue;
        size_t n = fwrite(b, 1, sizeof b, f);
        int ok = fclose(f) == 0 && n == sizeof b;
        if (ok) return 1;
    }
    xsdk_log_write("save: nao conseguiu gravar");
    return 0;
}
