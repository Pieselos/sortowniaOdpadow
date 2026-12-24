#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

PRESET="debug"
CLEAN=0
NO_BUILD=0
SIM_ARGS=()

usage() {
    cat <<'EOF'
Uzycie: ./run.sh [opcje_run] [opcje_symulacji] [-- dodatkowe_argumenty]

Opcje run.sh:
  -p, --preset <nazwa>   Preset CMake z CMakePresets.json: debug | release (domyslnie: debug)
  -r, --release          Skrot dla --preset release
  -c, --clean            Usun katalog build/<preset> przed budowaniem
      --no-build         Pomin krok cmake configure/build (tylko uruchom)
  -h, --help             Pokaz te pomoc

Opcje symulacji (przekazywane do sortowni):
  -s, --tscale <N>       Przyspieszenie czasu (>= 1)
      --tp <H>           Godzina otwarcia Tp (0..23)
      --tk <H>           Godzina zamkniecia Tk (1..24, Tk > Tp)
  -S, --trucks <N>       Liczba smieciarek S
  -M, --truck-mass <N>   Ladownosc smieciarki M
  -P, --truck-vol <N>    Pojemnosc smieciarki P
  -K, --belt-vol <N>     Maks. objetosc tasmy 1 K
  -B, --belt-mass <N>    Udzwig tasmy 1 M_belt (K*6 > M_belt)
  -W, --hazard-mass <N>  Ladownosc ciezarowki P4 W
  -V, --hazard-vol <N>   Pojemnosc ciezarowki P4 V
      --unload-min <S>   Min. czas wrzucenia odpadu [s sym.]
      --unload-max <S>   Maks. czas wrzucenia odpadu [s sym.]
      --sort-min <S>     Min. czas sortowania odpadu [s sym.]
      --sort-max <S>     Maks. czas sortowania odpadu [s sym.]

Przyklady:
  ./run.sh
  ./run.sh -s 100
  ./run.sh --tscale 500 --trucks 10 --tp 8 --tk 20 --release
  ./run.sh -c -s 50 -S 8 -K 16 -B 50 -W 24 -V 24
EOF
}

require_value() {
    local opt="$1"
    if [[ $# -lt 2 || -z "$2" ]]; then
        echo "Blad: opcja $opt wymaga wartosci." >&2
        exit 1
    fi
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        -p|--preset)
            require_value "$1" "${2:-}"
            PRESET="$2"
            shift 2
            ;;
        --preset=*)
            PRESET="${1#*=}"
            shift
            ;;
        -r|--release)
            PRESET="release"
            shift
            ;;
        -c|--clean)
            CLEAN=1
            shift
            ;;
        --no-build)
            NO_BUILD=1
            shift
            ;;
        -s|--tscale|--tp|--tk|-S|--trucks|-M|--truck-mass|-P|--truck-vol|-K|--belt-vol|-B|--belt-mass|-W|--hazard-mass|-V|--hazard-vol|--unload-min|--unload-max|--sort-min|--sort-max)
            require_value "$1" "${2:-}"
            SIM_ARGS+=("$1" "$2")
            shift 2
            ;;
        --tscale=*|--tp=*|--tk=*|--trucks=*|--truck-mass=*|--truck-vol=*|--belt-vol=*|--belt-mass=*|--hazard-mass=*|--hazard-vol=*|--unload-min=*|--unload-max=*|--sort-min=*|--sort-max=*)
            SIM_ARGS+=("$1")
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        --)
            shift
            SIM_ARGS+=("$@")
            break
            ;;
        *)
            echo "Blad: nieznana opcja '$1'. Uzyj --help." >&2
            exit 1
            ;;
    esac
done

if [[ "$PRESET" != "debug" && "$PRESET" != "release" ]]; then
    echo "Blad: nieznany preset '$PRESET' (dozwolone: debug, release)." >&2
    exit 1
fi

BUILD_DIR="$ROOT_DIR/build/$PRESET"
BIN_DIR="$BUILD_DIR/bin"

if [[ "$CLEAN" -eq 1 ]]; then
    echo "==> Czyszcze $BUILD_DIR"
    rm -rf "$BUILD_DIR"
fi

if [[ "$NO_BUILD" -eq 0 ]]; then
    cd "$ROOT_DIR"
    echo "==> Konfiguruje CMake (preset: $PRESET)"
    cmake --preset "$PRESET"

    echo "==> Buduje projekt (preset: $PRESET)"
    cmake --build --preset "$PRESET"
fi

if [[ ! -x "$BIN_DIR/sortownia" ]]; then
    echo "Blad: brak pliku wykonywalnego $BIN_DIR/sortownia (uruchom bez --no-build)." >&2
    exit 1
fi

# Zapewnia zapis logow do glownego katalogu logs/ mimo uruchamiania z build/<preset>/bin
mkdir -p "$ROOT_DIR/logs"
if [[ -d "$BIN_DIR/logs" && ! -L "$BIN_DIR/logs" ]]; then
    echo "Uwaga: $BIN_DIR/logs jest zwyklym katalogiem - logi trafia tam." >&2
else
    ln -sfn "$ROOT_DIR/logs" "$BIN_DIR/logs"
fi

echo "==> Uruchamiam: sortownia ${SIM_ARGS[*]}"
cd "$BIN_DIR"
exec ./sortownia "${SIM_ARGS[@]}"
