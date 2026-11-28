// Jogo de roleta para o Aurora (console RGH/JTAG), feito com o xsdk. Menu, controles e animacoes.
#include <stdint.h>

#include "gfx.h"
#include "ui.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/text.h"

static Ui u = { .velocidade = 1, .vibracao = 1, .anim = -1, .item_anim = -1, .cx_anim = -1, .cam_anim = -1 };

static int ler(int n, uint16_t *botoes)
{
    INPUT_STATE c = { 0 };
    *botoes = 0;
    if (XamInputGetState(n, 0, &c) != ERROR_SUCCESS) return 0;
    uint16_t b = c.gamepad.buttons;
    if (c.gamepad.thumb_ly > 16000) b |= INPUT_GAMEPAD_DPAD_UP;
    if (c.gamepad.thumb_ly < -16000) b |= INPUT_GAMEPAD_DPAD_DOWN;
    if (c.gamepad.thumb_lx > 16000) b |= INPUT_GAMEPAD_DPAD_RIGHT;
    if (c.gamepad.thumb_lx < -16000) b |= INPUT_GAMEPAD_DPAD_LEFT;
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

static void comecar(int coop)
{
    game_reset(&u.g, u.quadro);       /* o momento do botao sorteia a partida */
    u.coop = u.g.duelo = coop;
    u.sel_acao = u.espiando = 0;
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
    } else if (u.g.evi != antes.evi) {
        u.item_anim = 0;
    }
}

/* devolve 0 para sair do jogo */
static int atualizar(const uint16_t novo[2], const uint16_t segura[2], int tem2, int *espera)
{
    uint16_t qualquer = novo[0] | novo[1];

    if (u.tela == TELA_MENU) {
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
        if (++u.cx_anim >= CX_FIM || (u.cx_anim > 60 && (qualquer & INPUT_GAMEPAD_A))) {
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
        passo(&u.sel_acao, b, NACOES);
        if (b & INPUT_GAMEPAD_A) agir(u.sel_acao);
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

        uint32_t endereco;
        if (!NT_SUCCESS(xsdk_present_begin(&endereco, 5000))) break;
        xsdk_gpu_set_target(largura, altura);
        gfx_frame(((int)largura - 1280) / 2, ((int)altura - 720) / 2);
        ui_draw(&u);
        xsdk_gpu_resolve(endereco, largura, altura, 0xFF000000);
        xsdk_present_end();
    }
    parar_vibracao();
    /* a saida do titulo libera a GPU e a memoria */
    xsdk_present_close();
    xsdk_text_close();
    xsdk_gpu_close();
    return 0;
}
