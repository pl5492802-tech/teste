#include <stdio.h>
#include <string.h>
#include "game.h"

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
}

static void nova_rodada(Game *g)
{
    g->vida_max = 2 + g->rodada;
    g->vida[EU] = g->vida[RIVAL] = g->vida_max;
    memset(g->item, 0, sizeof g->item);
    memset(g->slot, 0, sizeof g->slot);
    g->preso[EU] = g->preso[RIVAL] = 0;
    g->serrada = g->cano = 0;
    memset(g->bonus, 0, sizeof g->bonus);       /* os efeitos das cartas valem so na rodada */
    memset(g->escudo, 0, sizeof g->escudo);
    memset(g->destino, 0, sizeof g->destino);
    memset(g->negocio, 0, sizeof g->negocio);
    memset(g->repete, 0, sizeof g->repete);
    memset(g->gratis, 0, sizeof g->gratis);
    g->vez = EU;
    carregar(g);
}

void game_reset(Game *g, unsigned int seed)
{
    memset(g, 0, sizeof *g);
    g->seed = seed;
    g->rodada = 1;
    g->escolhido = -1;
    g->ultima_carta[0] = g->ultima_carta[1] = -1;
    nova_rodada(g);
}

static const char *const nome_carta[NCARTAS_JOGO] = {
    "Última esperança", "Bala carregada", "Sobrevivente", "Sorte do dealer", "Interferência",
    "Reviravolta", "Contrato mortal", "Último negócio", "Destino invertido", "Coringa", "Recomeço",
    "Sangue Frio", "Mãos Ligeiras", "Último Suspiro", "Visão Parcial", "Munição Extra", "Troca",
    "Segunda Chance", "Curativo", "Sorte Pequena", "Escudo Fraco", "Dano Duplo" };

static int itens_total(const Game *g, int p)
{
    int s = 0;
    for (int i = 0; i < NITENS; i++) s += g->item[p][i];
    return s;
}

static int cartas_na_mao(const Game *g, int p)
{
    int n = 0;
    for (int s = 0; s < NSLOT_CARTA; s++) n += g->cslot[p][s] != 0;
    return n;
}

/* da n itens aleatorios, nos quadrados livres */
static void dar_itens(Game *g, int p, int n)
{
    for (int k = 0; k < n && itens_total(g, p) < MAX_ITENS; k++) {
        int q = 0;
        while (q < MAX_ITENS && g->slot[p][q]) q++;
        if (q == MAX_ITENS) break;
        int it = sorteio(g, NITENS);
        g->item[p][it]++;
        g->slot[p][q] = it + 1;
    }
}

/* mostra o tipo da proxima bala a quem usou (lupa e Visao Parcial) */
static void espiar_proxima(Game *g, int p)
{
    if (g->duelo) {                  /* tela dividida: o resultado fica escondido */
        g->visto = g->bala[g->pos];
        diz(g, "Segure Y para espiar.");
    } else if (p == EU) {
        diz(g, g->bala[g->pos] ? "O próximo cartucho é REAL." : "O próximo cartucho é FESTIM.");
    } else {
        g->visto = g->bala[g->pos];
    }
}

/* a carta c pode ser usada agora por p? */
static int carta_ok(const Game *g, int p, int c)
{
    switch (c) {
    case C_ULTIMA:   return g->vida[p] == 1;
    case C_BALA:     return !g->bonus[p];
    case C_SOBREV:   return !g->escudo[p];
    case C_DEALER:   return itens_total(g, p) < MAX_ITENS;
    case C_INTERF:   return g->bonus[!p] || g->escudo[!p] || g->destino[!p] || g->negocio[!p]
                            || g->repete[!p] || g->gratis[!p];
    case C_REVIRA:   return !g->rev_usada[p] && g->vida[p] != g->vida[!p];
    case C_CONTRATO: return !g->bonus[p] && g->vida[p] > 1;
    case C_NEGOCIO:  return !g->negocio[p];
    case C_DESTINO:  return !g->destino[p];
    case C_CORINGA: {
        int u = g->ultima_carta[!p];
        return u >= 0 && u != C_CORINGA && carta_ok(g, p, u);
    }
    case C_RECOMECO: return g->vida[p] < g->vida_max;
    case C_SANGUE:
    case C_CURATIVO: return g->vida[p] < g->vida_max;
    case C_MAOS:     return !g->gratis[p] && itens_total(g, p) > 0;
    case C_SUSPIRO:  return !g->destino[p];
    case C_VISAO:    return g->pos < g->total;
    case C_MUNICAO:  return itens_total(g, p) < MAX_ITENS;
    case C_TROCA:    return cartas_na_mao(g, p) >= 2;      /* esta carta + outra para trocar */
    case C_SEGUNDA:  return !g->repete[p];
    case C_SORTE:    return 1;
    case C_ESCUDO:   return !g->escudo[p];
    case C_DANO:     return !g->bonus[p];
    }
    return 0;
}

static void efeito_carta(Game *g, int p, int c)
{
    switch (c) {
    case C_ULTIMA:
        if (g->vida[p] < g->vida_max) g->vida[p]++;
        diz(g, "Recuperou 1 de vida.");
        break;
    case C_BALA:
        g->bonus[p] += 2;
        diz(g, "O próximo tiro real causa +2 de dano.");
        break;
    case C_SOBREV:
        g->escudo[p] = 1;
        diz(g, "Vai ignorar o próximo ponto de dano.");
        break;
    case C_DEALER:
        dar_itens(g, p, 2);
        diz(g, "Recebeu itens novos.");
        break;
    case C_INTERF:
        if (g->bonus[!p]) g->bonus[!p] = 0;
        else if (g->escudo[!p]) g->escudo[!p] = 0;
        else if (g->destino[!p]) g->destino[!p] = 0;
        else if (g->negocio[!p]) g->negocio[!p] = 0;
        else if (g->repete[!p]) g->repete[!p] = 0;
        else g->gratis[!p] = 0;
        diz(g, "O efeito da carta do rival foi cancelado.");
        break;
    case C_REVIRA: {
        int x = g->vida[p];
        g->vida[p] = g->vida[!p];
        g->vida[!p] = x;
        g->rev_usada[p] = 1;
        diz(g, "As vidas foram trocadas!");
        break;
    }
    case C_CONTRATO:
        g->bonus[p] += 2;
        g->vida[p]--;
        diz(g, "Próximo tiro real: +2 de dano. Custou 1 de vida.");
        break;
    case C_NEGOCIO:
        g->negocio[p] = 1;
        diz(g, "Se vencer a rodada, ganha 8 fichas.");
        break;
    case C_DESTINO:
        g->destino[p] = 1;
        diz(g, "Não cai com um único golpe.");
        break;
    case C_CORINGA:
        diz(g, "Copiou a carta do rival.");
        efeito_carta(g, p, g->ultima_carta[!p]);
        break;
    case C_RECOMECO:
        g->vida[p] += 2;
        if (g->vida[p] > g->vida_max) g->vida[p] = g->vida_max;
        memset(g->item[p], 0, sizeof g->item[p]);
        memset(g->slot[p], 0, sizeof g->slot[p]);
        diz(g, "Recuperou 2 de vida e perdeu os itens.");
        break;
    case C_SANGUE:
    case C_CURATIVO:
        if (g->vida[p] < g->vida_max) g->vida[p]++;
        diz(g, "Recuperou 1 de vida.");
        break;
    case C_MAOS:
        g->gratis[p] = 1;
        diz(g, "O próximo item usado não será gasto.");
        break;
    case C_SUSPIRO:
        g->destino[p] = 1;
        diz(g, "Vai sobreviver a um golpe fatal.");
        break;
    case C_VISAO:
        espiar_proxima(g, p);
        break;
    case C_MUNICAO:
        dar_itens(g, p, 1);
        diz(g, "Recebeu 1 item novo.");
        break;
    case C_TROCA:
        for (int q = 0; q < NSLOT_CARTA; q++) {
            int velha = g->cslot[p][q] - 1;
            if (velha < 0) continue;
            int nova = sorteio(g, NCARTAS_JOGO - 1);
            if (nova >= velha) nova++;            /* nunca a mesma carta */
            g->cslot[p][q] = nova + 1;
            diz(g, "Trocou uma carta da mão por outra aleatória.");
            break;
        }
        break;
    case C_SEGUNDA:
        g->repete[p] = 1;
        diz(g, "Depois do próximo tiro, joga de novo.");
        break;
    case C_SORTE:
        g->ganho[p] += 1;
        diz(g, "Ganhou 1 ficha.");
        break;
    case C_ESCUDO:
        g->escudo[p] = 1;
        diz(g, "O próximo dano será reduzido em 1.");
        break;
    case C_DANO:
        g->bonus[p] += 1;
        diz(g, "O próximo tiro real causa +1 de dano.");
        break;
    }
}

static void usar_carta(Game *g, int s)
{
    int p = g->vez, c = g->cslot[p][s] - 1;
    char t[96];
    g->cslot[p][s] = 0;
    g->evc++;
    g->evc_quem = p;
    g->evc_carta = c;
    if (g->duelo) snprintf(t, sizeof t, "%s usou a carta %s.", jogador(p), nome_carta[c]);
    else snprintf(t, sizeof t, "%s a carta %s.", p == EU ? "Você usou" : "O coelho usou", nome_carta[c]);
    diz(g, t);
    int copiada = c == C_CORINGA ? g->ultima_carta[!p] : c;
    efeito_carta(g, p, c);
    g->ultima_carta[p] = copiada;
}

int game_pode(const Game *g, int a)
{
    if (g->fim || a < 0 || a >= NACOES) return 0;
    if (a < A_ITEM) return 1;
    if (a >= A_CARTA) {
        int c = g->cslot[g->vez][a - A_CARTA] - 1;
        return c >= 0 && c < NCARTAS_JOGO && carta_ok(g, g->vez, c);
    }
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
    if (g->gratis[p]) {
        g->gratis[p] = 0;            /* Maos Ligeiras: o item continua no quadrado */
    } else {
        g->item[p][it]--;
        /* esvazia o quadrado escolhido; sem escolha (computador), o primeiro com esse item */
        int q = g->escolhido;
        if (q < 0 || q >= MAX_ITENS || g->slot[p][q] != it + 1)
            for (q = 0; q < MAX_ITENS - 1 && g->slot[p][q] != it + 1; q++) {}
        g->slot[p][q] = 0;
    }
    g->escolhido = -1;
    g->evi++;
    g->evi_quem = p;
    g->evi_tipo = it;
    g->evi_val = g->bala[g->pos];
    if (g->duelo) snprintf(t, sizeof t, "%s usou %s.", jogador(p), nome_item[it]);
    else snprintf(t, sizeof t, "%s %s.", p == EU ? "Você usou" : "O coelho usou", nome_item[it]);
    diz(g, t);
    if (it == LUPA) {
        espiar_proxima(g, p);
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
    if (a >= A_CARTA) {
        usar_carta(g, a - A_CARTA);
        return 1;
    }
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
    int vida_antes = g->vida[alvo];
    if (real) {
        int dano = (g->serrada ? 2 : 1) + g->bonus[p];
        g->bonus[p] = 0;
        if (g->escudo[alvo]) {
            g->escudo[alvo] = 0;
            dano--;
            diz(g, "O escudo absorveu 1 de dano.");
        }
        if (dano > 0 && g->vida[alvo] - dano <= 0 && g->destino[alvo]) {
            g->destino[alvo] = 0;
            g->vida[alvo] = 1;
            diz(g, "Destino invertido: sobreviveu ao golpe!");
        } else {
            g->vida[alvo] -= dano;
        }
    }
    g->ev_dano = vida_antes - (g->vida[alvo] > 0 ? g->vida[alvo] : 0);
    g->serrada = 0;
    g->visto = -1;
    g->ev++;
    g->ev_quem = p;
    g->ev_alvo = alvo;
    g->ev_real = real;

    if (g->vida[alvo] <= 0) {
        g->vida[alvo] = 0;
        if (g->negocio[!alvo]) {
            g->ganho[!alvo] += 8;
            diz(g, "Último negócio: +8 fichas!");
        }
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
            }
        } else if (alvo == RIVAL && g->rodada < RODADAS) {
            g->rodada++;
            diz(g, "Você venceu a rodada!");
            nova_rodada(g);
        } else {
            g->fim = 1;
            g->vencedor = !alvo;
        }
        return 1;
    }
    /* festim em si mesmo mantem a vez */
    if (real || a == A_OUTRO) {
        if (g->repete[p]) {
            g->repete[p] = 0;
            diz(g, "Segunda chance: joga de novo!");
        } else {
            passar_vez(g);
        }
    }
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
