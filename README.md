# Utilitários

Utilitários para o **CCE MC-1000**, reunidos num repositório só: cada
pasta é um utilitário, com fontes, manual e testes, e os pacotes
prontos para baixar ficam nas Releases.

Preparado por Marcelo Coelho Silva.

## Utilitários

- **[wav_txt MC1000](wav_txt-mc1000/)** — aplicativo Windows 32 bits
  que converte o programa BASIC gravado em fita do MC-1000 de
  **WAV/CAS para listagem BASIC em TXT** e de volta, de **TXT para
  WAV** pronto para carregar com `LOAD`, pela tabela de tokens das
  ROMs MC-1000A e MC-1000B (96 palavras originais mais os 8 comandos
  novos). Pacote pronto na
  [Release v0.01](https://github.com/softwaremhacker-commits/utilitarios/releases/tag/v0.01).
- **[Biblioteca C MC 1000](biblioteca-c-mc1000/)** — biblioteca em C
  com nomes em português para programas compilados com o z88dk
  (`zcc +mc1000`): tabela de saltos `$C000` e endereços de leitura
  (ROM original, MC-1000A e MC-1000B), vetores avulsos e `INKEY$`
  das ROMs A/B, ponto flutuante do BASIC e, na ROM B, SD, comandos
  de arquivo, E/S da PL48, COLUMN 80/32 e inteiros de 32 bits pelo
  B_EXT. Pacote pronto na
  [Release biblioteca-c-v1.0](https://github.com/softwaremhacker-commits/utilitarios/releases/tag/biblioteca-c-v1.0).
