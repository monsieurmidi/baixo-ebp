#!/usr/bin/env bash
# Instalador do Baixo EBP para Linux (REAPER e standalone)
# Uso: ./install.sh [--samples-dir DIR] [--skip-samples] [--desktop-entry] [--help]
# NOTA: --desktop-entry cria atalho em ~/.local/share/applications (opt-in:
#       nem todos os desktops lidam bem com a inclusao dinamica de icones).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
[ -n "${HOME:-}" ] || { echo "ERRO: HOME nao definido; abortando por seguranca." >&2; exit 1; }
SAMPLES_DEST="$HOME/.local/share/BaixoEBP/Samples"
AMPS_DEST="$HOME/.local/share/BaixoEBP/AmpModels"
VST3_DEST="$HOME/.vst3"
LV2_DEST="$HOME/.lv2"
BIN_DEST="$HOME/.local/bin"
SAMPLES_DIR=""
SKIP_SAMPLES=0
DESKTOP_ENTRY=0

for arg in "$@"; do
    case "$arg" in
        --samples-dir) echo "Use: --samples-dir=/caminho" >&2; exit 1 ;;
        --samples-dir=*) SAMPLES_DIR="${arg#*=}" ;;
        --skip-samples) SKIP_SAMPLES=1 ;;
        --desktop-entry) DESKTOP_ENTRY=1 ;;
        -h|--help) grep '^#' "$0" | head -5; exit 0 ;;
        *) echo "Opcao desconhecida: $arg (use --help)" >&2; exit 1 ;;
    esac
done

echo "== Baixo EBP — instalando =="
mkdir -p "$VST3_DEST" "$LV2_DEST" "$BIN_DEST" "$SAMPLES_DEST"
# Hierarquia padrao das bibliotecas: <raiz>/<Biblioteca>/Variacoes (criada mesmo sem samples)
for lib in Growlybass Fashionbass Swagbass Pastabass BassYR-FreePats BlackAndBlueBasses; do
    mkdir -p "$SAMPLES_DEST/$lib/Variacoes"
done
for cls in Dumble "EBP Cabs" Fender Marshall "Mesa Boogie" Vox; do
    mkdir -p "$AMPS_DEST/$cls"
done
# Impede o Tracker (indexador do GNOME) de varrer milhares de WAVs em ~/.local/share/BaixoEBP
touch "$HOME/.local/share/BaixoEBP/.trackerignore" 2>/dev/null || true

# Bibliotecas primeiro: se algo interromper a instalacao, o essencial ja esta no disco.
# ---- bibliotecas (samples): local (varias pastas) ou download da release ----
SAMPLES_TARBALLS=("BaixoEBP-Samples-1.tar.gz" "BaixoEBP-Samples-2.tar.gz")
RELEASE_URL="${BAIXOEBP_RELEASE_URL:-https://github.com/monsieurmidi/baixo-ebp/releases/download/v1.1.1}"
DOWNLOAD_DIR="$HOME/.local/share/BaixoEBP/downloads"
mkdir -p "$DOWNLOAD_DIR"

find_tarball() {
    local name="$1" d
    for d in "$SCRIPT_DIR" "$SCRIPT_DIR/.." "$PWD" "$HOME/Downloads"; do
        if [ -f "$d/$name" ]; then echo "$d/$name"; return 0; fi
    done
    if [ -f "$DOWNLOAD_DIR/$name" ]; then echo "$DOWNLOAD_DIR/$name"; return 0; fi
    return 1
}

download_checksums() {
    [ -f "$DOWNLOAD_DIR/checksums.sha256" ] && return 0
    if command -v curl >/dev/null 2>&1; then
        curl -fsL -o "$DOWNLOAD_DIR/checksums.sha256" "${RELEASE_URL%/}/checksums.sha256" 2>/dev/null || true
    elif command -v wget >/dev/null 2>&1; then
        wget -q -O "$DOWNLOAD_DIR/checksums.sha256" "${RELEASE_URL%/}/checksums.sha256" 2>/dev/null || true
    fi
}

download_tarball() {
    local name="$1"
    if [ -z "$RELEASE_URL" ]; then return 1; fi
    echo "Baixando $name de ${RELEASE_URL%/} ..." >&2
    if command -v curl >/dev/null 2>&1; then
        curl -fL --progress-bar -C - -o "$DOWNLOAD_DIR/$name" "${RELEASE_URL%/}/$name" || return 1
    elif command -v wget >/dev/null 2>&1; then
        wget -c -O "$DOWNLOAD_DIR/$name" "${RELEASE_URL%/}/$name" || return 1
    else
        echo "ERRO: nem curl nem wget encontrados para baixar." >&2; return 1
    fi
    echo "$DOWNLOAD_DIR/$name"
}

verify_checksum() {
    local tarball="$1" name sumfile
    name="$(basename "$tarball")"
    for sumfile in "$SCRIPT_DIR/checksums.sha256" "$(dirname "$tarball")/checksums.sha256" "$DOWNLOAD_DIR/checksums.sha256"; do
        if [ -f "$sumfile" ] && grep -q " $name\$" "$sumfile"; then
            if (cd "$(dirname "$tarball")" && sha256sum -c --quiet <(grep " $name\$" "$sumfile")); then
                echo "Checksum OK: $name"; return 0
            else
                echo "ERRO: checksum invalido para $name" >&2; return 1
            fi
        fi
    done
    return 0
}

install_samples_tarball() {
    local tarball="$1"
    verify_checksum "$tarball" || return 1
    local staging="$HOME/.local/share/BaixoEBP/.staging-$$"
    rm -rf "$staging"; mkdir -p "$staging"
    echo "Extraindo $(basename "$tarball") ..."
    tar -xzf "$tarball" -C "$staging" || { rm -rf "$staging"; return 1; }
    if [ -d "$staging/Samples" ]; then
        cp -r "$staging/Samples"/. "$SAMPLES_DEST"/
    else
        cp -r "$staging"/. "$SAMPLES_DEST"/
    fi
    rm -rf "$staging"
}

if [ "$SKIP_SAMPLES" -eq 0 ]; then
    if [ -n "$SAMPLES_DIR" ]; then
        if [ -d "$SAMPLES_DIR" ]; then
            cp -r "$SAMPLES_DIR"/. "$SAMPLES_DEST"/
            echo "Samples de $SAMPLES_DIR -> $SAMPLES_DEST"
        else
            echo "ERRO: --samples-dir nao encontrado: $SAMPLES_DIR" >&2; exit 1
        fi
    else
        missing=""
        download_checksums
        for name in "${SAMPLES_TARBALLS[@]}"; do
            tb="$(find_tarball "$name" || true)"
            if [ -z "$tb" ]; then
                tb="$(download_tarball "$name" || true)"
            fi
            if [ -n "$tb" ] && [ -f "$tb" ]; then
                install_samples_tarball "$tb" || missing="$missing $name(erro)"
            else
                missing="$missing $name"
            fi
        done
        libcount="$(find "$SAMPLES_DEST" -mindepth 1 -maxdepth 1 -type d 2>/dev/null | wc -l)"
        sfzcount="$(find "$SAMPLES_DEST" -name '*.sfz' 2>/dev/null | wc -l)"
        if [ "$sfzcount" -eq 0 ]; then
            echo "ERRO: nenhuma biblioteca instalada em $SAMPLES_DEST" >&2
            echo "Baixe BaixoEBP-Samples-1.tar.gz e BaixoEBP-Samples-2.tar.gz para a MESMA pasta" >&2
            echo "do install.sh (ou ~/Downloads) e rode de novo, ou defina a URL da release:" >&2
            echo "  (o instalador baixa de $RELEASE_URL — verifique sua conexao e rode de novo)" >&2
            echo "O instalador baixa os tarballs automaticamente quando essa variavel esta definida." >&2
            exit 1
        fi
        echo "Bibliotecas instaladas: $libcount pasta(s), $sfzcount variacoes .sfz em $SAMPLES_DEST"
        echo "Hierarquia garantida:"; find "$SAMPLES_DEST" -maxdepth 2 -type d | sort | sed 's/^/  /'
        if [ -n "$missing" ]; then
            echo "AVISO: nao instalados:$missing (rode de novo apos baixar; o instalador e idempotente)" >&2
        fi
    fi
fi

# ---- plugin VST3 / LV2 / standalone (esperados ao lado deste script) ----
if [ -d "$SCRIPT_DIR/BaixoEBP.vst3" ]; then
    rm -rf "$VST3_DEST/BaixoEBP.vst3"
    cp -r "$SCRIPT_DIR/BaixoEBP.vst3" "$VST3_DEST/"
    echo "VST3 -> $VST3_DEST/BaixoEBP.vst3"
    # Se o REAPER foi instalado com Plugins/VST3 na propria pasta, copia tambem la.
    for cand in "$HOME/REAPER/Plugins/VST3" "$HOME/opt/REAPER/Plugins/VST3"; do
        if [ -d "$cand" ]; then
            rm -rf "$cand/BaixoEBP.vst3"; cp -r "$SCRIPT_DIR/BaixoEBP.vst3" "$cand/"
            echo "VST3 (extra) -> $cand/BaixoEBP.vst3"
        fi
    done
else
    echo "AVISO: BaixoEBP.vst3 nao encontrado ao lado do instalador — pulando plugin." >&2
fi

if [ -d "$SCRIPT_DIR/BaixoEBP.lv2" ]; then
    rm -rf "$LV2_DEST/BaixoEBP.lv2"
    cp -r "$SCRIPT_DIR/BaixoEBP.lv2" "$LV2_DEST/"
    echo "LV2 -> $LV2_DEST/BaixoEBP.lv2"
fi

if [ -f "$SCRIPT_DIR/BaixoEBP" ]; then
    cp "$SCRIPT_DIR/BaixoEBP" "$BIN_DEST/BaixoEBP"
    chmod +x "$BIN_DEST/BaixoEBP"
    echo "Standalone -> $BIN_DEST/BaixoEBP"
    # Por padrao NAO cria .desktop: em alguns ambientes (GNOME Shell + extensoes)
    # a notificacao de novo aplicativo derruba o shell. Use --desktop-entry se quiser.
    if [ "$DESKTOP_ENTRY" -eq 1 ]; then
        mkdir -p "$HOME/.local/share/applications"
        cat > "$HOME/.local/share/applications/baixoebp.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Baixo EBP
Comment=Baixo eletrico virtual (VST3/LV2/standalone)
Exec=$BIN_DEST/BaixoEBP
Icon=multimedia-audio
Categories=Audio;AudioVideo;Music;
EOF
    fi
fi

# ---- amplificadores: IRs EBP que acompanham o pacote ----
if [ -d "$SCRIPT_DIR/AmpModels" ]; then
    cp -r "$SCRIPT_DIR/AmpModels"/. "$AMPS_DEST"/
    echo "IRs EBP do pacote -> $AMPS_DEST/<Classe>/"
fi

# ---- amplificadores: copia organizada dos IRs do REAPER do proprio usuario ----
mkdir -p "$AMPS_DEST"
REAPER_AMPS=""
for cand in \
    "${REAPER_DATA_DIR:+$REAPER_DATA_DIR/Data/amp_models}" \
    "$HOME/.config/REAPER/Data/amp_models" \
    "$HOME/REAPER/Data/amp_models" \
    "$HOME/opt/REAPER/Data/amp_models" \
    "/opt/REAPER/Data/amp_models" \
    "/usr/local/share/REAPER/Data/amp_models"; do
    if [ -n "$cand" ] && [ -d "$cand" ]; then REAPER_AMPS="$cand"; break; fi
done
if [ -n "$REAPER_AMPS" ]; then
    count=0
    for wav in "$REAPER_AMPS"/*.wav; do
        [ -e "$wav" ] || continue
        base="$(basename "$wav")"
        case "$base" in
            "Mesa Boogie"*) brand="Mesa Boogie" ;;
            *) brand="$(echo "$base" | cut -d' ' -f1)" ;;
        esac
        mkdir -p "$AMPS_DEST/$brand"
        cp "$wav" "$AMPS_DEST/$brand/"
        count=$((count+1))
    done
    echo "IRs do REAPER ($REAPER_AMPS): $count arquivos -> $AMPS_DEST/<Classe>/"
else
    echo "Nenhuma pasta Data/amp_models do REAPER encontrada — ficarao disponiveis"
    echo "os IRs EBP do pacote (classe EBP Cabs e modelos por classe)."
fi

cat <<'EOF'

== Instalacao concluida ==
No REAPER: Preferences > Plug-ins > VST3 — confirme que ~/.vst3 esta no caminho
(ou ~/REAPER/Plugins/VST3, se voce usa o REAPER portavel) e clique em Rescan.
Depois crie uma trilha de instrumento e insira "Baixo EBP" (VST3i).
Sem REAPER, rode: ~/.local/bin/BaixoEBP
EOF
