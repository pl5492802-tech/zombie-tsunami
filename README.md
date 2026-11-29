# Zumbi Tsunami 360 (demake nao oficial) - versao XEX para Aurora

Fan game / demake de um runner de zumbis. Codigo e arte originais (tudo desenhado por codigo).
Sem assets do jogo da Mobigame. Sem fins lucrativos. "Zombie Tsunami" e marca dos seus donos.
Feito com o xsdk (https://github.com/xenosworks/xsdk): gera `default.xex` para o Aurora (RGH/JTAG).

## Controles
- A: pular (aperte de novo no ar = pulo duplo)
- START: pausar / iniciar
- BACK: sair

## Como gerar
Suba estes arquivos no GitHub (mantendo `.github/workflows/build.yml`). Em Actions, rode "Gerar XEX Zumbi Tsunami".
A primeira vez demora (compila o compilador); depois usa cache. Baixe o artifact `zumbitsunami-xex` -> `default.xex`.
Copie para o HD/pendrive e adicione a pasta no Aurora (Settings -> Content -> Paths).
