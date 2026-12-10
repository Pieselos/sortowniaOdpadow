# Sortownia odpadów (Systemy Operacyjne – Temat 7)

Wieloprocesowa symulacja działania sortowni odpadów napisana w języku C (C11) z wykorzystaniem mechanizmów IPC systemu POSIX/Linux (kolejki komunikatów, semafory, pamięć dzielona, sygnały).

Pełna treść zadania znajduje się w [docs/wytyczne_clean.md](docs/wytyczne_clean.md).

## Struktura projektu

- `include/` — wspólne pliki nagłówkowe (`config.h`, `errors.h`, `ipc.h`, `process.h`, …)
- `src/common/` — wspólne moduły kompilowane do biblioteki statycznej `common`
- `src/processes/` — osobne pliki wykonywalne procesów symulacji (`sortownia`, `logger`, …)
- `docs/` — wytyczne i dokumentacja zadania
- `CMakeLists.txt`, `CMakePresets.json` — konfiguracja budowania

## Wymagania

- Linux lub WSL2
- `gcc` (C11) oraz `cmake` (zalecane `>= 3.20` dla presetów)

> **Uwaga dotycząca kolejek POSIX (`mqueue`):** domyślny limit jądra `fs.mqueue.msg_max` w Linuksie wynosi `10`. Jeśli `MAX_MSG_COUNT` w `include/config.h` jest większe niż `10`, przed uruchomieniem należy zwiększyć limit systemowy (np. `sudo sysctl -w fs.mqueue.msg_max=100`) lub obniżyć `MAX_MSG_COUNT` do `10`.

## Budowanie i uruchamianie

Konfiguracja (jednorazowo):
```bash
cmake --preset debug
```

Kompilacja i uruchomienie z głównego katalogu projektu:
```bash
cmake --build --preset debug && (cd build/debug/bin && ./sortownia)
```

Wersja `release`:
```bash
cmake --preset release && cmake --build --preset release
```

Pliki wykonywalne trafiają do `build/<preset>/bin/`.
