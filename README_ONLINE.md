# Buckshot Roulette — base de multiplayer online (Xbox 360)

Este pacote adiciona uma **camada inicial de salas e relay TCP** ao código recebido. Ele preserva os arquivos originais e acrescenta `online.c`, `online.h` e `relay_server.py`.

## Estado real desta entrega

- [x] Servidor relay com criação de sala de 6 caracteres e entrada por código.
- [x] Cliente C com conexão TCP, envio de ação e envio de snapshot binário.
- [x] Mensagens de presença (`PEER_JOINED` / `PEER_LEFT`).
- [ ] A interface do menu ainda não tem as opções Online/Criar sala/Entrar.
- [ ] `main.c` ainda não envia/recebe ações durante a partida.
- [ ] O snapshot de `Game` ainda precisa de validação e aplicação no cliente convidado.
- [ ] Não foi compilado para XEX: o ZIP original não contém `gfx.h`, `xsdk/` nem os arquivos de build.

Portanto, **isto ainda não é um multiplayer pronto para jogar**. É a base de rede para integrar no jogo, não um XEX pronto.

## Servidor

Requer Python 3.10 ou superior. Em uma máquina/servidor acessível pela internet:

```bash
python3 relay_server.py
```

O servidor escuta TCP na porta `27840`. Libere essa porta no firewall e, se estiver atrás de roteador, configure encaminhamento TCP. Para uso público, hospede em um VPS com firewall e monitore o serviço. Não exponha um computador pessoal sem entender as implicações.

## API C

Inclua `online.h` onde necessário e compile `online.c` junto do projeto:

```c
Online net;
if (online_init(&net)) {
    /* Criar sala: online_host(&net, "SEU_HOST", 27840) */
    /* Entrar: online_join(&net, "SEU_HOST", 27840, "ABC123") */
    /* Enviar ação validada pelo host: online_send_action(&net, A_OUTRO) */
    /* Consultar mensagens: online_poll(&net, linha, sizeof linha) */
    online_close(&net);
}
```

`online_send_state` envia um snapshot binário em hexadecimal (limite 1500 bytes). Só use entre builds compatíveis e depois de definir uma serialização estável; não envie diretamente estruturas C com ponteiros ou dados não inicializados.

## Próxima integração necessária

1. Adicionar `Online` ao estado de `Ui`.
2. Acrescentar entradas no menu: Online, Criar sala, Entrar por código.
3. No host, receber `ACT n`, validar com `game_pode()` e aplicar com `game_act()`; depois transmitir o estado atualizado.
4. No convidado, aceitar apenas estado enviado pelo host e bloquear ações locais até ser sua vez.
5. Tratar `PEER_LEFT`, timeout, reconexão e mensagens inválidas.
6. Criar serialização explícita campo a campo para `Game`; não depender de `sizeof(Game)` entre versões diferentes.

## Observações importantes

- O relay encaminha mensagens; ele não autentica jogadores nem valida as regras. A autoridade da partida deve ficar no console host.
- TCP funciona através de NAT com um servidor relay público, mas ambos os consoles precisam conseguir acessar o endereço do servidor.
- A porta e o endereço do servidor devem ser configuráveis no jogo antes de publicar o XEX.
- O SDK/headers de rede disponíveis no seu fork de XSDK precisam ser confirmados. O código usa a API de sockets compatível com Winsock e `WSAStartup`; pode exigir ajustes conforme a versão do XSDK usada no GitHub Actions.
