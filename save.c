#include "save.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef _XBOX
#define os_snprintf _snprintf
#else
#define os_snprintf snprintf
#endif

#define SAVE_VERSAO 1

/* O save e um arquivo de TEXTO (funciona igual em qualquer plataforma, inclusive
   big-endian como o Xbox 360) com um checksum no fim para detectar arquivo corrompido. */

static unsigned long checksum(const char *s)
{
    unsigned long h = 2166136261UL;
    while (*s) { h ^= (unsigned char)*s++; h = (h * 16777619UL) & 0xFFFFFFFFUL; }
    return h;
}

void save_zerar(SaveJogo *s)
{
    if (s) memset(s, 0, sizeof *s);
}

int save_gravar_em(const SaveJogo *s, const char *caminho)
{
    char body[256], tmp[300], crc[32]; FILE *f; int n, m, ok;
    if (!s || !caminho || strlen(caminho) > 280) return 0;
    n = os_snprintf(body, sizeof body,
        "JOGOSAVE %d\npartidas %u\nvitorias %u\nderrotas %u\nmelhor %u\nduelos %u\nduelos_j1 %u\n",
        SAVE_VERSAO, s->partidas, s->vitorias, s->derrotas, s->melhor_rodada, s->duelos, s->duelos_j1);
    if (n <= 0 || n >= (int)sizeof body) return 0;
    m = os_snprintf(crc, sizeof crc, "crc %08lX\n", checksum(body));
    if (m <= 0) return 0;

    /* grava num arquivo temporario e so depois troca: se faltar luz no meio,
       o save antigo continua inteiro */
    strcpy(tmp, caminho); strcat(tmp, ".tmp");
    f = fopen(tmp, "wb");
    if (!f) return 0;
    ok = fwrite(body, 1, (size_t)n, f) == (size_t)n && fwrite(crc, 1, (size_t)m, f) == (size_t)m;
    if (fflush(f) != 0) ok = 0;
    if (fclose(f) != 0) ok = 0;
    if (!ok) { remove(tmp); return 0; }
    remove(caminho);                       /* no Windows/Xbox rename nao sobrescreve */
    if (rename(tmp, caminho) != 0) { remove(tmp); return 0; }
    return 1;
}

int save_carregar_de(SaveJogo *s, const char *caminho)
{
    char buf[512], *p; FILE *f; size_t n, len; unsigned ver = 0;
    SaveJogo t; unsigned long esperado;
    if (!s) return 0;
    save_zerar(s);
    if (!caminho) return 0;
    f = fopen(caminho, "rb");
    if (!f) return 0;
    n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    p = strstr(buf, "\ncrc ");
    if (!p) return 0;
    len = (size_t)(p - buf) + 1;           /* tudo ate o fim da linha anterior ao crc */
    esperado = strtoul(p + 5, 0, 16);
    buf[len] = 0;
    if (checksum(buf) != (esperado & 0xFFFFFFFFUL)) return 0;
    save_zerar(&t);
    if (sscanf(buf, "JOGOSAVE %u partidas %u vitorias %u derrotas %u melhor %u duelos %u duelos_j1 %u",
               &ver, &t.partidas, &t.vitorias, &t.derrotas, &t.melhor_rodada, &t.duelos, &t.duelos_j1) != 7) return 0;
    if (ver != SAVE_VERSAO) return 0;
    if (t.vitorias + t.derrotas > t.partidas || t.duelos_j1 > t.duelos) return 0;   /* numeros sem sentido */
    *s = t;
    return 1;
}

int save_carregar(SaveJogo *s) { return save_carregar_de(s, SAVE_PATH); }
int save_gravar(const SaveJogo *s) { return save_gravar_em(s, SAVE_PATH); }

int save_registrar_partida(SaveJogo *s, int duelo, int jogador1_venceu, unsigned rodadas_vencidas)
{
    if (!s) return 0;
    if (duelo) {
        s->duelos++;
        if (jogador1_venceu) s->duelos_j1++;
    } else {
        s->partidas++;
        if (jogador1_venceu) s->vitorias++; else s->derrotas++;
        if (rodadas_vencidas > s->melhor_rodada) s->melhor_rodada = rodadas_vencidas;
    }
    return save_gravar(s);
}
