// Jogo de roleta para o Aurora (console RGH/JTAG), feito com o xsdk. Menu, controles e animacoes.
#include <stdint.h>
#include <stdio.h>

#include "gfx.h"
#include "save.h"
#include "som.h"
#include "sons.h"
#include "ui.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/text.h"

static Save sv;                       /* estatisticas e configuracoes gravadas */

static Ui u = { .velocidade = 1, .vibracao = 1, .anim = -1, .item_anim = -1, .cx_anim = -1, .cam_anim = -1,
                .musica = 2, .efeitos = 3, .tela = TELA_INTRO };

static int ler(int n, uint16_t *botoes)
{
    INPUT_STATE c = { 0 };
    *botoes = 0;
    if (XamInputGetState(n, 0, &c) != ERROR_SUCCESS) return 0;
    uint16_t b = c.gamepad.buttons;
    int x = c.gamepad.thumb_lx, y = c.gamepad.thumb_ly;
    if (x * (x < 0 ? -1 : 1) > y * (y < 0 ? -1 : 1)) y = 0;
    else x = 0;
    if (y > 16000) b |= INPUT_GAMEPAD_DPAD_UP;
    if (y < -16000) b |= INPUT_GAMEPAD_DPAD_DOWN;
    if (x > 16000) b |= INPUT_GAMEPAD_DPAD_RIGHT;
    if (x < -16000) b |= INPUT_GAMEPAD_DPAD_LEFT;
    *botoes = b;
    return 1;
}

/* vibra o controle n (0 ou 1) */
static void vibrar(int n, int forca)
{
    INPUT_VIBRATION v = { (uint16_t)forca, (uint16_t)forca };
    XamInputSetState(n, 0, &v);
}

static void parar_vibracao(void)
{
    vibrar(0, 0);
    vibrar(1, 0);
}

/* chamada uma vez quando uma partida acaba: atualiza as estatisticas e grava */
static void registrar_partida(void)
{
    if (u.coop) {
        sv.coop_jogadas++;
        if (u.g.vencedor == EU) sv.coop_vitorias_j1++; else sv.coop_vitorias_j2++;
    } else {
        sv.solo_jogadas++;
        sv.rodadas_ganhas += (uint32_t)(u.g.rodada - 1) + (u.g.vencedor == EU);
        sv.rodadas_perdidas += (u.g.vencedor != EU);
        if (u.g.vencedor == EU) {
            sv.solo_vitorias++;
            if (++sv.sequencia > sv.melhor_sequencia) sv.melhor_sequencia = sv.sequencia;
        } else {
            sv.solo_derrotas++;
            sv.sequencia = 0;
        }
    }
    save_gravar(&sv);
}

static void gravar_config(void)
{
    sv.velocidade = (uint8_t)u.velocidade; sv.vibracao = (uint8_t)u.vibracao;
    sv.musica = (uint8_t)u.musica; sv.efeitos = (uint8_t)u.efeitos;
    save_gravar(&sv);
}

/* resumo discreto no canto do menu */
static void desenhar_stats(void)
{
    char t[96];
    snprintf(t, sizeof t, "Solo: %u partidas, %u vitorias, %u derrotas (melhor sequencia %u)",
             (unsigned)sv.solo_jogadas, (unsigned)sv.solo_vitorias, (unsigned)sv.solo_derrotas,
             (unsigned)sv.melhor_sequencia);
    txt(24, 664, 1, 0xFFFFFFFF, t);
    snprintf(t, sizeof t, "Duelo: %u partidas (J1 %u x %u J2)", (unsigned)sv.coop_jogadas,
             (unsigned)sv.coop_vitorias_j1, (unsigned)sv.coop_vitorias_j2);
    txt(24, 688, 1, 0xFFFFFFFF, t);
}

static void comecar(int coop)
{
    game_reset(&u.g, u.quadro);       /* o momento do botao sorteia a partida */
    u.coop = u.g.duelo = coop;
    u.sel_acao = A_OUTRO;
    u.espiando = u.nos_itens = u.sel_item = 0;
    u.mira_t = MIRA_TROCA;
    u.anim = u.item_anim = u.cx_anim = u.cam_anim = -1;
    u.cx_vista = 0;                   /* a primeira caixa abre ao comecar */
    u.tela = TELA_JOGO;
}

static void passo(int *sel, uint16_t novo, int total)
{
    if (novo & INPUT_GAMEPAD_DPAD_UP) *sel = (*sel + total - 1) % total;
    if (novo & INPUT_GAMEPAD_DPAD_DOWN) *sel = (*sel + 1) % total;
}

/* aplica uma acao; se houve tiro, comeca a animacao */
static void agir(int acao)
{
    Game antes = u.g;
    if (!game_act(&u.g, acao)) return;
    if (u.g.ev != antes.ev) {
        u.antes = antes;
        u.anim = 0;
        u.sel_acao = A_OUTRO;         /* a proxima jogada comeca mirando no rival */
        u.nos_itens = 0;
    } else if (u.g.evi != antes.evi) {
        u.item_anim = 0;
    }
}

/* na vez de uma pessoa: cima/baixo escolhem a mira; esquerda vai para os quadrados
   dos itens; direita, na coluna da direita, volta para a arma */
static void jogar(uint16_t b)
{
    if (u.mira_t < MIRA_TROCA) u.mira_t++;
    if (!u.nos_itens) {
        int mira = u.sel_acao;
        if (b & INPUT_GAMEPAD_DPAD_UP) mira = A_OUTRO;
        if (b & INPUT_GAMEPAD_DPAD_DOWN) mira = A_SI;
        if (mira != u.sel_acao) {
            u.sel_acao = mira;
            u.mira_t = 0;
        }
        if (b & INPUT_GAMEPAD_DPAD_LEFT) {
            u.nos_itens = 1;
            u.sel_item = 1;            /* quadrado de cima, o mais perto da arma */
        } else if (b & INPUT_GAMEPAD_A) {
            agir(u.sel_acao);
        }
    } else {
        /* quadrados: 0 1 em cima, 2 3 embaixo */
        if (b & INPUT_GAMEPAD_DPAD_UP) u.sel_item &= 1;
        if (b & INPUT_GAMEPAD_DPAD_DOWN) u.sel_item |= 2;
        if (b & INPUT_GAMEPAD_DPAD_LEFT) u.sel_item &= 2;
        if (b & INPUT_GAMEPAD_DPAD_RIGHT) {
            if (u.sel_item & 1) u.nos_itens = 0;
            else u.sel_item |= 1;
        }
        if (b & INPUT_GAMEPAD_B) u.nos_itens = 0;
        if (u.nos_itens && (b & INPUT_GAMEPAD_A)) {
            int tipo = u.g.slot[u.g.vez][u.sel_item] - 1;
            if (tipo >= 0) {
                u.g.escolhido = u.sel_item;
                agir(A_ITEM + tipo);
            }
        }
    }
}

/* devolve 0 para sair do jogo */
static int atualizar(const uint16_t novo[2], const uint16_t segura[2], int tem2, int *espera)
{
    uint16_t qualquer = novo[0] | novo[1];

    if (u.tela == TELA_INTRO) {
        if (++u.intro_t >= INTRO_FIM || (qualquer & INPUT_GAMEPAD_A)) u.tela = TELA_MENU;
    } else if (u.tela == TELA_MENU) {
        passo(&u.sel_menu, novo[0], M_TOTAL);
        if (novo[0] & INPUT_GAMEPAD_A) {
            if (u.sel_menu == M_SAIR) return 0;
            if (u.sel_menu == M_CONFIG) u.tela = TELA_CONFIG;
            else comecar(u.sel_menu == M_COOP);
            *espera = 0;
        }
    } else if (u.tela == TELA_CONFIG) {
        passo(&u.sel_config, novo[0], C_TOTAL);
        int lado = !!(novo[0] & (INPUT_GAMEPAD_DPAD_RIGHT | INPUT_GAMEPAD_A)) -
                   !!(novo[0] & INPUT_GAMEPAD_DPAD_LEFT);
        if (u.sel_config == C_VELOCIDADE && lado) u.velocidade = (u.velocidade + lado + 3) % 3;
        if (u.sel_config == C_VIBRACAO && lado) u.vibracao = !u.vibracao;
        if (u.sel_config == C_MUSICA && lado) u.musica = (u.musica + lado + 4) % 4;
        if (u.sel_config == C_EFEITOS && lado) u.efeitos = (u.efeitos + lado + 4) % 4;
        if ((novo[0] & INPUT_GAMEPAD_B) || (u.sel_config == C_VOLTAR && (novo[0] & INPUT_GAMEPAD_A)))
            u.tela = TELA_MENU;
    } else if (qualquer & INPUT_GAMEPAD_BACK) {
        u.tela = TELA_MENU;
        u.anim = u.item_anim = u.cx_anim = u.cam_anim = -1;
        parar_vibracao();
    } else if (u.anim >= 0) {
        u.anim++;
        if (u.anim == ANIM_IMPACTO && u.g.ev_real && u.vibracao)
            vibrar(u.coop ? u.g.ev_alvo : 0, 50000);   /* treme quem levou o tiro */
        if (u.anim == ANIM_IMPACTO + 20) parar_vibracao();
        if (u.anim >= ANIM_FIM) {
            u.anim = -1;
            if (u.g.ev_real) u.cam_anim = 0;   /* tiro real: a camera vai ver a vida na mesa */
            *espera = 0;
        }
    } else if (u.cam_anim >= 0) {
        if (++u.cam_anim >= CAM_FIM) {
            u.cam_anim = -1;
            *espera = 0;
        }
    } else if (u.item_anim >= 0) {
        if (++u.item_anim >= ANIM_ITEM) {
            u.item_anim = -1;
            *espera = 0;
        }
    } else if (u.cx_anim >= 0) {
        /* primeiro a caixa de itens (A pula), depois a de balas (tempo fixo) */
        int itens = itens_fim(&u.g);
        ++u.cx_anim;
        if (u.cx_anim > 60 && u.cx_anim < itens && (qualquer & INPUT_GAMEPAD_A))
            u.cx_anim = itens;                                  /* A pula a caixa de itens */
        else if (u.cx_anim > itens + 10 && (qualquer & INPUT_GAMEPAD_A))
            u.cx_anim = itens + BALAS_FIM;                      /* A pula a caixa de balas */
        if (u.cx_anim >= itens + BALAS_FIM) {
            u.cx_anim = -1;
            *espera = 0;
        }
    } else if (u.cx_vista != u.g.cx) {
        u.cx_vista = u.g.cx;            /* caixa nova: abre antes de continuar */
        u.cx_anim = 0;
    } else if (u.g.fim) {
        if (qualquer & INPUT_GAMEPAD_A) comecar(u.coop);
        if (qualquer & INPUT_GAMEPAD_B) u.tela = TELA_MENU;
    } else if (!u.coop && u.g.vez == RIVAL) {
        static const int pausa[3] = { 180, 110, 55 };
        if (++*espera >= pausa[u.velocidade]) {
            agir(game_rival(&u.g));
            *espera = 0;
        }
    } else {
        int n = u.coop ? u.g.vez : 0;   /* cada jogador usa o proprio controle */
        u.falta_controle = n == 1 && !tem2;
        u.espiando = !!(segura[n] & INPUT_GAMEPAD_Y);
        uint16_t b = novo[n];
        jogar(b);
    }
    return 1;
}

int main(void)
{
    uint32_t largura = 0, altura = 0;
    if (!NT_SUCCESS(xsdk_gpu_open())) return 1;
    if (!NT_SUCCESS(xsdk_present_open(XSDK_DISPLAY_720P, 2, 1, &largura, &altura))) return 1;
    if (!NT_SUCCESS(xsdk_text_open()) || !gfx_open()) {
        xsdk_log_write("jogo: falha ao carregar os graficos");
        return 1;
    }

    save_carregar(&sv);
    u.velocidade = sv.velocidade; u.vibracao = sv.vibracao;
    u.musica = sv.musica; u.efeitos = sv.efeitos;
    som_abrir();
    static Ui anterior;
    anterior = u;

    uint16_t antes[2] = { 0xFFFF, 0xFFFF };
    int espera = 0;
    for (;; u.quadro++) {
        uint16_t agora[2], novo[2];
        int tem2 = 0;
        for (int i = 0; i < 2; i++) {
            int ligado = ler(i, &agora[i]);
            if (i == 1) tem2 = ligado;
            novo[i] = agora[i] & ~antes[i];
            antes[i] = agora[i];
        }
        if (!atualizar(novo, agora, tem2, &espera)) break;
        som_volume(u.musica, u.efeitos);
        sons_do_jogo(&anterior, &u);
        if (u.tela == TELA_JOGO && u.g.fim && !anterior.g.fim) registrar_partida();
        if (anterior.tela == TELA_CONFIG && u.tela != TELA_CONFIG) gravar_config();
        anterior = u;

        uint32_t endereco;
        if (!NT_SUCCESS(xsdk_present_begin(&endereco, 5000))) break;
        xsdk_gpu_set_target(largura, altura);
        gfx_frame(((int)largura - 1280) / 2, ((int)altura - 720) / 2);
        ui_draw(&u);
        if (u.tela == TELA_MENU) desenhar_stats();
        xsdk_gpu_resolve(endereco, largura, altura, 0xFF000000);
        xsdk_present_end();
    }
    parar_vibracao();
    som_fechar();
    /* a saida do titulo libera a GPU e a memoria */
    xsdk_present_close();
    xsdk_text_close();
    xsdk_gpu_close();
    return 0;
}
