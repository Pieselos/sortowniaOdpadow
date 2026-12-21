#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

PRESET="debug"
TSCALE=""
CLEAN=0
NO_BUILD=0
EXTRA_ARGS=()

usage() {
    cat <<'EOF'
Uzycie: ./run.sh [opcje] [-- dodatkowe_argumenty_dla_sortowni]

Opcje:
  -s, --tscale <N>       Przyspieszenie czasu symulacji (dodatnia liczba calkowita, np. 10, 100, 500)
  -p, --preset <nazwa>   Preset CMake z CMakePresets.json: debug | release (domyslnie: debug)
  -r, --release          Skrot dla --preset release
  -c, --clean            Usun katalog build/<preset> przed budowaniem
      --no-build         Pomin krok cmake configure/build (tylko uruchom)
  -h, --help             Pokaz te pomoc

Przyklady:
  ./run.sh
  ./run.sh -s 100
  ./run.sh --tscale 500 --release
  ./run.sh -c --tscale=50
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
        -s|--tscale)
            require_value "$1" "${2:-}"
            TSCALE="$2"
            shift 2
            ;;
        --tscale=*)
            TSCALE="${1#*=}"
            shift
            ;;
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
        -h|--help)
            usage
            exit 0
            ;;
        --)
            shift
            EXTRA_ARGS+=("$@")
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

if [[ -n "$TSCALE" && ! "$TSCALE" =~ ^[1-9][0-9]*$ ]]; then
    echo "Blad: --tscale musi byc dodatnia liczba calkowita (podano: '$TSCALE')." >&2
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

# Argumenty przekazywane do sortowni (gdy sortownia dostanie getopt_long, mozesz tu dopisywac kolejne flagi)
APP_ARGS=()
if [[ -n "$TSCALE" ]]; then
    APP_ARGS+=("$TSCALE")
fi
APP_ARGS+=("${EXTRA_ARGS[@]}")

echo "==> Uruchamiam: sortownia ${APP_ARGS[*]}"
cd "$BIN_DIR"
exec ./sortownia "${APP_ARGS[@]}"
