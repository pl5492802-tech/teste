// Jogo de roleta para o Aurora (console RGH/JTAG), feito com o xsdk. Menu, controles e animacoes.
#include <stdint.h>
#include <stdio.h>

#include "gfx.h"
#include "save.h"
#ifdef JOGO_ONLINE
#include "rede.h"
#endif
#include "som.h"
#include "sons.h"
#include "ui.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/text.h"

static Save sv;                       /* estatisticas e configuracoes gravadas */

#ifdef JOGO_ONLINE
enum { LOBBY_MENU = 1, LOBBY_ESPERA, LOBBY_BUSCA, LOBBY_ENTRANDO, LOBBY_CODIGO };
enum { L_NET_CRIAR, L_NET_ENTRAR, L_CRIAR, L_PROCURAR, L_VOLTAR, L_TOTAL };
static int por_internet, digito_sel;
static int digito[6];
static uint32_t codigo_sala;
static int lobby;                     /* 0: fora do System Link; senao, qual tela dele */
static int lobby_sel, partida_sel, aviso_t;
static const char *aviso;
static int on_ativo, on_lado;         /* partida online em andamento; lado 0 = anfitriao = Jogador 1 */
#else
#define on_ativo 0
#endif

static Ui u = { .velocidade = 1, .vibracao = 1, .anim = -1, .item_anim = -1, .cx_anim = -1, .cam_anim = -1, .carta_anim = -1,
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
    if (u.coop) loja_premio(&sv, 0, 0, 1);
    else loja_premio(&sv, (u.g.rodada - 1) + (u.g.vencedor == EU), u.g.vencedor == EU, 0);
    loja_sincronizar(&u.loja, &sv);
    u.loja.pronta = 0;                /* a vitrine muda depois de cada partida */
    save_gravar(&sv);
}

static void gravar_config(void)
{
    sv.velocidade = (uint8_t)u.velocidade; sv.vibracao = (uint8_t)u.vibracao;
    sv.musica = (uint8_t)u.musica; sv.efeitos = (uint8_t)u.efeitos;
    save_gravar(&sv);
}

/* lembrete da loja no canto do menu */
static void desenhar_loja_dica(void)
{
    char t[96];
    snprintf(t, sizeof t, "X: Loja de cartas (%u fichas)   Y: Equipar cartas   BACK: Índice de cartas", (unsigned)sv.fichas);
    txt(24, 688, 1, 0xFFF8C848, t);
}

_Static_assert((int)NCARTAS == (int)NCARTAS_JOGO, "loja.c e game.h precisam ter as mesmas cartas");

/* o jogador p joga neste console (e gasta cartas do save daqui)? */
static int meu_jogador(int p)
{
#ifdef JOGO_ONLINE
    if (on_ativo) return p == on_lado;
#endif
    return u.coop ? 1 : p == EU;
}

/* poe as cartas equipadas nos quadrados; so entra a carta que o estoque cobre */
static void equipar_partida(void)
{
    int reservado[NCARTAS] = { 0 };
    for (int p = 0; p < 2; p++) {
        if (!meu_jogador(p)) continue;
        for (int s = 0; s < NSLOT_CARTA; s++) {
            int c = u.equip[s] - 1;
            if (c < 0 || c >= NCARTAS || (int)sv.cartas[c] - reservado[c] <= 0) continue;
            reservado[c]++;
            u.g.cslot[p][s] = c + 1;
        }
    }
}

/* a carta usada sai do estoque de quem a jogou */
static void gastar_carta(int p, int c)
{
    if (c < 0 || c >= NCARTAS || !meu_jogador(p) || sv.cartas[c] <= 0) return;
    sv.cartas[c]--;
    save_gravar(&sv);
}

/* fichas do Ultimo negocio */
static void recolher_ganhos(void)
{
    int mudou = 0;
    for (int p = 0; p < 2; p++) {
        if (!u.g.ganho[p] || !meu_jogador(p)) continue;
        sv.fichas += (uint32_t)u.g.ganho[p];
        if (sv.fichas > LOJA_MAX_FICHAS) sv.fichas = LOJA_MAX_FICHAS;
        u.g.ganho[p] = 0;
        mudou = 1;
    }
    if (mudou) save_gravar(&sv);
}

static void comecar_seed(int coop, unsigned int seed)
{
    game_reset(&u.g, seed);
    u.coop = u.g.duelo = coop;
#ifdef JOGO_ONLINE
    u.online = on_ativo; u.lado_online = on_lado;   /* online: cada console ve o seu proprio lado */
#else
    u.online = 0; u.lado_online = 0;
#endif
    u.dono_visto = u.dono_cel = -1;
    equipar_partida();
    u.sel_acao = A_OUTRO;
    u.espiando = u.nos_itens = u.sel_item = 0;
    u.nos_cartas = u.sel_carta = 0;
    u.mira_t = MIRA_TROCA;
    u.anim = u.item_anim = u.cx_anim = u.cam_anim = u.carta_anim = -1;
    u.cx_vista = 0;                   /* a primeira caixa abre ao comecar */
    u.tela = TELA_JOGO;
}

static void comecar(int coop)
{
    comecar_seed(coop, u.quadro);     /* o momento do botao sorteia a partida */
}

static void passo(int *sel, uint16_t novo, int total)
{
    if (novo & INPUT_GAMEPAD_DPAD_UP) *sel = (*sel + total - 1) % total;
    if (novo & INPUT_GAMEPAD_DPAD_DOWN) *sel = (*sel + 1) % total;
}

/* aplica uma acao; se houve tiro, comeca a animacao. local: foi esta pessoa quem jogou
   (online, a jogada vai para o outro console); senao veio da rede, com o quadrado do item em slot */
static void aplicar(int acao, int slot, int local)
{
    Game antes = u.g;
    if (!local) u.g.escolhido = slot >= 0 && slot < MAX_ITENS ? slot : -1;
    int escolhido = u.g.escolhido;    /* game_act zera */
    if (!game_act(&u.g, acao)) return;
    if (acao >= A_CARTA) gastar_carta(antes.vez, antes.cslot[antes.vez][acao - A_CARTA] - 1);
    recolher_ganhos();
#ifdef JOGO_ONLINE
    if (on_ativo && local) rede_enviar(MSG_ACAO, acao, acao >= A_ITEM ? escolhido : 255, 0);
#else
    (void)escolhido;
#endif
    if (u.g.ev != antes.ev) {
        u.antes = antes;
        u.anim = 0;
        u.sel_acao = A_OUTRO;         /* a proxima jogada comeca mirando no rival */
        u.nos_itens = u.nos_cartas = 0;
    } else if (u.g.evi != antes.evi) {
        u.item_anim = 0;
        if (u.g.evi_tipo == LUPA) u.dono_visto = antes.vez;       /* so quem usou pode espiar */
        else if (u.g.evi_tipo == CELULAR) u.dono_cel = antes.vez;
    } else if (u.g.evc != antes.evc) {
        u.carta_anim = 0;
        /* Visao Parcial (ou um Coringa que a copiou) funciona como a lupa */
        if (u.g.evc_carta == C_VISAO || (u.g.evc_carta == C_CORINGA && antes.ultima_carta[!antes.vez] == C_VISAO))
            u.dono_visto = antes.vez;
        u.nos_itens = u.nos_cartas = 0;
    }
}

static void agir(int acao)
{
    aplicar(acao, -1, 1);
}

/* na vez de uma pessoa: cima/baixo escolhem a mira; esquerda vai para os quadrados
   dos itens; direita, na coluna da direita, volta para a arma */
static void jogar(uint16_t b)
{
    if (u.mira_t < MIRA_TROCA) u.mira_t++;
    if (u.nos_cartas) {
        /* quadrados de carta: cima/baixo trocam; direita volta aos itens; B volta a arma */
        if (b & INPUT_GAMEPAD_DPAD_UP) u.sel_carta = 0;
        if (b & INPUT_GAMEPAD_DPAD_DOWN) u.sel_carta = 1;
        if (b & INPUT_GAMEPAD_DPAD_RIGHT) {
            u.nos_cartas = 0;
            u.nos_itens = 1;
            u.sel_item = u.sel_carta ? 2 : 0;
        }
        if (b & INPUT_GAMEPAD_B) u.nos_cartas = 0;
        if (u.nos_cartas && (b & INPUT_GAMEPAD_A) && game_pode(&u.g, A_CARTA + u.sel_carta))
            agir(A_CARTA + u.sel_carta);
    } else if (!u.nos_itens) {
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
        if (b & INPUT_GAMEPAD_DPAD_LEFT) {
            if (u.sel_item & 1) u.sel_item &= 2;
            else { u.nos_itens = 0; u.nos_cartas = 1; u.sel_carta = u.sel_item >> 1; }   /* coluna da esquerda: vai para as cartas */
        }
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

#ifdef JOGO_ONLINE
static void sair_online(void)
{
    rede_cancelar();
    on_ativo = 0;
    lobby = 0;
    u.tela = TELA_MENU;
    u.anim = u.item_anim = u.cx_anim = u.cam_anim = u.carta_anim = -1;
    parar_vibracao();
}

static void avisar(const char *t)
{
    aviso = t;
    aviso_t = 480;
}

/* mando as cartas que levei; acao 200 + quadrado, e slot = carta + 1 */
static void enviar_cartas(void)
{
    for (int s = 0; s < NSLOT_CARTA; s++) rede_enviar(MSG_ACAO, 200 + s, u.g.cslot[on_lado][s], 0);
}

static void iniciar_online(int lado)
{
    on_lado = lado;
    on_ativo = 1;
    lobby = 0;
    comecar_seed(1, rede_seed());     /* o duelo, com a semente que os dois consoles combinaram */
    enviar_cartas();
}

/* a cada quadro: roda a rede e trata queda de conexao */
static void online_poll(void)
{
    if (aviso_t > 0) aviso_t--;
    if (!lobby && !on_ativo) return;
    rede_atualizar();
    if (rede_estado() != R_ERRO) return;
    int e = rede_erro();
    avisar(e == ERRO_SERVIDOR ? rede_falha() :
           e == ERRO_SEM_SALA ? "Sala não encontrada ou já cheia." :
           e == ERRO_SAIU ? "O outro jogador saiu da partida." :
           e == ERRO_CHEIA ? "Essa partida já está cheia." :
           e == ERRO_SOCKET ? "Erro na rede." : "Conexão perdida.");
    int estava = on_ativo;
    rede_cancelar();
    if (estava) sair_online();
    else lobby = LOBBY_MENU;
}

static void atualizar_lobby(uint16_t novo)
{
    if (lobby == LOBBY_MENU) {
        passo(&lobby_sel, novo, L_TOTAL);
        if (novo & INPUT_GAMEPAD_B) {
            lobby = 0;
        } else if (novo & INPUT_GAMEPAD_A) {
            por_internet = lobby_sel == L_NET_CRIAR || lobby_sel == L_NET_ENTRAR;
            aviso_t = 0;
            if (lobby_sel == L_VOLTAR) lobby = 0;
            else if (lobby_sel == L_NET_CRIAR) {
                codigo_sala = rede_codigo_novo();
                if (rede_sala_criar(codigo_sala)) lobby = LOBBY_ESPERA;
                else avisar(rede_falha());
            } else if (lobby_sel == L_NET_ENTRAR) {
                digito_sel = 0;
                lobby = LOBBY_CODIGO;
            } else if (!rede_iniciar(REDE_PORTA)) avisar(rede_falha());
            else if (lobby_sel == L_CRIAR) {
                rede_hospedar(u.quadro);
                lobby = LOBBY_ESPERA;
            } else {
                rede_buscar();
                partida_sel = 0;
                lobby = LOBBY_BUSCA;
            }
        }
    } else if (lobby == LOBBY_CODIGO) {
        if (novo & INPUT_GAMEPAD_DPAD_LEFT) digito_sel = (digito_sel + 5) % 6;
        if (novo & INPUT_GAMEPAD_DPAD_RIGHT) digito_sel = (digito_sel + 1) % 6;
        if (novo & INPUT_GAMEPAD_DPAD_UP) digito[digito_sel] = (digito[digito_sel] + 1) % 10;
        if (novo & INPUT_GAMEPAD_DPAD_DOWN) digito[digito_sel] = (digito[digito_sel] + 9) % 10;
        if (novo & INPUT_GAMEPAD_B) {
            lobby = LOBBY_MENU;
        } else if (novo & INPUT_GAMEPAD_A) {
            uint32_t c = 0;
            for (int i = 0; i < 6; i++) c = c * 10 + (uint32_t)digito[i];
            if (c < 100000) avisar("O código não começa com zero.");
            else if (!rede_sala_entrar(c)) avisar(rede_falha());
            else { aviso_t = 0; lobby = LOBBY_ENTRANDO; }
        }
    } else if (lobby == LOBBY_ESPERA) {
        if (novo & INPUT_GAMEPAD_B) { rede_cancelar(); lobby = LOBBY_MENU; }
        else if (rede_estado() == R_JOGANDO) iniciar_online(0);
    } else if (lobby == LOBBY_BUSCA) {
        RedePartida v[8];
        int n = rede_partidas(v, 8);
        if (partida_sel >= n) partida_sel = n ? n - 1 : 0;
        passo(&partida_sel, novo, n ? n : 1);
        if (novo & INPUT_GAMEPAD_B) { rede_cancelar(); lobby = LOBBY_MENU; }
        else if ((novo & INPUT_GAMEPAD_A) && n) { rede_entrar(partida_sel); lobby = LOBBY_ENTRANDO; }
    } else if (lobby == LOBBY_ENTRANDO) {
        if (novo & INPUT_GAMEPAD_B) { rede_cancelar(); lobby = LOBBY_MENU; }
        else if (rede_estado() == R_JOGANDO) iniciar_online(1);
    }
}

static void receber_msg(const RedeMsg *m)
{
    if (m->tipo != MSG_ACAO) return;
    if (m->acao >= 200) {                    /* as cartas que o outro levou */
        int s = m->acao - 200;
        if (s < NSLOT_CARTA && m->slot <= NCARTAS) u.g.cslot[1 - on_lado][s] = m->slot;
    } else {
        aplicar(m->acao, m->slot, 0);
    }
}

/* partida online: na minha vez jogo com o controle 1; na do outro, espero a jogada chegar */
static void online_turno(uint16_t novo, uint16_t segura)
{
    u.falta_controle = 0;
    RedeMsg m;
    if (u.g.vez == on_lado) {
        while (rede_receber(&m)) receber_msg(&m);    /* na minha vez so chegam as cartas do outro */
        u.espiando = !!(segura & INPUT_GAMEPAD_Y);
        jogar(novo);
        return;
    }
    u.espiando = 0;
    if (rede_receber(&m)) receber_msg(&m);
}

/* fim da partida: o anfitriao (A) comeca a revanche; B sai */
static void online_fim(uint16_t novo)
{
    RedeMsg m;
    if (novo & INPUT_GAMEPAD_B) {
        sair_online();
    } else if (on_lado == 0) {
        if (novo & INPUT_GAMEPAD_A) {
            unsigned int seed = u.quadro * 2654435761u + rede_seed();
            if (rede_enviar(MSG_NOVA, 0, 255, seed)) { comecar_seed(1, seed); enviar_cartas(); }
        }
    } else if (rede_receber(&m) && m.tipo == MSG_NOVA) {
        comecar_seed(1, m.seed);
        enviar_cartas();
    }
}

static void desenhar_lobby(void)
{
    char t[96];
    const uint32_t branco = 0xFFFFFFFF, ouro = 0xFFFFD040, cinza = 0xFFB0B0B0;
    txt(400, 110, 3, branco, "JOGO ONLINE");
    if (lobby == LOBBY_MENU) {
        static const char *const item[L_TOTAL] = {
            "Internet: criar sala", "Internet: entrar com código",
            "Rede local: criar partida", "Rede local: procurar", "Voltar" };
        for (int i = 0; i < L_TOTAL; i++)
            txt(400, 200 + i * 56, 2, i == lobby_sel ? ouro : branco, item[i]);
        txt(400, 500, 1, cinza, "Um jogador cria, o outro entra.");
    } else if (lobby == LOBBY_CODIGO) {
        txt(400, 200, 2, branco, "Digite o código da sala");
        for (int i = 0; i < 6; i++) {
            snprintf(t, sizeof t, "%d", digito[i]);
            txt(400 + i * 56, 300, 3, i == digito_sel ? ouro : branco, t);
        }
        txt(400, 460, 1, cinza, "Esquerda/direita: posição    Cima/baixo: número");
        txt(400, 490, 1, cinza, "A: entrar    B: voltar");
    } else if (lobby == LOBBY_ESPERA) {
        if (!por_internet) {
            txt(400, 240, 2, branco, "Aguardando outro jogador...");
            txt(400, 300, 1, cinza, "O outro console deve escolher \"Rede local: procurar\".");
        } else if (!rede_servidor_ok()) {
            txt(400, 240, 2, branco, "Conectando ao servidor...");
        } else {
            snprintf(t, sizeof t, "Código da sala: %06u", (unsigned)codigo_sala);
            txt(400, 240, 3, ouro, t);
            txt(400, 330, 1, cinza, "Passe o código para o amigo. Aguardando...");
        }
        txt(400, 460, 1, cinza, "B: cancelar");
    } else if (lobby == LOBBY_BUSCA) {
        RedePartida v[8];
        int n = rede_partidas(v, 8);
        if (!n) txt(400, 240, 2, branco, "Procurando partidas na rede...");
        for (int i = 0; i < n; i++) {
            char ip[24];
            rede_ip_texto(v[i].ip, ip, sizeof ip);
            snprintf(t, sizeof t, "%s  (%s)", v[i].nome, ip);
            txt(400, 240 + i * 48, 2, i == partida_sel ? ouro : branco, t);
        }
        txt(400, 560 - 60, 1, cinza, "Cima/baixo: escolher    A: entrar    B: voltar");
    } else {
        txt(400, 240, 2, branco, por_internet && !rede_servidor_ok() ?
            "Conectando ao servidor..." : "Entrando na partida...");
        txt(400, 460, 1, cinza, "B: cancelar");
    }
    if (aviso_t > 0) txt(400, 560, 2, 0xFFFF6060, aviso);
}

/* por cima do menu e do jogo */
static void desenhar_online(void)
{
    if (on_ativo && u.tela == TELA_JOGO) {
        char t[64];
        snprintf(t, sizeof t, "Online - você é o Jogador %d", on_lado + 1);
        txt(24, 696, 1, 0xFFFFFFFF, t);
        if (!u.g.fim && u.g.vez != on_lado && u.anim < 0 && u.cx_anim < 0 && u.item_anim < 0 && u.carta_anim < 0)
            txt(24, 672, 1, 0xFFFFD040, "Aguardando a jogada do outro jogador...");
    }
    if (aviso_t > 0) txt(24, 616, 2, 0xFFFF6060, aviso);
}
#endif

/* devolve 0 para sair do jogo */
static int atualizar(const uint16_t novo[2], const uint16_t segura[2], int tem2, int *espera)
{
    uint16_t qualquer = novo[0] | novo[1];

#ifdef JOGO_ONLINE
    if (lobby) {
        atualizar_lobby(novo[0]);
        return 1;
    }
#endif
    if (u.tela == TELA_INTRO) {
        if (++u.intro_t >= INTRO_FIM || (qualquer & INPUT_GAMEPAD_A)) u.tela = TELA_MENU;
    } else if (u.tela == TELA_MENU) {
        passo(&u.sel_menu, novo[0], M_TOTAL);
        if (novo[0] & INPUT_GAMEPAD_X) {
            if (!u.loja.pronta) loja_renovar(&u.loja, u.quadro);
            loja_sincronizar(&u.loja, &sv);
            u.loja.aviso_t = 0;
            u.tela = TELA_LOJA;
            return 1;
        }
        if (novo[0] & INPUT_GAMEPAD_Y) {
            loja_sincronizar(&u.loja, &sv);
            u.tela = TELA_CARTAS;
            return 1;
        }
        if (novo[0] & INPUT_GAMEPAD_BACK) {
            loja_sincronizar(&u.loja, &sv);
            u.tela = TELA_INDICE;
            return 1;
        }
        if (novo[0] & INPUT_GAMEPAD_A) {
            if (u.sel_menu == M_SAIR) return 0;
            if (u.sel_menu == M_ONLINE) {
#ifdef JOGO_ONLINE
                lobby = LOBBY_MENU;
                lobby_sel = 0;
#endif
            } else if (u.sel_menu == M_ESTAT) u.tela = TELA_ESTAT;
            else if (u.sel_menu == M_CONFIG) u.tela = TELA_CONFIG;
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
    } else if (u.tela == TELA_ESTAT) {
        if (novo[0] & INPUT_GAMEPAD_B) u.tela = TELA_MENU;
    } else if (u.tela == TELA_CARTAS) {
        if (novo[0] & INPUT_GAMEPAD_DPAD_UP) u.equip_sel = (u.equip_sel + NCARTAS - 1) % NCARTAS;
        if (novo[0] & INPUT_GAMEPAD_DPAD_DOWN) u.equip_sel = (u.equip_sel + 1) % NCARTAS;
        if (novo[0] & (INPUT_GAMEPAD_DPAD_LEFT | INPUT_GAMEPAD_DPAD_RIGHT)) u.equip_slot ^= 1;
        if ((novo[0] & INPUT_GAMEPAD_A) && u.loja.cartas[u.equip_sel] > 0) u.equip[u.equip_slot] = u.equip_sel + 1;
        if (novo[0] & INPUT_GAMEPAD_Y) u.equip[u.equip_slot] = 0;
        if (novo[0] & INPUT_GAMEPAD_B) u.tela = TELA_MENU;
    } else if (u.tela == TELA_INDICE) {
        if (novo[0] & INPUT_GAMEPAD_DPAD_UP) u.ind_sel = (u.ind_sel + NCARTAS - 1) % NCARTAS;
        if (novo[0] & INPUT_GAMEPAD_DPAD_DOWN) u.ind_sel = (u.ind_sel + 1) % NCARTAS;
        if (novo[0] & (INPUT_GAMEPAD_B | INPUT_GAMEPAD_BACK)) u.tela = TELA_MENU;
    } else if (u.tela == TELA_LOJA) {
        if (u.loja.aviso_t > 0) u.loja.aviso_t--;
        if (novo[0] & INPUT_GAMEPAD_DPAD_LEFT) u.loja.sel = (u.loja.sel + LOJA_SLOTS - 1) % LOJA_SLOTS;
        if (novo[0] & INPUT_GAMEPAD_DPAD_RIGHT) u.loja.sel = (u.loja.sel + 1) % LOJA_SLOTS;
        int mudou = 0;
        if (novo[0] & INPUT_GAMEPAD_A) mudou = loja_comprar(&u.loja, &sv);
        if (novo[0] & INPUT_GAMEPAD_X) mudou |= loja_renovar_pago(&u.loja, &sv, u.quadro);
        if (mudou) save_gravar(&sv);
        if (novo[0] & INPUT_GAMEPAD_B) u.tela = TELA_MENU;
    } else if (qualquer & INPUT_GAMEPAD_BACK) {
#ifdef JOGO_ONLINE
        if (on_ativo) sair_online();
#endif
        u.tela = TELA_MENU;
        u.anim = u.item_anim = u.cx_anim = u.cam_anim = u.carta_anim = -1;
        parar_vibracao();
    } else if (u.anim >= 0) {
        u.anim++;
        if (u.anim == ANIM_IMPACTO && u.g.ev_real && u.vibracao) {
            if (!on_ativo) vibrar(u.coop ? u.g.ev_alvo : 0, 50000);   /* treme quem levou o tiro */
#ifdef JOGO_ONLINE
            else if (u.g.ev_alvo == on_lado) vibrar(0, 50000);        /* online: so o meu controle */
#endif
        }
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
    } else if (u.carta_anim >= 0) {
        if (++u.carta_anim >= ANIM_CARTA) {
            u.carta_anim = -1;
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
#ifdef JOGO_ONLINE
        if (on_ativo) { online_fim(novo[0]); return 1; }
#endif
        if (qualquer & INPUT_GAMEPAD_A) comecar(u.coop);
        if (qualquer & INPUT_GAMEPAD_B) u.tela = TELA_MENU;
#ifdef JOGO_ONLINE
    } else if (on_ativo) {
        online_turno(novo[0], segura[0]);
#endif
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
    u.estat = &sv;
    {
        int tinha = sv.loja_ok;
        loja_sincronizar(&u.loja, &sv);
        if (!tinha) save_gravar(&sv);   /* grava as fichas iniciais */
    }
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
#ifdef JOGO_ONLINE
        online_poll();
#endif
        if (!atualizar(novo, agora, tem2, &espera)) break;
        som_volume(u.musica, u.efeitos);
        sons_do_jogo(&anterior, &u);
        if (u.tela == TELA_JOGO && u.g.fim && !anterior.g.fim && !on_ativo) registrar_partida();
        if (anterior.tela == TELA_CONFIG && u.tela != TELA_CONFIG) gravar_config();
        anterior = u;

        uint32_t endereco;
        if (!NT_SUCCESS(xsdk_present_begin(&endereco, 5000))) break;
        xsdk_gpu_set_target(largura, altura);
        gfx_frame(((int)largura - 1280) / 2, ((int)altura - 720) / 2);
#ifdef JOGO_ONLINE
        if (lobby) {
            desenhar_lobby();             /* a tela do System Link e so texto, sobre o fundo preto */
        } else
#endif
        {
            ui_draw(&u);
            if (u.tela == TELA_MENU) desenhar_loja_dica();
#ifdef JOGO_ONLINE
            desenhar_online();
#endif
        }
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
