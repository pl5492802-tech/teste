// Jogo de roleta para o Aurora (console RGH/JTAG), feito com o xsdk. Menu, controles e animacoes.
#include <stdint.h>

#include "gfx.h"
#include "ui.h"
#include "online.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/text.h"

static Ui u = { .velocidade = 1, .vibracao = 1, .anim = -1, .item_anim = -1, .cx_anim = -1, .cam_anim = -1 };
/* Porta TCP do host. Quem cria a sala precisa liberar essa porta no roteador
   apontando para o IP do Xbox (redirecionamento de porta). */
#define ONLINE_PORT 27840
static Online net;
static int online_active = 0, online_waiting = 0, online_hosting = 0;
static const char online_chars[] = ONLINE_CHARS;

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
    if (online_active && !online_hosting) {
        int wire = acao * 4 + (u.g.escolhido >= 0 ? u.g.escolhido : 0);
        if (online_send_action(&net, wire)) online_waiting = 1;
        return;
    }
    if (!game_act(&u.g, acao)) return;
    if (online_active && online_hosting) online_send_state(&net, &u.g, sizeof u.g);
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

/* monta "a.b.c.d" a partir dos 12 digitos; 0 se algum grupo passar de 255 */
static int ip_montar(const char *d, char *out)
{
    int g[4], i;
    for (i = 0; i < 4; i++) {
        g[i] = (d[i*3] - '0') * 100 + (d[i*3+1] - '0') * 10 + (d[i*3+2] - '0');
        if (g[i] > 255) return 0;
    }
    sprintf(out, "%d.%d.%d.%d", g[0], g[1], g[2], g[3]);
    return 1;
}

static int indice_char(char c)
{
    const char *p = strchr(online_chars, c);
    return p ? (int)(p - online_chars) : 0;
}

static void online_desligar(void)
{
    online_close(&net);
    online_active = online_waiting = online_hosting = 0;
}

static void online_erro(void)
{
    online_desligar();
    u.online_status = -1;
    u.tela = TELA_ONLINE_WAIT;
}

static void online_iniciar_jogo(int host)
{
    online_hosting = host;
    online_active = 1;
    online_waiting = 0;
    comecar(1);
    u.online_role = host ? 0 : 1;
    if (host) online_send_state(&net, &u.g, sizeof u.g);
}

static void online_rede(void)
{
    char line[ONLINE_LINE_MAX];
    int r = online_poll(&net, line, sizeof line);
    if (r < 0) { online_erro(); return; }
    if (!r) return;
    if (online_hosting && online_active && strncmp(line,"ACT ",4)==0) {
        int wire = atoi(line+4), action = wire / 4, slot = wire % 4;
        if (u.g.vez == RIVAL && action >= 0 && action < NACOES && game_pode(&u.g, action)) {
            u.g.escolhido = slot;
            agir(action);
        }
        return;
    }
    if (!online_hosting && strncmp(line,"STATE ",6)==0) {
        unsigned n=0; char *p=line+6, *end=0; unsigned i; Game novo; unsigned char *dst=(unsigned char*)&novo;
        n=(unsigned)strtoul(p,&end,10);
        if (!end || *end!=' ' || n!=sizeof(Game)) return;
        p=end+1;
        for(i=0;i<n;i++) {
            int a,b;
            if (!p[0] || !p[1]) return;
            a=(p[0]>='0'&&p[0]<='9')?p[0]-'0':(p[0]>='A'&&p[0]<='F')?p[0]-'A'+10:-1;
            b=(p[1]>='0'&&p[1]<='9')?p[1]-'0':(p[1]>='A'&&p[1]<='F')?p[1]-'A'+10:-1;
            if(a<0||b<0)return;
            dst[i]=(unsigned char)((a<<4)|b); p+=2;
        }
        {
            Game antes=u.g;
            u.g=novo;
            online_waiting=0;
            if(u.g.ev!=antes.ev){u.antes=antes;u.anim=0;u.sel_acao=A_OUTRO;u.nos_itens=0;}
            else if(u.g.evi!=antes.evi)u.item_anim=0;
        }
    }
}

/* devolve 0 para sair do jogo */
static int atualizar(const uint16_t novo[2], const uint16_t segura[2], int tem2, int *espera)
{
    uint16_t qualquer = novo[0] | novo[1];
    if (net.connected && (online_active || u.tela == TELA_ONLINE_WAIT)) online_rede();
    if (online_hosting && !online_active && u.tela == TELA_ONLINE_WAIT && net.listen_fd >= 0) {
        int r = online_host_poll(&net);        /* espera alguem entrar com a senha */
        if (r < 0) online_erro();
        else if (r > 0) online_iniciar_jogo(1);
    }

    if (u.tela == TELA_MENU) {
        passo(&u.sel_menu, novo[0], M_TOTAL);
        if (novo[0] & INPUT_GAMEPAD_A) {
            if (u.sel_menu == M_SAIR) return 0;
            if (u.sel_menu == M_CONFIG) u.tela = TELA_CONFIG;
            else if (u.sel_menu == M_ONLINE) { u.tela = TELA_ONLINE; u.online_sel=0; u.online_status=0; }
            else comecar(u.sel_menu == M_COOP);
            *espera = 0;
        }
    } else if (u.tela == TELA_ONLINE) {
        passo(&u.online_sel, novo[0], 3);
        if (novo[0] & INPUT_GAMEPAD_B) u.tela = TELA_MENU;
        else if (novo[0] & INPUT_GAMEPAD_A) {
            if (u.online_sel == 2) u.tela = TELA_MENU;
            else if (u.online_sel == 1) {          /* entrar: primeiro o IP de quem criou a sala */
                u.online_modo = 1;
                if (!u.online_ip[0]) strcpy(u.online_ip, "192168000001");
                u.online_pos = 0;
                u.tela = TELA_ONLINE_IP;
            } else {                               /* criar: o host escolhe a senha */
                u.online_modo = 0;
                memset(u.online_code, 'A', 6); u.online_code[6] = 0;
                u.online_pos = 0; u.online_char = 0;
                u.tela = TELA_ONLINE_CODE;
            }
        }
    } else if (u.tela == TELA_ONLINE_IP) {
        char *d = &u.online_ip[u.online_pos];
        if (novo[0] & INPUT_GAMEPAD_B) u.tela = TELA_ONLINE;
        if (novo[0] & INPUT_GAMEPAD_DPAD_UP) *d = '0' + (*d - '0' + 1) % 10;
        if (novo[0] & INPUT_GAMEPAD_DPAD_DOWN) *d = '0' + (*d - '0' + 9) % 10;
        if (novo[0] & INPUT_GAMEPAD_DPAD_LEFT) u.online_pos = (u.online_pos + 11) % 12;
        if (novo[0] & INPUT_GAMEPAD_DPAD_RIGHT) u.online_pos = (u.online_pos + 1) % 12;
        if (novo[0] & INPUT_GAMEPAD_A) {
            char ip[16];
            if (u.online_pos < 11) u.online_pos++;
            else if (ip_montar(u.online_ip, ip)) {   /* ultimo digito: segue para a senha */
                memset(u.online_code, 'A', 6); u.online_code[6] = 0;
                u.online_pos = 0; u.online_char = 0;
                u.tela = TELA_ONLINE_CODE;
            }
        }
    } else if (u.tela == TELA_ONLINE_CODE) {
        int ch = (int)strlen(online_chars);
        if (novo[0] & INPUT_GAMEPAD_B) u.tela = u.online_modo ? TELA_ONLINE_IP : TELA_ONLINE;
        if (novo[0] & INPUT_GAMEPAD_DPAD_UP) u.online_char = (u.online_char + ch - 1) % ch;
        if (novo[0] & INPUT_GAMEPAD_DPAD_DOWN) u.online_char = (u.online_char + 1) % ch;
        if (novo[0] & INPUT_GAMEPAD_DPAD_LEFT) { u.online_pos = (u.online_pos + 5) % 6; u.online_char = indice_char(u.online_code[u.online_pos]); }
        if (novo[0] & INPUT_GAMEPAD_DPAD_RIGHT) { u.online_pos = (u.online_pos + 1) % 6; u.online_char = indice_char(u.online_code[u.online_pos]); }
        if (novo[0] & INPUT_GAMEPAD_A) {
            if (u.online_pos < 6) {
                u.online_code[u.online_pos] = online_chars[u.online_char];
                u.online_pos++;
                if (u.online_pos < 6) u.online_char = indice_char(u.online_code[u.online_pos]);
            } else if (u.online_modo == 0) {         /* host: abre a porta e espera */
                if (online_init(&net) && online_listen(&net, ONLINE_PORT, u.online_code)) {
                    online_hosting = 1; u.online_status = 1;
                } else u.online_status = -1;
                u.tela = TELA_ONLINE_WAIT;
            } else {                                 /* convidado: conecta no IP com a senha */
                char ip[16];
                if (ip_montar(u.online_ip, ip) && online_init(&net) &&
                    online_join(&net, ip, ONLINE_PORT, u.online_code)) {
                    u.online_status = 1; online_iniciar_jogo(0);
                } else { u.online_status = -1; u.tela = TELA_ONLINE_WAIT; }
            }
        }
    } else if (u.tela == TELA_ONLINE_WAIT) {
        if (u.online_status < 0) { if (novo[0] & INPUT_GAMEPAD_A || novo[0] & INPUT_GAMEPAD_B) u.tela=TELA_ONLINE; }
        else { if (novo[0] & INPUT_GAMEPAD_B) { online_desligar(); u.tela=TELA_ONLINE; } }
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
        /* primeiro a caixa de itens (A pula), depois a de balas (tempo fixo) */
        int itens = itens_fim(&u.g);
        ++u.cx_anim;
        if (u.cx_anim > 60 && u.cx_anim < itens && (qualquer & INPUT_GAMEPAD_A))
            u.cx_anim = itens;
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
        int n = u.coop ? u.g.vez : 0;
        if (online_active) {
            if (online_waiting || (online_hosting && u.g.vez == RIVAL) || (!online_hosting && u.g.vez == EU)) return 1;
            n = 0;
        } else {
            u.falta_controle = n == 1 && !tem2;
        }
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
    online_desligar();
    /* a saida do titulo libera a GPU e a memoria */
    xsdk_present_close();
    xsdk_text_close();
    xsdk_gpu_close();
    return 0;
}
