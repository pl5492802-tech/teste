#include <math.h>
#include <stdint.h>
#include "sintese.h"

#define PI2 6.2831853f
/* gravacoes: geradas na compilacao a partir de tiro.bin, lupa.bin e cigarro.bin */
extern const short tiro_dados[], lupa_dados[], cigarro_dados[];
extern const int tiro_n, lupa_n, cigarro_n;
enum {
    BATIDA = SOM_TAXA * 60 / 128,            /* 128 batidas por minuto */
    COMPASSO = BATIDA * 4,
    MUSICA_N = COMPASSO * 16,                /* 30 segundos, repete sem emenda */
    EFEITOS_N = SOM_TAXA * 32,
    VOZES = 12, FILA = 32,
};

static float tela[MUSICA_N];                 /* rascunho onde cada som e montado */
static int16_t musica[MUSICA_N], efeitos[EFEITOS_N];
static struct { int ini, n; } som[SOM_TOTAL];
static int tela_n, usado, emenda;             /* emenda: o que passa do fim volta ao comeco */
static uint32_t semente = 0x1234567;

static float ruido(void)
{
    semente ^= semente << 13;
    semente ^= semente >> 17;
    semente ^= semente << 5;
    return (float)(semente & 0xFFFF) / 32768.0f - 1.0f;
}

static int seg(float s) { return (int)(s * SOM_TAXA); }

enum { SENO, QUADRADA, SERRA_ONDA, TRIANGULO };

/* nota que vai de f0 a f1; ataque em segundos; queda = quao rapido some (0 = nao some).
   Passa do fim e volta ao comeco, para a musica emendar. */
static void nota(int ini, float dur, float f0, float f1, int onda, float vol, float ataque, float queda)
{
    int n = seg(dur), at = seg(ataque) + 1, solta = seg(0.012f);
    float fase = 0;
    for (int i = 0; i < n; i++) {
        float p = (float)i / n, f = f0 + (f1 - f0) * p;
        fase += f / SOM_TAXA;
        fase -= (int)fase;
        float v = onda == SENO ? sinf(PI2 * fase) : onda == QUADRADA ? (fase < 0.5f ? 0.7f : -0.7f)
                : onda == SERRA_ONDA ? 2 * fase - 1 : 1 - 4 * fabsf(fase - 0.5f);
        float e = i < at ? (float)i / at : 1;
        if (n - i < solta) e *= (float)(n - i) / solta;
        if (queda > 0) e *= expf(-queda * i / SOM_TAXA);
        if (!emenda && ini + i >= tela_n) break;
        tela[(ini + i) % tela_n] += v * e * vol;
    }
}

/* chiado filtrado: grave de 0 a 1 (1 = sem filtro), agudo corta o que for grave */
static void chiado(int ini, float dur, float vol, float grave, float agudo, float ataque, float queda)
{
    int n = seg(dur), at = seg(ataque) + 1, solta = seg(0.012f);
    float baixo = 0, base = 0;
    for (int i = 0; i < n; i++) {
        baixo += grave * (ruido() - baixo);
        base += agudo * (baixo - base);
        float v = agudo > 0 ? baixo - base : baixo;
        float e = i < at ? (float)i / at : 1;
        if (n - i < solta) e *= (float)(n - i) / solta;
        if (queda > 0) e *= expf(-queda * i / SOM_TAXA);
        if (!emenda && ini + i >= tela_n) break;
        tela[(ini + i) % tela_n] += v * e * vol;
    }
}

/* peca mecanica: um estalo seco e curto, sem ficar soando */
static void estalo(int ini, float vol)
{
    chiado(ini, 0.025f, vol, 0.6f, 0.12f, 0, 150);
}

static void limpar(int n)
{
    tela_n = n;
    emenda = n == MUSICA_N;
    for (int i = 0; i < n; i++) tela[i] = 0;
}

/* copia o rascunho para dest, com o ponto mais alto em "pico" */
static void gravar(int16_t *dest, float pico)
{
    float m = 0.0001f;
    for (int i = 0; i < tela_n; i++) if (fabsf(tela[i]) > m) m = fabsf(tela[i]);
    for (int i = 0; i < tela_n; i++) dest[i] = (int16_t)(tela[i] / m * pico * 32767);
}

static void efeito(int id, float pico)
{
    som[id].ini = usado;
    som[id].n = tela_n;
    for (int i = 0; i < seg(0.01f); i++) tela[tela_n - 1 - i] *= (float)i / seg(0.01f);   /* sem estalo no fim */
    gravar(efeitos + usado, pico);
    usado += tela_n;
}

/* serrote: chiado em dentadas, uma passada de ida ou volta */
static void serrada_som(float t, float dur, int ida)
{
    int n = seg(dur), ini = seg(t);
    float baixo = 0, base = 0, dente = 0, passo = ida ? 125.0f : 95.0f;
    for (int i = 0; i < n && ini + i < tela_n; i++) {
        float p = (float)i / n, forca = sinf(3.14159f * p);
        dente += passo * (0.6f + 0.6f * forca) / SOM_TAXA;
        dente -= (int)dente;
        baixo += (ida ? 0.75f : 0.5f) * (ruido() - baixo);
        base += 0.12f * (baixo - base);
        float morde = (1 - dente) * (1 - dente);
        tela[ini + i] += ((baixo - base) * (0.25f + 1.6f * morde) + (morde - 0.3f) * 0.35f) * forca;
    }
}

/* reflexos da sala: repete o que ja esta no rascunho, cada vez mais fraco */
static void eco(float atraso, float volume)
{
    for (int i = seg(atraso); i < tela_n; i++) tela[i] += tela[i - seg(atraso)] * volume;
}

/* um som que veio de um arquivo gravado */
static void gravacao(int id, const short *dados, int n, float pico)
{
    limpar(n);
    for (int i = 0; i < n; i++) tela[i] = dados[i] / 32768.0f;
    efeito(id, pico);
}

/* gole de suco em lata: a bolha sobe (glu), a garganta desce (glub) e o liquido chia */
static void gole(float t, float vol)
{
    int ini = seg(t);
    float f = 250 + 70 * fabsf(ruido());
    nota(ini, 0.06f, f, f * 2.4f, SENO, 0.7f * vol, 0.004f, 30);
    nota(ini + seg(0.05f), 0.10f, f * 0.7f, f * 0.4f, SENO, 0.9f * vol, 0.006f, 22);
    nota(ini + seg(0.02f), 0.05f, 700, 1500, SENO, 0.15f * vol, 0.003f, 50);
    chiado(ini, 0.13f, 0.5f * vol, 0.18f, 0.02f, 0.01f, 14);
}

static void criar_tiro_e_itens(void)
{
    gravacao(SOM_TIRO, tiro_dados, tiro_n, 0.99f);
    gravacao(SOM_ITEM + LUPA, lupa_dados, lupa_n, 0.9f);
    gravacao(SOM_ITEM + CURATIVO, cigarro_dados, cigarro_n, 0.9f);

    /* cerveja: anel da lata, gas, quatro goles de suco, um "ah", a lata desce e o cartucho bate na mesa */
    limpar(seg(2.0f));
    estalo(0, 0.5f); chiado(seg(0.03f), 0.06f, 1.8f, 1, 0.15f, 0, 40);
    chiado(seg(0.07f), 0.3f, 0.9f, 0.85f, 0.35f, 0.01f, 10);
    gole(0.50f, 1.0f); gole(0.72f, 0.9f); gole(0.93f, 1.0f); gole(1.13f, 0.8f);
    chiado(seg(1.28f), 0.16f, 0.22f, 0.5f, 0.05f, 0.04f, 8);
    nota(seg(1.50f), 0.09f, 210, 110, SENO, 0.8f, 0, 35); estalo(seg(1.50f), 0.35f);
    estalo(seg(1.66f), 0.18f); estalo(seg(1.75f), 0.09f);
    efeito(SOM_ITEM + LATA, 0.75f);

    /* algema: corrente balancando e o fecho com catraca */
    limpar(seg(1.8f));
    for (int k = 0; k < 16; k++)
        estalo(seg(0.048f * k + 0.012f * ruido() + 0.012f), 0.16f + 0.012f * k);
    for (int k = 0; k < 5; k++) { estalo(seg(0.83f + 0.028f * k), 0.35f); chiado(seg(0.83f + 0.028f * k), 0.012f, 0.7f, 0.9f, 0.3f, 0, 200); }
    estalo(seg(0.99f), 1.1f); nota(seg(0.99f), 0.14f, 160, 80, SENO, 0.8f, 0, 25);
    eco(0.09f, 0.18f);
    efeito(SOM_ITEM + ALGEMA, 0.75f);

    /* serra: seis passadas no ritmo da animacao, o cano estala e cai no chao */
    limpar(seg(2.0f));
    for (int k = 0; k < 6; k++) serrada_som(0.12f + 0.148f * k, 0.145f, !(k & 1));
    chiado(seg(1.00f), 0.1f, 2.0f, 0.7f, 0.05f, 0, 28); estalo(seg(1.00f), 0.9f);
    estalo(seg(1.38f), 1.0f); estalo(seg(1.39f), 0.5f); nota(seg(1.38f), 0.15f, 150, 70, SENO, 0.8f, 0, 25);
    estalo(seg(1.56f), 0.45f); estalo(seg(1.68f), 0.2f);
    efeito(SOM_ITEM + SERRA, 0.85f);

    /* inversor: choque que sobe, os cartuchos trocam e travam */
    limpar(seg(1.7f));
    nota(0, 0.5f, 130, 1250, SERRA_ONDA, 0.35f, 0.04f, 0); nota(seg(0.5f), 0.5f, 1250, 130, SERRA_ONDA, 0.35f, 0, 0);
    nota(0, 1.0f, 60, 60, QUADRADA, 0.22f, 0.05f, 0);
    for (int k = 0; k < 34; k++) chiado(seg(0.029f * k), 0.009f, 0.25f + 0.5f * fabsf(ruido()), 1, 0.4f, 0, 220);
    estalo(seg(1.01f), 0.9f); nota(seg(1.04f), 0.3f, 330, 330, QUADRADA, 0.3f, 0, 9); nota(seg(1.17f), 0.4f, 660, 660, QUADRADA, 0.3f, 0, 8);
    efeito(SOM_ITEM + INVERSOR, 0.6f);

    /* celular: teclas, chamando e uma voz chiada no fone */
    limpar(seg(1.8f));
    { static const float a[5] = { 697, 770, 852, 697, 941 }, b[5] = { 1209, 1336, 1477, 1477, 1336 };
      for (int k = 0; k < 5; k++) { nota(seg(0.09f * k), 0.065f, a[k], a[k], SENO, 0.5f, 0.003f, 0);
                                    nota(seg(0.09f * k), 0.065f, b[k], b[k], SENO, 0.5f, 0.003f, 0); } }
    for (int k = 0; k < 2; k++) { nota(seg(0.52f + 0.24f * k), 0.17f, 425, 425, SENO, 0.6f, 0.008f, 0);
                                  nota(seg(0.52f + 0.24f * k), 0.17f, 480, 480, SENO, 0.4f, 0.008f, 0); }
    for (int k = 0; k < 7; k++) {
        float f = 210 + 90 * fabsf(ruido()), t = 1.04f + 0.09f * k;
        nota(seg(t), 0.075f, f, f * (k & 1 ? 1.3f : 0.8f), SERRA_ONDA, 0.3f, 0.012f, 4);
        chiado(seg(t), 0.075f, 0.18f, 0.5f, 0.25f, 0.01f, 0);
    }
    efeito(SOM_ITEM + CELULAR, 0.6f);
}

static void criar_efeitos(void)
{
#define NOVO(dur) limpar(seg(dur))
    NOVO(0.06f); nota(0, 0.05f, 620, 540, QUADRADA, 1, 0, 60); efeito(SOM_MOVE, 0.22f);
    NOVO(0.18f); nota(0, 0.07f, 520, 520, QUADRADA, 1, 0, 30); nota(seg(0.06f), 0.11f, 780, 780, QUADRADA, 1, 0, 25); efeito(SOM_OK, 0.28f);
    NOVO(0.18f); nota(0, 0.07f, 520, 520, QUADRADA, 1, 0, 30); nota(seg(0.06f), 0.11f, 330, 330, QUADRADA, 1, 0, 25); efeito(SOM_VOLTA, 0.28f);
    NOVO(0.2f); chiado(0, 0.12f, 0.6f, 0.35f, 0.08f, 0.05f, 12); estalo(seg(0.1f), 0.5f); efeito(SOM_MIRA, 0.35f);
    /* engatilhar a espingarda: duas travas */
    NOVO(0.5f); chiado(0, 0.07f, 1, 0.5f, 0.05f, 0, 35); estalo(seg(0.02f), 0.5f);
    chiado(seg(0.22f), 0.09f, 1, 0.6f, 0.05f, 0, 30); estalo(seg(0.24f), 0.6f); efeito(SOM_ARMA, 0.55f);
    NOVO(0.3f); estalo(0, 0.8f); chiado(0, 0.02f, 1, 1, 0.4f, 0, 120); nota(0, 0.08f, 190, 150, SENO, 0.5f, 0, 40); efeito(SOM_CLIQUE, 0.55f);
    NOVO(0.9f); for (int k = 0; k < 4; k++) nota(seg(0.17f * k), 0.11f, 880 - 90 * k, 880 - 90 * k, QUADRADA, 1, 0, 6);
    nota(seg(0.68f), 0.2f, 140, 90, SERRA_ONDA, 0.8f, 0, 8); efeito(SOM_DANO, 0.4f);
    criar_tiro_e_itens();
    /* caixas */
    NOVO(0.8f); estalo(0, 0.8f); nota(seg(0.08f), 0.55f, 95, 170, SERRA_ONDA, 0.3f, 0.1f, 2);
    chiado(seg(0.08f), 0.55f, 0.35f, 0.2f, 0.03f, 0.2f, 3); chiado(seg(0.6f), 0.15f, 1, 0.1f, 0, 0, 20); efeito(SOM_BAU_ABRE, 0.5f);
    NOVO(0.5f); nota(0, 0.25f, 170, 90, SERRA_ONDA, 0.25f, 0.03f, 6); nota(seg(0.18f), 0.25f, 110, 45, SENO, 1, 0, 14);
    chiado(seg(0.18f), 0.2f, 1, 0.2f, 0, 0, 22); estalo(seg(0.2f), 0.5f); efeito(SOM_BAU_FECHA, 0.6f);
    NOVO(0.2f); chiado(0, 0.14f, 1, 0.25f, 0.03f, 0.02f, 18); nota(0, 0.1f, 240, 330, SENO, 0.5f, 0.01f, 20); efeito(SOM_PEGA, 0.4f);
    NOVO(0.2f); nota(0, 0.14f, 170, 80, SENO, 1, 0, 28); chiado(0, 0.05f, 0.8f, 0.4f, 0.04f, 0, 60); efeito(SOM_GUARDA, 0.5f);
    NOVO(0.45f); chiado(0, 0.3f, 0.7f, 0.12f, 0.02f, 0.1f, 6); estalo(seg(0.02f), 0.6f); efeito(SOM_CAIXA_ABRE, 0.45f);
    NOVO(0.18f); estalo(0, 0.7f); nota(0, 0.1f, 330, 260, SENO, 0.5f, 0, 35); efeito(SOM_BALA, 0.35f);
    NOVO(0.35f); nota(0, 0.2f, 130, 60, SENO, 1, 0, 18); estalo(seg(0.03f), 0.6f); efeito(SOM_CAIXA_FECHA, 0.5f);
    NOVO(1.9f); { static const float f[5] = { 294, 349, 440, 587, 880 };
        for (int k = 0; k < 5; k++) { nota(seg(0.16f * k), k == 4 ? 1.1f : 0.22f, f[k], f[k], QUADRADA, 0.5f, 0.01f, 2);
                                      nota(seg(0.16f * k), k == 4 ? 1.1f : 0.22f, f[k] / 2, f[k] / 2, TRIANGULO, 0.6f, 0.01f, 2); } }
    efeito(SOM_VITORIA, 0.45f);
    NOVO(2.6f); { static const float f[4] = { 294, 277, 262, 147 };
        for (int k = 0; k < 4; k++) { nota(seg(0.38f * k), k == 3 ? 1.4f : 0.36f, f[k], f[k] * (k == 3 ? 0.9f : 1), SERRA_ONDA, 0.4f, 0.02f, 1.2f);
                                      nota(seg(0.38f * k), k == 3 ? 1.4f : 0.36f, f[k] / 2, f[k] / 2, SENO, 0.7f, 0.02f, 1.2f); } }
    efeito(SOM_DERROTA, 0.5f);
#undef NOVO
}

/* nota MIDI para Hz */
static float hz(int n) { return 440.0f * powf(2.0f, (n - 69) / 12.0f); }

/* satura o rascunho, para o som ficar sujo */
static void sujar(float ganho)
{
    for (int i = 0; i < tela_n; i++) tela[i] = tanhf(tela[i] * ganho);
}

/* so o bumbo (tum tum) e a linha de baixo em mi, sem parar */
static void criar_musica(void)
{
    enum { PASSO = BATIDA / 4 };             /* semicolcheia */
    /* nota do baixo em cada semicolcheia de 2 compassos; 0 = silencio (onde cai o bumbo) */
    static const int linha[32] = { 0, 28, 28, 28,  0, 28, 40, 28,  0, 28, 28, 31,  0, 28, 29, 28,
                                   0, 28, 28, 28,  0, 40, 28, 28,  0, 31, 28, 29,  0, 34, 33, 29 };
    limpar(MUSICA_N);
    for (int c = 0; c < 16; c++) {
        int ini = c * COMPASSO;
        for (int p = 0; p < 16; p++) {
            int n = linha[(c % 2) * 16 + p];
            if (!n) continue;
            float f = hz(n), v = p % 4 == 2 ? 0.42f : 0.32f;
            nota(ini + p * PASSO, 0.11f, f, f, SERRA_ONDA, v * 0.55f, 0.004f, 14);
            nota(ini + p * PASSO, 0.12f, f, f, QUADRADA, v * 0.25f, 0.004f, 18);
            nota(ini + p * PASSO, 0.13f, f, f, SENO, v, 0.004f, 8);
        }
        for (int b = 0; b < 4; b++)
            nota(ini + b * BATIDA, 0.30f, 165, 41, SENO, 1.25f, 0.001f, 9);
    }
    sujar(1.5f);
    gravar(musica, 0.85f);
}

void sintese_criar(void)
{
    usado = 0;
    criar_efeitos();
    criar_musica();
}

/* ---------- mistura ---------- */
static int fila[FILA];
static unsigned fila_poe, fila_tira;       /* o jogo escreve em um, o audio no outro */
static int vol_musica = 2, vol_efeitos = 3;
static struct { int id, pos; } voz[VOZES];
static int voz_ligada[VOZES];
static int pos_musica;
static float abafa = 1, vm_atual, anterior;

void som_tocar(int id)
{
    unsigned p = fila_poe, t = __atomic_load_n(&fila_tira, __ATOMIC_ACQUIRE);
    if (id < 0 || id >= SOM_TOTAL || p - t >= FILA) return;
    fila[p % FILA] = id;
    __atomic_store_n(&fila_poe, p + 1, __ATOMIC_RELEASE);
}

void som_volume(int m, int e)
{
    __atomic_store_n(&vol_musica, m, __ATOMIC_RELAXED);
    __atomic_store_n(&vol_efeitos, e, __ATOMIC_RELAXED);
}

void som_misturar(float *saida, int n)
{
    static const float nivel[4] = { 0, 0.3f, 0.6f, 1.0f };
    unsigned poe = __atomic_load_n(&fila_poe, __ATOMIC_ACQUIRE);
    for (unsigned t = fila_tira; t != poe; t++) {
        int id = fila[t % FILA], v = 0;
        for (int i = 0; i < VOZES; i++) {        /* voz livre; senao, a mais adiantada */
            if (!voz_ligada[i]) { v = i; break; }
            if (voz[i].pos > voz[v].pos) v = i;
        }
        voz[v].id = id;
        voz[v].pos = 0;
        voz_ligada[v] = 1;
        if (id == SOM_TIRO) abafa = 0.1f;      /* a musica baixa no tiro e volta aos poucos */
        if (id == SOM_VITORIA || id == SOM_DERROTA) abafa = 0.2f;
        if (id >= SOM_ITEM && id < SOM_ITEM + NITENS && abafa > 0.35f) abafa = 0.35f;
        __atomic_store_n(&fila_tira, t + 1, __ATOMIC_RELEASE);
    }
    float vm = 0.55f * nivel[__atomic_load_n(&vol_musica, __ATOMIC_RELAXED) & 3];
    float ve = nivel[__atomic_load_n(&vol_efeitos, __ATOMIC_RELAXED) & 3];
    /* o som e criado a 24 kHz: cada amostra vira duas a 48 kHz */
    for (int i = 0; i + 1 < n; i += 2) {
        vm_atual += (vm - vm_atual) * 0.002f;
        if (abafa < 1) abafa += 1.0f / (SOM_TAXA * 2.5f);
        float s = musica[pos_musica] / 32768.0f * vm_atual * abafa;
        if (++pos_musica >= MUSICA_N) pos_musica = 0;
        for (int k = 0; k < VOZES; k++) {
            if (!voz_ligada[k]) continue;
            s += efeitos[som[voz[k].id].ini + voz[k].pos] / 32768.0f * ve;
            if (++voz[k].pos >= som[voz[k].id].n) voz_ligada[k] = 0;
        }
        if (s > 1) s = 1;
        if (s < -1) s = -1;
        saida[i] = (anterior + s) * 0.5f;
        saida[i + 1] = s;
        anterior = s;
    }
}
