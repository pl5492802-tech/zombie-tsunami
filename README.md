# Zumbi Tsunami 360 (demake nao oficial)

Fan game / demake de um runner de zumbis para Xbox 360 (RGH/JTAG, libxenon + SDL 1.2).
Codigo e arte originais (tudo desenhado por codigo). Sem assets do jogo da Mobigame.
Sem fins lucrativos. "Zombie Tsunami" e marca dos seus donos.

## Controles
- A: pular (aperte de novo no ar = pulo duplo)
- START: pausar / iniciar
- BACK: sair

## Como funciona o jogo
Sua horde corre sozinha. Coma humanos (+1 zumbi), pegue moedas,
pule carros e buracos (bater tira 1/3 da horde). Zerou a horde = fim de jogo.

## Arquivos
- main.c  - o jogo inteiro (1 arquivo)
- Makefile - build para libxenon + libSDLXenon (gera zumbitsunami.elf32)
- .github/workflows/gerar-xex.yml - compila no GitHub Actions (Docker free60/libxenon)

## Testar no PC (Linux, opcional)
    sudo apt install libsdl1.2-dev
    gcc -O2 main.c -o zumbi $(sdl-config --cflags --libs)
    ./zumbi        # ESPACO pula, ENTER pausa, ESC sai

## Se os botoes do controle estiverem trocados
No topo do main.c, ajuste BTN_A, BTN_BACK e BTN_START.
