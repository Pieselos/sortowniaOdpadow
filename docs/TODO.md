# TODO – Sortownia odpadów

Plan testów: [tests.md](tests.md)

## Zrobione

### Logger i komunikacja logów
- [x] Kolejki komunikatów POSIX (`include/ipc.h`, `src/common/ipc.c`): `mq_create`, `mq_destroy`, `mq_connect`, `mq_disconnect`, `mq_read`, `mq_write`, `mq_write_prio`.
- [x] Proces `logger` (`src/processes/logger.c`): blokujące `O_RDONLY`, zapis do `logs/YYYY-MM-DD_HH-MM-SS_sortownia_odpadow.log` z `fflush()`, obsługa `SIGTERM` (`sigaction` bez `SA_RESTART`), opróżnienie kolejki przed wyjściem.
- [x] Klient logów (`include/logger.h`, `src/common/logger_client.c`): `O_WRONLY | O_NONBLOCK`, kolorowanie ról na terminalu (`isatty`), czysty tekst w pliku `.log`, `pid=%d` z `getpid()`, funkcje `log_event()` (stdout + kolejka) i `log_stdout()` (tylko stdout).
- [x] Przekazywanie nazwy kolejki przez `setenv("LOGGER_MQ", ...)` i czyszczenie w `sortownia.c` (`mq_destroy`).

### Czas symulacji i uruchamianie
- [x] Moduł `sim_time` (`include/sim_time.h`, `src/common/sim_time.c`): `CLOCK_MONOTONIC`, skalowanie `1x`/`10x`/`100x`/`500x`, dzień i sekunda dnia (`D<dzien> HH:MM:SS`, `sim_current_day()`, `sim_sec_of_day()`), `sim_sleep_sec()` na `nanosleep()`.
- [x] Skrypt `run.sh`: budowanie przez `CMakePresets.json` (`debug`/`release`), `-s`/`--tscale`, `-c`/`--clean`, `--no-build`, symlink `logs/`.

---

## Kolejne kroki (od serca układu na zewnątrz)

### 1. Model domeny i konfiguracja (`include/config.h`, `include/types.h`, `src/common/types.c`)
- [ ] Stałe parametrów: `S`, `M` (śmieciarka), `P`, `K`, `M_belt` (taśma 1, pilnować `K * 6 > M_belt`), `W`, `V`, `Ti` (min/max), `Tp_p4` (min/max), gotówka początkowa kierowcy.
- [ ] Enum `WasteType` (`A`, `B`, `C`, `D`, `E`, `F1`, `F2`) + tabela `WasteSpec` (objętość, masa, cena **w groszach**, flaga `hazardous`).
- [ ] Struktury `WasteItem` (`type`, `driver_id`) i `DriverState` (`driver_id`, `pid`, `cash_grosze`, `balance_grosze`, `settlements_done`, `contract_active`).

### 2. Warstwa IPC: pamięć dzielona + semafory System V (`ipc.c` lub `shm.c` / `sem.c`)
- [ ] **Dwa osobne bufory cykliczne (ring buffer)** w pamięci dzielonej (osobny dla taśmy 1 i osobny dla taśmy 2), oparte na **tym samym kodzie/strukturze** (`head`, `tail`, `count`, `curr_vol`, `curr_mass`, `max_vol`, `max_mass`):
  - **taśma 1:** sprawdzanie obu limitów `K` (objętość) i `M` (masa),
  - **taśma 2:** ten sam kod, tylko bez limitów objętości/masy (np. `max_vol = 0`, `max_mass = 0` wyłącza sprawdzanie).
- [ ] Zaprojektować `SharedState` w pamięci dzielonej:
  - ring buffer taśmy 1 + ring buffer taśmy 2,
  - PID-y procesów (`logger`, `kasa`, `dyspozytor`, `P1`–`P3`, `P4`, śmieciarki),
  - flagi stanu (`end_of_day`, `p4_force_depart`, `p4_away`, licznik aktywnych śmieciarek),
  - stan rozliczeń/kontraktów kierowców.
- [ ] Zaprojektować semafory System V:
  - miejsca w hali (`3`),
  - stanowisko przy taśmie 1 (`1`),
  - mutex taśmy 1 + mechanizm oczekiwania na limity `K` i `M` (bez busy waiting),
  - mutex taśmy 2 + mechanizm budzenia `P4` / `P1`–`P3`.
- [ ] Kolejka POSIX dla kasy: raporty odpadów z `P1`–`P3` oraz zapytania/odpowiedzi rozliczeniowe dla kierowców (lub osobny kanał na odpowiedź).
- [ ] Wydzielić wrappery domenowe (`hall_enter/leave`, `belt1_push/pop`, `belt2_push/pop`), żeby procesy w `src/processes/` nie dotykały surowych `semop()`.
- [ ] Pamiętać: brak `sim_sleep_sec()` pod zablokowanym semaforem; obsługa `EINTR` na blokujących operacjach IPC.

### 3. Serce symulacji (`src/processes/sortownia.c` + `run.sh`)
- [ ] Obsługa `SIGINT` (`Ctrl+C`) i `SIGTERM` w `sortownia.c` **oraz** `SIGINT` = `SIG_IGN` w `logger.c` (i bezpieczne zamykanie dzieci przed `loggerem`).
- [ ] Wykrywanie przedwczesnej śmierci `loggera` (`waitpid(..., WNOHANG)` / `SIGCHLD`), żeby reszta procesów nie utknęła.
- [ ] Zastąpić tymczasowe `sleep(1)` prawidłową kolejnością startu/końca:
  - start: `logger` → `kasa` → `P1`–`P3` → `P4` → `smieciarka` × `S` → `dyspozytor`,
  - koniec: sygnał 3 → czekanie na śmieciarki → czekanie na `P1`–`P3` i `P4` → czekanie na `kasa` → `SIGTERM` do `logger` → `mq_destroy` / `IPC_RMID`.
- [ ] Parser argumentów CLI (`getopt_long`) w `sortownia.c` i odpowiadające flagi w `run.sh` (`-s`/`--tscale`, `-S`, `-M`, `-P`, `-K`, `-W`, `-V`, `--tp`, `--tk`).

### 4. Procesy robocze
- [ ] `src/processes/kasa.c` – odbieranie informacji o posortowanych odpadach, naliczanie salda wg cennika, rozliczenia 2x dziennie (`sim_current_day()` + `sim_sec_of_day()`), egzekwowanie długu i rozwiązywanie umów.
- [ ] `src/processes/pracownik.c` (`P1`–`P3`) – pobieranie z taśmy 1, wysyłanie do kasy, przerzucanie `F1`/`F2` na taśmę 2, zakończenie dopiero po posortowaniu wszystkich odpadów po sygnale 3.
- [ ] `src/processes/smieciarka.c` – losowy ładunek (`M`, `P`), losowa gotówka, kolejka do hali (max 3) i do taśmy 1 (max 1), rozliczenie w kasie, wyjazd na `Ti`, obsługa sygnału 1 (przerwanie rozładunku) i sygnału 3 (koniec pracy).
- [ ] `src/processes/pracownik_p4.c` – odbiór z taśmy 2, ładowanie ciężarówki do pełna (`W`, `V`), wywóz na `Tp` (brak odbioru z taśmy 2 w trasie), obsługa sygnału 2 (wyjazd z niepełną) i czystego zakończenia po sygnale 3.
- [ ] `src/processes/dyspozytor.c` – wysyłanie sygnałów 1, 2 i 3 (ręcznie z terminala lub wg scenariusza/zegara `Tk`).

### 5. Weryfikacja i testy
- [ ] Przejść testy z [tests.md](tests.md) (limity, bilans odpadów, rozliczenia, sygnały 1/2/3, `Ctrl+C`, brak wycieków IPC i zombie).
- [ ] Uruchomić przebieg testowy z `-fsanitize=address,undefined` oraz przy `--tscale 500`.

---

## Uwagi techniczne (przypomnienie)
- **Wielodniowość:** do logów, godzin pracy (`Tp..Tk`) i rozliczeń (2x dziennie) używać `sim_current_day()` i `sim_sec_of_day()` (`% 86400`).
- **Używać `sim_sleep_sec()` (`nanosleep`), nie `sleep()`** – przy `500x` np. 30 s czasu symulowanego to `60 ms` realnego czasu.
- **Nie robić `sim_sleep_sec()` wewnątrz sekcji krytycznej** (pod zablokowanym semaforem taśmy/hali).
- **Obsługa `EINTR`:** przerwać czekanie przy sygnale dyspozytora albo dospać w pętli z `rem` w `nanosleep(&req, &req)`.
- **Cleanup IPC:** globalne usuwanie (`mq_unlink`, `IPC_RMID`) robi wyłącznie proces `sortownia` po `waitpid()` na wszystkich dzieciach.
