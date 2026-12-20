# wav_txt MC1000 — WAV ⇄ BASIC texto

**Versão 0.01 · aplicativo Windows 32 bits (Win32)**
Preparado por Marcelo Coelho Silva.

Converte o programa BASIC gravado em fita — o bloco que o comando
`LOAD` lê, com nome **sem aspas** — de **WAV para listagem em TXT** e
de volta, de **TXT para WAV** pronto para carregar com `LOAD`.

A tokenização é a da **ROM MC-1000B**, que é a mesma da **ROM
MC-1000A**: as 96 palavras originais (`$80`–`$DF`), sem alteração,
mais os 8 comandos novos com token próprio (`$E0`–`$E7`). O BASIC da
B apenas expande o da A (cartão SD, RS-232, teclado PS/2) — não muda
tokens nem o formato de fita. Por isso a mesma fita serve nas duas
ROMs, e o programa avisa quando a listagem usa recursos que só a B
tem.

## Instalação

Não há instalador. Descompacte o ZIP numa pasta qualquer e execute
`mc1000-wav-basic.exe`. É um programa Win32 de 32 bits: roda no
Windows de 32 e de 64 bits, sem precisar instalar runtime nenhum
(usa só as DLLs do próprio Windows).

## WAV → TXT (listar o programa da fita)

1. Em **WAV/CAS de entrada**, escolha o arquivo `.wav` da fita
   (também aceita `.cas`). Pode arrastar o arquivo para a janela.
2. O programa lê a fita e enche a lista **Bloco da fita** com os
   blocos encontrados (nome, endereços, tamanho e se é BASIC). Se a
   fita tiver vários blocos, escolha qual converter; por padrão vem
   selecionado o primeiro bloco BASIC.
3. Confira o **TXT de saída** e clique em **Converter WAV para TXT**.

A listagem sai em texto puro, uma linha numerada por linha do
programa, com as palavras-chave expandidas — inclusive os comandos
novos das ROMs A/B. O quadro de mensagens informa nome do bloco,
número de linhas, tamanho tokenizado, comandos novos usados,
recursos só da ROM B detectados e avisos (por exemplo, bytes de
código de máquina depois do fim do programa, que não vão para o
TXT, ou bytes com erro de paridade na gravação).

A leitura do WAV aceita gravação de verdade, não só arquivo gerado:
PCM de 8/16/24/32 bits ou float, mono ou estéreo, qualquer taxa de
amostragem, polaridade invertida, volume baixo, deslocamento DC,
ruído moderado e velocidade da fita fora do nominal — o limiar entre
bit curto e longo é calibrado pelo próprio tom líder da gravação.

## TXT → WAV (gerar a fita do LOAD)

1. Em **TXT de entrada**, escolha a listagem (`.txt` ou `.bas`) com
   as linhas numeradas. Pode arrastar o arquivo para a janela.
2. Confira o **WAV de saída** e o **Nome na fita** (1 a 5 letras ou
   números; vem sugerido a partir do nome do arquivo). Nome em
   branco gera a fita que carrega com `LOAD` sem nome, como as fitas
   BASIC dos jogos.
3. **Velocidade**: a *normal* é a recomendada — carrega sempre nas
   ROMs A e B. A *rápida* é o formato das fitas de jogos, cerca de
   13% mais curta, mas com calibração mais apertada.
4. Marque **Gravar também o.cas** se quiser o bloco lógico ao lado
   do WAV (para outros emuladores; no MAME4droid usa-se o `.wav`).
5. Clique em **Converter TXT para WAV**.

Para carregar no MC-1000 (real, EMU1000 ou MAME4droid): monte o WAV
no cassete, rebobine, digite **`LOAD NOME`** — sem aspas; na ROM B,
nome entre aspas é cartão SD — dê Play e espere o `OK`. Depois,
`LIST` para ver e `RUN` para rodar. Não há autorun.

## Regras do TXT

- Uma linha do programa por linha do arquivo, começando com o número
  (0 a 65529). Linhas fora de ordem são ordenadas; número duplicado
  é erro. Linhas em branco são ignoradas.
- Só ASCII imprimível, sem acentos — é o conjunto de caracteres do
  MC-1000. Letras de código podem ser minúsculas (a ROM
  maiusculiza); dentro de aspas, depois de `REM` e depois de `DATA`
  o texto é preservado como está.
- A tokenização segue a ROM à risca: palavra-chave casa em qualquer
  posição, mesmo colada (`FORI=1TO10` funciona; `TOTAL` vira
  `TO`+`TAL`, como na máquina). Nome de variável não pode conter
  palavra-chave. Não há abreviação de três letras.
- Depois de `LOAD`/`SAVE` o resto da linha é literal, como na ROM —
  é o que permite `SAVE "PROG.BAS"` e `LOAD A$` da ROM B irem e
  voltarem intactos.
- Linha com mais de 254 caracteres carrega e roda, mas não dá para
  editar no editor da ROM; o programa avisa.
- Programa que passa de `$4000` só cabe na ROM B com a PL48 (48 KB);
  o programa avisa. Na ROM A/original são 16 KB.
- Byte fora do ASCII imprimível (controle, gráfico) faz a ida e
  volta como `\xNN` no TXT, e `\\` representa uma barra invertida
  literal. É a única extensão em relação à listagem da máquina, e
  só aparece quando o programa tem esse tipo de byte.

## Comandos novos das ROMs A e B

| Token | Comando | Observação |
|---|---|---|
| `$E0` | `CIRCLE X,Y,R` | sem parênteses |
| `$E1` | `BEEP` | liga o bip de tecla |
| `$E2` | `NOBEEP` | desliga o bip de tecla |
| `$E3` | `GR6` | modo gráfico CG6 |
| `$E4` | `COLOR2` | segunda paleta |
| `$E5` | `HGR2` | alta resolução preto/verde |
| `$E6` | `CLEAR2` | inteiros `AB%`/`AB!` (na A, carrega o payload; na B, já incorporado) |
| `$E7` | `TSAVE` | na B grava no SD; na A, na fita |

Programa que usa esses comandos só roda nas ROMs A/B — na ROM
original a fita carrega, mas o `LIST` mostra lixo nesses tokens e o
`RUN` dá erro. O conversor lista os comandos novos usados.

Recursos **só da ROM B** — `PR#3`/`PR#4` (arquivos no SD), `PR#5`
(RS-232), `SAVE`/`LOAD` com nome entre aspas ou expressão string,
`INP`/`OUT` com porta negativa — também são detectados e avisados:
a fita carrega na ROM A, mas o programa não roda igual nela.

## Linha de comando

O mesmo executável funciona em linha de comando (sem abrir a
janela), para converter em lote:

```
mc1000-wav-basic.exe --wav-para-txt entrada.wav [saida.txt] [--bloco N]
mc1000-wav-basic.exe --txt-para-wav entrada.txt [saida.wav] [--nome NOME] [--rapido] [--cas]
mc1000-wav-basic.exe --listar-blocos entrada.wav
mc1000-wav-basic.exe --ajuda
```

Sem o arquivo de saída, ele é derivado do de entrada trocando a
extensão. `--nome ""` gera nome em branco na fita. Sem `--nome`, o
nome é derivado do arquivo TXT. Na linha de comando, arquivo de
saída existente é substituído sem perguntar.

## Limites e cuidados

- Bloco de máquina (o do `TLOAD`) e matriz (o do `LOAD*`) não viram
  listagem: o programa reconhece e explica. O conversor é para
  programa BASIC do `LOAD`.
- Programa BASIC com código de máquina depois do fim (o truque dos
  jogos de uma linha `0 CALL...`) converte só a parte BASIC e
  avisa quantos bytes ficaram de fora. O WAV original continua
  sendo a cópia completa.
- Gravação com erro de paridade: o byte é mantido e o erro é
  avisado, para você conferir a listagem — algum caractere pode ter
  vindo errado da fita.
- Para gravar fita de verdade a partir do MC-1000, grave em WAV PCM
  mono ou estéreo, sem redução de ruído nem normalização agressiva,
  e sem cortar o começo: o tom líder é o que calibra a leitura.

## Exemplo incluído

Na pasta `exemplo` vão `exemplo.txt`, `exemplo.wav` e `exemplo.cas`
(nome na fita: `EXEMP`). Carregue com `LOAD EXEMP`, dê Play, e
depois `LIST`/`RUN`: usa `GR6`, `COLOR2`, `CIRCLE`, `BEEP` e
`NOBEEP`, e roda igual nas ROMs A e B.

## Testes feitos

- Ida e volta TXT → CAS → TXT → CAS e TXT → WAV → TXT byte a byte
  idênticas, incluindo comandos novos, recursos só da B, literais de
  `REM`/`DATA`/`LOAD`/`SAVE` e bytes crus.
- As quatro fitas da sequência 01 do MC 1000 - BASIC by INPUT
  decodificadas e reconvertidas byte a byte iguais aos `.cas` de
  referência.
- Variantes de WAV: polaridade invertida, volume baixo com DC,
  estéreo, 22050/48000 Hz, fita 15% rápida e 18% lenta, ruído,
  float32 e fita com dois blocos.
- WAV gerado carregado no EMU1000 com a ROM A e com a ROM B/PL48:
  `LOAD EXEMP`, RAM conferindo com o payload, `LIST` e `RUN`
  corretos nas duas.
- Programa digitado e gravado com `SAVE` na ROM B e na ROM A
  (EMU1000) decodificado de volta para a listagem exata.
