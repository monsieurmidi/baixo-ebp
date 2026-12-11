# Baixo EBP

Baixo elétrico virtual para Linux (VST3, LV2 e Standalone) com teclado visível
(A0–C8) que acende a tecla de cada nota tocada, rejeitável por biblioteca SFZ
em cascata e simulação de amplificador por convolução no estilo do
*Convolution Amp/Cab Modeler* do REAPER.

## Instalação rápida (release)

1. Baixe o asset do plugin e extraia:
   - `BaixoEBP-1.0.0-Linux-x64.tar.gz` (plugin + instalador)
2. Rode o instalador:

```bash
tar -xzf BaixoEBP-1.0.0-Linux-x64.tar.gz
cd BaixoEBP-1.0.0-Linux-x64
./install.sh
```

As bibliotecas (`BaixoEBP-Samples-1/2.tar.gz`, ~1,9 GB no total) são
**baixadas automaticamente** dessa release durante a instalação e salvas em
`~/.local/share/BaixoEBP/Samples/<Biblioteca>/Variacoes/` — que é a pasta que
o plugin escaneia por padrão. Se preferir, coloque os tarballs de samples na
mesma pasta do instalador (ou use `--samples-dir=DIR` / `--skip-samples`);
para espelhar outra release, defina `BAIXOEBP_RELEASE_URL`.

O instalador coloca o VST3 em `~/.vst3`, o LV2 em `~/.lv2`, o standalone em
`~/.local/bin/BaixoEBP` (atalho no menu de aplicativos apenas com `--desktop-entry`),
os samples em
`~/.local/share/BaixoEBP/Samples/` e copia os impulsos de amplificador da sua
própria instalação do REAPER (`Data/amp_models`) organizados por classe em
`~/.local/share/BaixoEBP/AmpModels/<Classe>/`. Sem REAPER instalado, os cabs
sintéticos EBP (4×10 e 1×15, embutidos) continuam disponíveis.

No REAPER: **Preferences → Plug-ins → VST3**, confirme `~/.vst3` no caminho,
clique em **Rescan** e insira "Baixo EBP" numa trilha de instrumento.

## Uso

- Teclado visível **A0–C8**; as notas que a biblioteca compreende ficam em tom
  mais escuro (faixa real das zonas do `.sfz`). Fora da faixa, a nota fica muda.
- Toca por MIDI, por clique/arraste no teclado (mais abaixo = mais velocity)
  e pelo teclado do PC (`A W S E D F T G Y H U J K O L P ;` a partir do C2).
- **Biblioteca** → menu em cascata por biblioteca e variação (`Samples/<Nome>/Variacoes/`).
  O botão **Bibliotecas...** (canto superior direito) escolhe outra pasta-raiz
  de bibliotecas; a escolha fica salva no projeto. Sem escolha manual, o plugin
  escaneia a pasta padrão da instalação (`~/.local/share/BaixoEBP/Samples`).
- **Amplificador** → menu em cascata: *Off (DI)*, *Cabs EBP* síntesis e
  *REAPER Convolution Amp/Cab* → classe (Fender, Marshall, Mesa Boogie, Vox,
  Dumble) → modelo. Cadeia: Drive (tanh) → Preamp → convolução FFT → Tone → Volume.
- Tudo (biblioteca, variação, amplificador, knobs) é salvo no projeto do REAPER.

Caminhos de dados (nesta ordem de prioridade):

| Variável | Conteúdo |
|---|---|
| `BAIXOEBP_SAMPLES` | pasta raiz das bibliotecas (contendo `<Biblioteca>/Variacoes/*.sfz`) |
| `BAIXOEBP_AMPS` | pasta `AmpModels/<Classe>/*.wav` |
| padrão | `~/.local/share/BaixoEBP/Samples` e `.../AmpModels` |

## Compilar do código-fonte

```bash
# Debian/Ubuntu (requer sudo para instalar as dependências)
sudo apt install cmake g++ git libasound2-dev libxrandr-dev libxinerama-dev \
  libxcursor-dev libxext-dev libxfixes-dev libxrender-dev \
  libfreetype-dev libfontconfig-dev

git clone <este-repositorio> BaixoEBP
cd BaixoEBP
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
# artefatos em build/BaixoEBP_artefacts/Release/{VST3,LV2,Standalone}
# copie VST3/BaixoEBP.vst3 para ~/.vst3 (ou para Plugins/VST3 do seu REAPER)
```

O JUCE 8.0.6 é baixado automaticamente via FetchContent na primeira
configuração. Os samples **não** fazem parte do repositório git (são grandes):
baixe os tarballs `BaixoEBP-Samples-*.tar.gz` da release ou qualquer pasta de
`.sfz` de baixo compatível e aponte com `BAIXOEBP_SAMPLES` ou pelo botão
*Samples...* na janela do plugin. Detalhes em [BIBLIOTECAS.md](BIBLIOTECAS.md).

## Licenças

- **Código-fonte do plugin: GPL-3.0-or-later** (ver `LICENSE`). O JUCE é
  distribuído sob GPLv3/comercial — binários desta release seguem a GPLv3.
- **Samples (release): CC0 1.0** — Growlybass, Fashionbass, Swagbass,
  Pastabass, Black And Blue Basses (Karoryfer Samples) e Bass YR (FreePats).
  Nenhum crédito é obrigatório, mas os autores são citados em BIBLIOTECAS.md.
- **Rickenbacker 4001 (Project16) não acompanha a release**: sua licença
  (CC-BY-NC-SA modificada) permite uso em produções, mas proíbe redistribuição
  dentro de biblioteca de samples. Quem quiser usa localmente, baixando dos
  links em BIBLIOTECAS.md — o plugin lê qualquer pasta `.sfz` equivalente.
- **Impulsos de amplificador**: os arquivos de `Data/amp_models` pertencem à
  sua instalação do REAPER; o instalador apenas os copia (organizados por
  classe) para a sua pasta de usuário. Nada disso vai para o git nem para os
  tarballs. Os cab síntesis EBP são gerados no código.
- **Foto de fundo (`Assets/Bass.jpg`)**: fornecida pelo autor do projeto e
  embutida no binário; em forks públicos, verifique os direitos da imagem
  antes de redistribuir ou substitua o arquivo.

## Estrutura do repositório

```
CMakeLists.txt          projeto JUCE (VST3 + LV2 + Standalone)
Source/                 PluginProcessor.{h,cpp} (motor + amp) / PluginEditor.{h,cpp} (GUI)
Assets/Bass.jpg         foto de fundo embutida na janela do plugin
installer/install.sh    instalador Linux usado também nos tarballs da release
BIBLIOTECAS.md          catálogo de bibliotecas, licenças e entrada de cada variação
```
