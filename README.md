# Baixo EBP

Baixo elétrico virtual para Linux (VST3, LV2 e Standalone) com teclado visível
(A0–C8) que acende a tecla de cada nota tocada, biblioteca SFZ selecionável em
menu em cascata e simulação de amplificador por convolução no estilo do
*Convolution Amp/Cab Modeler* do REAPER.

![Baixo EBP — janela do plugin com teclado A0–C8, biblioteca Black And Blue Basses e amplificador EBP Marshall Live](docs/print.png) 

## Instalação rápida (release)

1. Baixe o asset do plugin e extraia:
   - `BaixoEBP-1.1.2-Linux-x64.tar.gz` (plugin + instalador)
2. Rode o instalador:

```bash
tar -xzf BaixoEBP-1.1.2-Linux-x64.tar.gz
cd BaixoEBP-1.1.2-Linux-x64
./install.sh
```

As bibliotecas (`BaixoEBP-Samples-1/2.tar.gz`, ~1,9 GB no total) são
**baixadas automaticamente** dessa release durante a instalação, conferidas
pelo SHA-256 e salvas em `~/.local/share/BaixoEBP/Samples/<Biblioteca>/Variacoes/`
— a pasta que o plugin escaneia por padrão. Se preferir, coloque os tarballs
de samples na mesma pasta do instalador (ou use `--samples-dir=DIR` /
`--skip-samples`); para espelhar outra release, defina `BAIXOEBP_RELEASE_URL`.
O instalador é idempotente: pode rodar de novo para baixar o que faltar.

O instalador coloca o VST3 em `~/.vst3`, o LV2 em `~/.lv2`, o standalone em
`~/.local/bin/BaixoEBP`, os samples na pasta acima e os impulsos de
amplificador em `~/.local/share/BaixoEBP/AmpModels/<Classe>/` — os IRs EBP que
acompanham o pacote e, se o REAPER estiver instalado, uma cópia organizada por
classe dos IRs da sua própria instalação (`Data/amp_models`). A entrada no
menu de aplicativos (`.desktop`) é **opt-in**: só é criada com `--desktop-entry`.

No REAPER: **Preferences → Plug-ins → VST3**, confirme `~/.vst3` no caminho,
clique em **Rescan** e insira "Baixo EBP" numa trilha de instrumento.
Sem REAPER, rode `~/.local/bin/BaixoEBP`.

## Uso

- Teclado visível **A0–C8**; as notas que a biblioteca compreende ficam em tom
  mais escuro (faixa real das zonas do `.sfz`, `lokey/hikey`). Fora da faixa,
  a nota fica muda — o plugin nunca inventa pitch-shift extremo nem synth
  quando há biblioteca carregada (o synth de reserva só toca sem biblioteca).
- Toca por MIDI, por clique/arraste no teclado (mais abaixo = mais velocity)
  e pelo teclado do PC (`A W S E D F T G Y H U J K O L P ;` a partir do C2).
  A última nota tocada aparece em **Última nota:**, no canto da faixa de controles.
- **Biblioteca** (passe o mouse ou clique): menu em cascata com uma entrada por
  biblioteca encontrada nas pastas-padrão; ao passar sobre uma biblioteca, abre
  ao lado a lista das suas variações — subpastas viram submenu (ex.: Dedos,
  Muted, Slap do Rickenbacker). Só aparecem bibliotecas cujos arquivos existem.
- **Bibliotecas...** (canto superior direito): escolhe outra pasta-raiz de
  bibliotecas (uma subpasta por biblioteca, cada uma com `Variacoes/*.sfz`).
  A escolha fica salva no projeto do REAPER. Sem escolha manual, o plugin
  escaneia a pasta padrão da instalação (`~/.local/share/BaixoEBP/Samples`).
- **Sustain sempre:** não há chave de articulação — cada biblioteca/patch é
  tocado com a sua articulação integral (sustain nos patches normais; um patch
  só-staccato ou só-ghost toca inteiro nesse caráter, sem mistura por nota).
- **Amplificador** (passe o mouse ou clique): menu em cascata por classe —
  *Off (DI direto)* e um submenu por pasta de IRs encontrada (Dumble, EBP Cabs,
  Fender, Marshall, Mesa Boogie, Vox) → modelo. Cadeia de sinal:
  Drive (tanh) → Preamp → convolução FFT (amp/cab) → Tone (lowpass) → Volume.
  Padrão: **EBP Bassman Round**, Preamp −18 dB.
- Tudo (biblioteca/variação, pasta-raiz, amplificador, knobs) é salvo no projeto.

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

git clone https://github.com/monsieurmidi/baixo-ebp.git
cd baixo-ebp
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
# artefatos em build/BaixoEBP_artefacts/Release/{VST3,LV2,Standalone}
# copie VST3/BaixoEBP.vst3 para ~/.vst3 (ou para Plugins/VST3 do seu REAPER)
```

O JUCE 8.0.6 é baixado automaticamente via FetchContent na primeira
configuração. Os samples **não** fazem parte do repositório git (são grandes):
baixe os tarballs `BaixoEBP-Samples-*.tar.gz` da release, rode o instalador
(eles vêm por download automático) ou aponte `BAIXOEBP_SAMPLES` / o botão
**Bibliotecas...** para qualquer pasta no mesmo formato. Detalhes em
[BIBLIOTECAS.md](BIBLIOTECAS.md).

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
- **Impulsos de amplificador**:
  - Os IRs **EBP** (`AmpModels/*/EBP*.wav`) foram gerados pelo projeto
    (`tools/gerar_irs_ebp.py`) e estão sob **CC0 1.0** — acompanham a release.
  - Os arquivos de `Data/amp_models` pertencem à sua instalação do REAPER; o
    instalador apenas os copia (organizados por classe) para a sua pasta de
    usuário. Nada disso vai para o git nem para os tarballs.
- **Foto de fundo (`Assets/Bass.jpg`)**: fornecida pelo autor do projeto e
  embutida no binário; em forks públicos, verifique os direitos da imagem
  antes de redistribuir ou substitua o arquivo.

## Estrutura do repositório

```
CMakeLists.txt          projeto JUCE (VST3 + LV2 + Standalone)
Source/                 PluginProcessor.{h,cpp} (motor + amp) / PluginEditor.{h,cpp} (GUI)
Assets/Bass.jpg         foto de fundo embutida na janela do plugin
AmpModels/<Classe>/     IRs de amplificador EBP (CC0) por classe
installer/install.sh    instalador Linux usado também nos tarballs da release
docs/print.png            captura da janela do plugin (imagem desta página)
tools/gerar_irs_ebp.py  gerador dos IRs EBP (EQ por classe + cabs)
BIBLIOTECAS.md          catálogo de bibliotecas, licenças e entrada de cada variação
```
