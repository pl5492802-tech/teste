#include <stdio.h>
#include <string.h>
#include "game.h"
#include "save.h"

/* estatisticas salvas em arquivo: carregadas na 1a vez e gravadas ao fim de cada partida */
static SaveJogo meu_save;
static int save_carregado;

static void partida_terminou(const Game *g)
{
    unsigned rodadas = g->vencedor == EU ? RODADAS : (unsigned)(g->rodada - 1);
    if (!save_carregado) { save_carregar(&meu_save); save_carregado = 1; }
    save_registrar_partida(&meu_save, g->duelo, g->vencedor == EU, rodadas);
}

static const char *nome_item[NITENS] = { "a lupa", "o cigarro", "a cerveja", "a algema", "a serra", "o inversor", "o celular" };

static int sorteio(Game *g, int n)
{
    g->seed = g->seed * 1103515245u + 12345u;
    return (int)((g->seed >> 16) % (unsigned)n);
}

static void diz(Game *g, const char *t)
{
    size_t n = strlen(g->msg);
    snprintf(g->msg + n, sizeof g->msg - n, "%s%s", n ? "\n" : "", t);
}

/* no duelo os dois lados sao pessoas, chamadas pelo numero */
static const char *jogador(int p) { return p == EU ? "Jogador 1" : "Jogador 2"; }

static void diz_jogador(Game *g, int p, const char *resto)
{
    char t[96];
    snprintf(t, sizeof t, "%s %s", jogador(p), resto);
    diz(g, t);
}

void game_restantes(const Game *g, int *reais, int *festins)
{
    *reais = *festins = 0;
    for (int i = g->pos; i < g->total; i++)
        if (g->bala[i]) (*reais)++; else (*festins)++;
}

static void carregar(Game *g)
{
    char t[96];
    g->total = 2 + sorteio(g, 7);
    int reais = g->total / 2;
    for (int i = 0; i < g->total; i++) g->bala[i] = i < reais;
    for (int i = g->total - 1; i > 0; i--) {
        int j = sorteio(g, i + 1), x = g->bala[i];
        g->bala[i] = g->bala[j];
        g->bala[j] = x;
    }
    g->pos = 0;
    g->visto = -1;
    g->cel_pos = -1;
    g->cx++;                         /* abre a caixa de itens */
    int n = 2 + sorteio(g, 3);       /* os dois recebem a mesma quantidade */
    for (int p = 0; p < 2; p++) {
        g->cx_n[p] = 0;
        for (int k = 0; k < n; k++) {
            int soma = 0;
            for (int i = 0; i < NITENS; i++) soma += g->item[p][i];
            if (soma >= MAX_ITENS) break;
            int it = sorteio(g, NITENS);
            g->item[p][it]++;
            int q = 0;
            while (q < MAX_ITENS - 1 && g->slot[p][q]) q++;
            g->slot[p][q] = it + 1;
            g->cx_slot[p][g->cx_n[p]] = q;
            g->cx_item[p][g->cx_n[p]++] = it;
        }
    }
    snprintf(t, sizeof t, "Nova carga: %d reais e %d festins.", reais, g->total - reais);
    diz(g, t);
}

static void nova_rodada(Game *g)
{
    g->vida_max = 2 + g->rodada;
    g->vida[EU] = g->vida[RIVAL] = g->vida_max;
    memset(g->item, 0, sizeof g->item);
    memset(g->slot, 0, sizeof g->slot);
    g->preso[EU] = g->preso[RIVAL] = 0;
    g->serrada = g->cano = 0;
    g->vez = EU;
    carregar(g);
}

void game_reset(Game *g, unsigned int seed)
{
    memset(g, 0, sizeof *g);
    g->seed = seed;
    g->rodada = 1;
    g->escolhido = -1;
    nova_rodada(g);
}

int game_pode(const Game *g, int a)
{
    if (g->fim || a < 0 || a >= NACOES) return 0;
    if (a < A_ITEM) return 1;
    int it = a - A_ITEM, p = g->vez;
    if (!g->item[p][it]) return 0;
    if (it == CURATIVO) return g->vida[p] < g->vida_max;
    if (it == ALGEMA) return !g->preso[!p];
    if (it == SERRA) return !g->serrada;
    return 1;
}

static void passar_vez(Game *g)
{
    int outro = !g->vez;
    if (g->preso[outro]) {
        g->preso[outro] = 0;
        if (g->duelo) diz_jogador(g, outro, "está algemado e perde a vez.");
        else diz(g, outro == EU ? "Você está algemado e perde a vez." : "O coelho está algemado e perde a vez.");
    } else {
        g->vez = outro;
    }
}

static void usar(Game *g, int it)
{
    int p = g->vez;
    char t[96];
    g->item[p][it]--;
    /* esvazia o quadrado escolhido; sem escolha (computador), o primeiro com esse item */
    int q = g->escolhido;
    if (q < 0 || q >= MAX_ITENS || g->slot[p][q] != it + 1)
        for (q = 0; q < MAX_ITENS - 1 && g->slot[p][q] != it + 1; q++) {}
    g->slot[p][q] = 0;
    g->escolhido = -1;
    g->evi++;
    g->evi_quem = p;
    g->evi_tipo = it;
    g->evi_val = g->bala[g->pos];
    if (g->duelo) snprintf(t, sizeof t, "%s usou %s.", jogador(p), nome_item[it]);
    else snprintf(t, sizeof t, "%s %s.", p == EU ? "Você usou" : "O coelho usou", nome_item[it]);
    diz(g, t);
    if (it == LUPA) {
        if (g->duelo) {              /* tela dividida: o resultado fica escondido */
            g->visto = g->bala[g->pos];
            diz(g, "Segure Y para espiar.");
        } else if (p == EU) diz(g, g->bala[g->pos] ? "O próximo cartucho é REAL." : "O próximo cartucho é FESTIM.");
        else g->visto = g->bala[g->pos];
    } else if (it == CURATIVO) {
        g->vida[p]++;
    } else if (it == LATA) {
        diz(g, g->bala[g->pos] ? "Saiu um cartucho REAL, sem disparo." : "Saiu um FESTIM, sem disparo.");
        g->pos++;
        g->visto = -1;
        if (g->pos == g->total) carregar(g);
    } else if (it == ALGEMA) {
        g->preso[!p] = 1;
    } else if (it == INVERSOR) {
        g->bala[g->pos] = !g->bala[g->pos];
        if (g->visto >= 0) g->visto = !g->visto;
        diz(g, "O cartucho atual foi invertido.");
    } else if (it == CELULAR) {
        int resta = g->total - g->pos, k = resta > 1 ? 1 + sorteio(g, resta - 1) : 0;
        g->cel_pos = g->pos + k;
        g->cel_val = g->bala[g->cel_pos];
        if (g->duelo) diz(g, "Segure Y para espiar.");
        else if (p == EU) {
            snprintf(t, sizeof t, "O cartucho %d é %s.", k + 1, g->cel_val ? "REAL" : "FESTIM");
            diz(g, t);
        }
    } else {
        g->serrada = g->cano = 1;
        diz(g, "Cano serrado: o próximo disparo real tira 2 vidas.");
    }
}

int game_act(Game *g, int a)
{
    if (!game_pode(g, a)) return 0;
    g->msg[0] = 0;
    if (a >= A_ITEM) {
        usar(g, a - A_ITEM);
        return 1;
    }
    int p = g->vez, alvo = a == A_SI ? p : !p;
    int real = g->bala[g->pos++];
    if (g->duelo) diz_jogador(g, p, a == A_SI ? "atirou em si mesmo..." : "atirou no rival...");
    else if (p == EU) diz(g, a == A_SI ? "Você atirou em si mesmo..." : "Você atirou no coelho...");
    else         diz(g, a == A_SI ? "O coelho atirou em si mesmo..." : "O coelho atirou em você...");
    diz(g, real ? "BANG! Era real." : "Clique. Era festim.");
    if (real) g->vida[alvo] -= g->serrada ? 2 : 1;
    g->serrada = 0;
    g->visto = -1;
    g->ev++;
    g->ev_quem = p;
    g->ev_alvo = alvo;
    g->ev_real = real;

    if (g->vida[alvo] <= 0) {
        g->vida[alvo] = 0;
        if (g->duelo) {
            int w = !alvo;
            if (++g->vitorias[w] < 2) {
                g->rodada++;
                diz_jogador(g, w, "venceu a rodada!");
                nova_rodada(g);
                g->vez = alvo;           /* quem perdeu comeca a proxima */
            } else {
                g->fim = 1;
                g->vencedor = w;
                partida_terminou(g);
            }
        } else if (alvo == RIVAL && g->rodada < RODADAS) {
            g->rodada++;
            diz(g, "Você venceu a rodada!");
            nova_rodada(g);
        } else {
            g->fim = 1;
            g->vencedor = !alvo;
            partida_terminou(g);
        }
        return 1;
    }
    /* festim em si mesmo mantem a vez */
    if (real || a == A_OUTRO) passar_vez(g);
    if (g->pos == g->total) carregar(g);
    return 1;
}

/* o computador so sabe o que um jogador saberia: contagens e o que viu na lupa */
int game_rival(const Game *g)
{
    int reais, festins, certo = g->visto;
    game_restantes(g, &reais, &festins);
    if (!festins) certo = 1;
    if (!reais) certo = 0;
    if (game_pode(g, A_ITEM + CURATIVO)) return A_ITEM + CURATIVO;
    if (certo < 0 && game_pode(g, A_ITEM + LUPA)) return A_ITEM + LUPA;
    if (certo == 0) {
        if (game_pode(g, A_ITEM + INVERSOR) && (g->pos & 1)) return A_ITEM + INVERSOR;
        return A_SI;
    }
    if (certo == 1) {
        if (game_pode(g, A_ITEM + ALGEMA) && g->total - g->pos > 1) return A_ITEM + ALGEMA;
        if (g->vida[EU] > 1 && game_pode(g, A_ITEM + SERRA)) return A_ITEM + SERRA;
        return A_OUTRO;
    }
    if (reais == festins && game_pode(g, A_ITEM + LATA)) return A_ITEM + LATA;
    if (game_pode(g, A_ITEM + CELULAR)) return A_ITEM + CELULAR;   /* libera o quadrado */
    return reais >= festins ? A_OUTRO : A_SI;
}
