# Bibliotecas de samples de baixo — Baixo EBP

Catálogo das bibliotecas testadas. As marcadas **CC0** acompanham os tarballs `BaixoEBP-Samples-*.tar.gz` da release; as demais são **uso local** (não incluídas na distribuição pública).

Todas as bibliotecas abaixo acompanham a release em tarballs separados
(`BaixoEBP-Samples-1/2.tar.gz`), organizadas por nome com suas variações em
`Samples/<Biblioteca>/Variacoes/` (ex.: `Samples/Growlybass/Variacoes/*.sfz`,
`Samples/Rickenbacker4001/Variacoes/Dedos|Muted|Slap/`,
`Samples/BlackAndBlueBasses/Variacoes/`). No plugin, escolha a **Biblioteca**
e, ao passar o mouse, a variação na barra lateral do menu em cascata
(reinicie o REAPER para carregar a versão nova). O mesmo riff de teste foi
renderizado com cada uma — medições no histórico do projeto, antes da
nivelação automática de ganho do plugin.

| # | Biblioteca | Instrumento / técnica | Licença | Tamanho | PCM renderizado* | Entrada no plugin |
|---|---|---|---|---|---|---|
| 1 | **Growlybass** (atual) | Squier Jazz, dedos, 4 camadas × RR | CC0 | 183 MB | RMS 0,075 · pico −3,9 dB | `Growlybass/Variacoes/growlybass_clean.sfz` |
| 2 | **Fashionbass** | Jazz "Rick invertido", dedos, brilhante, estende até Lá grave | CC0 | 331 MB | RMS 0,062 · pico −8,4 dB · mais harmônicos | `Fashionbass/Variacoes/fashionbass_clean.sfz` |
| 3 | **Swagbass** | Primeiro Karoryfer, simples e direto | CC0 | 167 MB | RMS 0,044 · pico −7,4 dB (o mais quieto) | `Swagbass/Variacoes/swagbass_clean.sfz` |
| 4 | **Pastabass** | Squier Bass VI (escala curta, som "thud", oitava de guitarra) | CC0 | 467 MB | RMS 0,150 · pico −1,5 dB | `Pastabass/Variacoes/spaghetti.sfz` (+ fetuccine, linguine, tagliatelle) |
| 5 | **Black And Blue Basses** | DOIS baixos 5 cordas: babyblue sólido **palheta** + darkblack hollowbody **dedos** | CC0 | 1,1 GB | RMS 0,126 · pico −4,0 dB · fundamental forte | `BlackAndBlueBasses/Variacoes/04-babyblue_warm.sfz` (há 11 programas em `Variacoes/`) |
| 6 | **Rickenbacker 4001** (Project16) | Rick clássico: fingered/muted/slap, captadores ponte/pescoço/ambos, 5 camadas | CC-BY-NC-SA c/ modificação¹ | 485 MB | RMS 0,345 · pico −0,1 dB (o mais quente) | `Rickenbacker4001/Variacoes/Dedos/Fingered1.sfz` (+ Picked, Muted e Slap) |
| 7 | **Bass YR** (FreePats) | Yamaha RBX, **dedos** e **palheta**, 1 camada — mínimo e punch | CC0 | 6 MB | RMS 0,272 · pico −0,8 dB (dedos) | `BassYR-FreePats/Variacoes/FingerBassYR 20190930.sfz` e `PickedBassYR 20190930.sfz` |

\* Medições do riff de teste (notas E2–bruto) renderizado via REAPER headless
com cada biblioteca — servem para comparar nível/timbre, não são definitivas.
O plugin agora **nivela o ganho por biblioteca** automaticamente ao carregar
(pico alvo −3 dB), então troque pelo menu Amplificador e ajuste só no gosto.

¹ Licença do Rickenbacker: o README do autor permite usar em produção musical
comercial sem custo, mas **proíbe redistribuir samples dentro de biblioteca
dedicada**. Use pessoalmente nas suas músicas; para distribuir o plugin com
samples embutidos, prefira as CC0.

## Não incluída na release (link manual, uso local)

- **Standard Bass** (Unreal Instruments) — DI multiarticulação (sustain,
  muted, pick, slap, keyswitches), ~1.400 samples FLAC, 233 MB em RAR,
  licença customizada (uso gratuito, sem redistribuição). O download via
  Google Drive bloqueou a descarga automática. Baixe em
  <https://unreal-instruments.wixsite.com/unreal-instruments/standard-bass>,
  extraia com 7z para `Samples/StandardBass/Variacoes/` e ela aparece no menu.

## Como trocar

1. Reinicie o REAPER (a instância aberta mantém o plugin antigo em memória).
2. Abra o Baixo EBP na trilha, escolha a **Biblioteca** e a **Variação**
   nos menus em cascata — a troca é salva no projeto. A faixa escura do teclado
   mostra as zonas reais (.sfz) da variação; fora dela, a nota fica muda.
3. "Dedo (sustain)" / "Curto (staccato)" continua valendo onde a biblioteca
   tem samples curtos (ex.: Growlybass). Nas demais, use o arquivo `.sfz`
   correspondente (ex.: `..._stac...`, `Muted`, `Slapped`).

Dica para testar rápido: abra `Renders/tests/*.wav` lado a lado no REAPER
(um por trilha, mesmo riff) e alterne o solo ouvindo cada timbre.
