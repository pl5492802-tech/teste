#include "loja.h"

/* As raridades das 6 primeiras cartas nao vieram no pedido: Ultima esperanca e Bala carregada
   ficaram Comuns, Sobrevivente e Sorte do dealer Raras, Interferencia e Reviravolta Epicas.
   Mude aqui se quiser outra ordem. Precos: Comum 2-3, Rara 4-5, Epica 6-8, Lendaria 10. */
static const Carta cartas[NCARTAS] = {
    { "Última esperança", "Se estiver com 1 de vida, recupera 1 de vida.", RAR_COMUM, 2 },
    { "Bala carregada", "Próximo tiro causa +2 de dano.", RAR_COMUM, 3 },
    { "Sobrevivente", "Ignora o próximo ponto de dano recebido.", RAR_RARA, 4 },
    { "Sorte do dealer", "Recebe 2 itens aleatórios.", RAR_RARA, 5 },
    { "Interferência", "Cancela o efeito de uma carta adversária.", RAR_EPICA, 6 },
    { "Reviravolta", "Troca sua vida atual com a do adversário, limitada a uma utilização.", RAR_EPICA, 8 },
    { "Contrato mortal", "Seu próximo tiro causa +2 de dano, mas você perde 1 de vida.", RAR_LENDARIA, 10 },
    { "Último negócio", "Se vencer a rodada atual, ganha 8 fichas.", RAR_LENDARIA, 10 },
    { "Destino invertido", "Impede que você seja eliminado por um único golpe.", RAR_LENDARIA, 10 },
    { "Coringa", "Copia o efeito da última carta usada pelo adversário.", RAR_LENDARIA, 10 },
    { "Recomeço", "Recupera 2 de vida, mas perde todos os itens guardados.", RAR_LENDARIA, 10 },
};
static const char *const nome_rar[N_RARIDADES] = { "COMUM", "RARA", "ÉPICA", "LENDÁRIA" };
static const int chance[N_RARIDADES] = { 55, 28, 13, 4 };       /* soma 100 */

const Carta *loja_carta(int i) { return &cartas[i]; }
const char *loja_raridade(int r) { return nome_rar[r]; }
int loja_chance(int r) { return chance[r]; }

static unsigned int sorteio(Loja *l, unsigned int n)
{
    l->seed = l->seed * 1103515245u + 12345u;
    return (l->seed >> 16) % n;
}

void loja_sincronizar(Loja *l, Save *sv)
{
    if (!sv->loja_ok) {
        sv->loja_ok = 1;
        sv->fichas = FICHAS_INICIAIS;
    }
    l->fichas = sv->fichas;
    for (int i = 0; i < NCARTAS; i++) l->cartas[i] = sv->cartas[i];
}

/* raridade pela chance; depois uma carta qualquer dessa raridade */
static int sortear_carta(Loja *l)
{
    int r = RAR_COMUM, x = (int)sorteio(l, 100), acum = 0;
    for (int i = 0; i < N_RARIDADES; i++) {
        acum += chance[i];
        if (x < acum) { r = i; break; }
    }
    int n = 0;
    for (int i = 0; i < NCARTAS; i++) n += cartas[i].raridade == r;
    int k = (int)sorteio(l, (unsigned)n);
    for (int i = 0; i < NCARTAS; i++)
        if (cartas[i].raridade == r && k-- == 0) return i;
    return 0;
}

void loja_renovar(Loja *l, unsigned int seed)
{
    l->seed = seed * 2654435761u + 977u;
    for (int s = 0; s < LOJA_SLOTS; s++) {
        l->estoque[s] = sortear_carta(l);     /* pode repetir: assim as chances saem exatas */
        l->vendido[s] = 0;
    }
    l->sel = 0;
    l->pronta = 1;
}

static void avisar(Loja *l, int a)
{
    l->aviso = a;
    l->aviso_t = 150;
}

int loja_comprar(Loja *l, Save *sv)
{
    int s = l->sel, c = l->estoque[s];
    if (l->vendido[s]) { avisar(l, AV_VENDIDA); return 0; }
    if (sv->cartas[c] >= LOJA_MAX_CARTA) { avisar(l, AV_LIMITE); return 0; }
    if (sv->fichas < (uint32_t)cartas[c].preco) { avisar(l, AV_SEM_FICHAS); return 0; }
    sv->fichas -= (uint32_t)cartas[c].preco;
    sv->cartas[c]++;
    l->vendido[s] = 1;
    loja_sincronizar(l, sv);
    avisar(l, AV_COMPROU);
    return 1;
}

int loja_renovar_pago(Loja *l, Save *sv, unsigned int seed)
{
    if (sv->fichas < LOJA_RENOVAR) { avisar(l, AV_SEM_FICHAS); return 0; }
    sv->fichas -= LOJA_RENOVAR;
    loja_renovar(l, seed);
    loja_sincronizar(l, sv);
    avisar(l, AV_RENOVADA);
    return 1;
}

/* 1 ficha por rodada ganha, +3 pela vitoria; o duelo local da 2 fichas a quem jogar */
void loja_premio(Save *sv, int rodadas_ganhas, int venceu, int duelo)
{
    uint32_t f = duelo ? 2u : (uint32_t)rodadas_ganhas + (venceu ? 3u : 0u);
    sv->fichas += f;
    if (sv->fichas > LOJA_MAX_FICHAS) sv->fichas = LOJA_MAX_FICHAS;
}
