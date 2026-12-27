# TODO – Sortownia odpadów

Plan testów: [tests.md](tests.md)

## Zrobione

### Logger i komunikacja logów
- [x] Kolejki komunikatów POSIX (`include/ipc.h`, `src/common/ipc.c`): `mq_create`, `mq_destroy`, `mq_connect`, `mq_disconnect`, `mq_read`, `mq_write`, `mq_write_prio`.
- [x] Proces `logger` (`src/processes/logger.c`): blokujące `O_RDONLY`, zapis do `logs/YYYY-MM-DD_HH-MM-SS_sortownia_odpadow.log` z `fflush()`, obsługa `SIGTERM` (`sigaction` bez `SA_RESTART`), opróżnienie kolejki przed wyjściem.
- [x] Klient logów (`include/logger.h`, `src/common/logger_client.c`): `O_WRONLY | O_NONBLOCK`, `log_set_role()` / `log_get_role()`, kolorowanie ról na terminalu (`isatty`), czysty tekst w pliku `.log`, `pid=%d` z `getpid()`, funkcje `log_event()`, `log_stdout()` oraz kolorowe diagnostyki na `stderr`: `log_notice()`, `log_warn()`, `log_pwarn()`, `log_fatal()`, `log_pfatal()` (z zachowaniem `errno`; wszystkie `perror()` zastąpione przez `log_pwarn`/`log_pfatal`).
- [x] Przekazywanie nazwy kolejki przez `setenv("LOGGER_MQ", ...)` i czyszczenie w `sortownia.c` (`mq_destroy`).

### Czas symulacji, konfiguracja i uruchamianie
- [x] Moduł `sim_time` (`include/sim_time.h`, `src/common/sim_time.c`): struktura `SimTime`, `sim_time_export_env()`, `sim_time_init_from_env()` (ścisłe `strtol`/`strtoll`), `CLOCK_MONOTONIC`, skalowanie `1x`/`10x`/`100x`/`500x`, dzień i sekunda dnia (`D<dzien> HH:MM:SS`, `sim_current_day()`, `sim_sec_of_day()`), `sim_sleep_sec()` na `nanosleep()`.
- [x] Stałe i parametry symulacji w `include/config.h` (`S`, `M`, `P`, `K`, `M_belt`, `W`, `V`, `Ti`, `Tp_p4`, gotówka kierowcy, czasy `unload`/`sort`, limity `MAX_TRUCKS`, `SORTER_COUNT`, `HALL_MAX_TRUCKS`, `MAX_WASTE_UNIT_SIZE`).
- [x] Parser CLI (`include/cli.h`, `src/common/cli.c`), struktury `SimConfig` i `ChildPids` (`include/sortownia.h`), rozszerzony skrypt `run.sh` (`debug`/`release`, `-s`/`--tscale`, `--tp`, `--tk`, `-S`, `-M`, `-P`, `-K`, `-B`, `-W`, `-V`, `--unload-min/max`, `--sort-min/max`, `-c`/`--clean`, `--no-build`, symlink `logs/`).

### Model domeny i niskopoziomowe IPC
- [x] Typy odpadów (`include/types.h`, `src/common/types.c`): enum `wasteType` (`A`, `B`, `C`, `D`, `E`, `F1`, `F2`), `WasteItem` (`type`, `driver_pid`), `WasteSpec` (cennik w groszach, objętość `v`, masa `m`, flaga `hazardous`), `waste_get_spec()`.
- [x] Pamięć dzielona System V (`include/ipc.h`, `src/common/ipc.c`): `shm_struct`, `shm_create`, `shm_connect_id`, `shm_connect_key`, `shm_disconnect`, `shm_destroy`.
- [x] Semafory System V (`include/ipc.h`, `src/common/ipc.c`): `sem_struct`, `union semun`, `sem_create`, `sem_connect_id`, `sem_connect_key`, `sem_op`, `sem_down`, `sem_up`, `sem_setval`, `sem_destroy`.
- [x] Cykl życia taśmy (`include/belt.h`, `src/common/belt.c`): `BeltBuffer` (ring buffer z `WasteItem items[]`), `BeltHandle`, `belt_handle_reset`, `belt_create`, `belt_connect`, `belt_disconnect`, `belt_destroy`.
- [x] Nazwane tagi wszystkich `typedef struct` / `typedef enum` oraz angielskie docstringi Doxygen w nagłówkach.

---

## Kolejne kroki (od serca układu na zewnątrz)

### 1. Wymogi z wytycznych SO (`Projekty_SO_2026-2027_wytyczne_v01.pdf`)
- [ ] Sprawdzanie `getrlimit(RLIMIT_NPROC, &rl)` dla łącznej liczby procesów (`S + 8`) w `cli.c` / `sortownia.c` (pkt 4.1.b).
- [ ] Otwieranie pliku logu w `src/processes/logger.c` przez `open(..., O_WRONLY | O_CREAT | O_APPEND, 0600)` + `fdopen` (minimalne prawa `0600` z pkt 4.1.d oraz czytelny link pod `open`/`close` do pkt 5.2.a).

### 2. Model domeny (`include/types.h`)
- [ ] Struktura `DriverState` (`id`, `pid`, `cash_grosze`, `balance_grosze`, `last_midday_day`, `last_endday_day`, `contract_active`).

### 3. Warstwa IPC i taśmy (`belt.c`, `SharedState`, semafory hali, kolejka kasy)
- [ ] Dokończyć operacje w `src/common/belt.c`: `belt_push`, `belt_pop`, `belt_close` (obsługa limitów `K` i `M_belt` dla obu taśm, `waiting_producers`, `EINTR` przy sygnale 1, zamykanie po sygnale 3).
- [ ] Zaprojektować `SharedState` w pamięci dzielonej:
  - PID-y procesów (`logger`, `kasa`, `dyspozytor`, `P1`–`P3`, `P4`, śmieciarki),
  - ID zasobów IPC (lub przekazywanie przez `setenv()`),
  - flagi stanu (`end_of_day`, `p4_force_depart`, `p4_away`, licznik aktywnych śmieciarek),
  - tablica `DriverState` (stan rozliczeń/kontraktów kierowców).
- [ ] Semafory System V dla hali:
  - miejsca w hali (`3`),
  - stanowisko przy taśmie 1 (`1`),
  - mutex dla `SharedState` (jeśli potrzebny).
- [ ] Kolejka POSIX dla kasy: raporty odpadów z `P1`–`P3` oraz zapytania/odpowiedzi rozliczeniowe dla kierowców (lub osobny kanał na odpowiedź).
- [ ] Wydzielić wrappery domenowe (`hall_enter/leave`), żeby procesy w `src/processes/` nie dotykały surowych `semop()`.
- [ ] Pamiętać: brak `sim_sleep_sec()` pod zablokowanym semaforem; obsługa `EINTR` na blokujących operacjach IPC.

### 4. Serce symulacji (`src/processes/sortownia.c`)
- [ ] Obsługa `SIGINT` (`Ctrl+C`) i `SIGTERM` w `sortownia.c` **oraz** `SIGINT` = `SIG_IGN` w `logger.c` (i bezpieczne zamykanie dzieci przed `loggerem`).
- [ ] Wykrywanie przedwczesnej śmierci `loggera` (`waitpid(..., WNOHANG)` / `SIGCHLD`), żeby reszta procesów nie utknęła.
- [ ] Zastąpić tymczasowe `sleep(1)` prawidłową kolejnością startu/końca:
  - start: `logger` → `kasa` → `P1`–`P3` → `P4` → `smieciarka` × `S` → `dyspozytor`,
  - koniec: sygnał 3 → czekanie na śmieciarki → zamknięcie taśmy 1 → czekanie na `P1`–`P3` → zamknięcie taśmy 2 → czekanie na `P4` → czekanie na `kasa` → `SIGTERM` do `logger` → `mq_destroy` / `belt_destroy` / `shm_destroy` / `sem_destroy`.

### 5. Procesy robocze
- [ ] `src/processes/kasa.c` – odbieranie informacji o posortowanych odpadach, naliczanie salda wg cennika, rozliczenia 2x dziennie (`sim_current_day()` + `sim_sec_of_day()`), egzekwowanie długu i rozwiązywanie umów.
- [ ] `src/processes/pracownik.c` (`P1`–`P3`) – pobieranie z taśmy 1, wysyłanie do kasy, przerzucanie `F1`/`F2` na taśmę 2, zakończenie dopiero po posortowaniu wszystkich odpadów po sygnale 3.
- [ ] `src/processes/smieciarka.c` – losowy ładunek (`M`, `P`), losowa gotówka, kolejka do hali (max 3) i do taśmy 1 (max 1), rozliczenie w kasie, wyjazd na `Ti`, obsługa sygnału 1 (przerwanie rozładunku) i sygnału 3 (koniec pracy).
- [ ] `src/processes/pracownik_p4.c` – odbiór z taśmy 2, ładowanie ciężarówki do pełna (`W`, `V`), wywóz na `Tp` (brak odbioru z taśmy 2 w trasie), obsługa sygnału 2 (wyjazd z niepełną) i czystego zakończenia po sygnale 3.
- [ ] `src/processes/dyspozytor.c` – wysyłanie sygnałów 1, 2 i 3 (ręcznie z terminala lub wg scenariusza/zegara `Tk`).

### 6. Weryfikacja i testy
- [ ] Przejść testy z [tests.md](tests.md) (limity, bilans odpadów, rozliczenia, sygnały 1/2/3, `Ctrl+C`, brak wycieków IPC i zombie).
- [ ] Uruchomić przebieg testowy z `-fsanitize=address,undefined` oraz przy `--tscale 500`.

### 7. Raport PDF i oddanie (do 22 stycznia 2027)
- [ ] Raport PDF: założenia, ogólny opis kodu, pseudokody kluczowych algorytmów, napotkane problemy, elementy specjalne, opis i wyniki min. 4 testów funkcjonalnych (walidacja danych wejściowych nie liczy się jako test).
- [ ] Permalinki do kodu na publicznym GitHubie dla użytych funkcji systemowych (pliki, `fork`/`exec`/`waitpid`, sygnały, semafory, SHM, kolejki).
- [ ] Weryfikacja kompilacji i uruchomienia na `torus.uck.pk.edu.pl`.
- [ ] Prezentacja u prowadzącego + wysyłka paczki (PDF + źródła z GitHuba) na Deltę do 22.01.2027.

---

## Uwagi techniczne (przypomnienie)
- **Wielodniowość:** do logów, godzin pracy (`Tp..Tk`) i rozliczeń (2x dziennie) używać `sim_current_day()` i `sim_sec_of_day()` (`% 86400`).
- **Używać `sim_sleep_sec()` (`nanosleep`), nie `sleep()`** – przy `500x` np. 30 s czasu symulowanego to `60 ms` realnego czasu.
- **Nie robić `sim_sleep_sec()` wewnątrz sekcji krytycznej** (pod zablokowanym semaforem taśmy/hali).
- **Obsługa `EINTR`:** przerwać czekanie przy sygnale dyspozytora albo dospać w pętli z `rem` w `nanosleep(&req, &req)`.
- **Cleanup IPC:** globalne usuwanie (`mq_unlink`, `IPC_RMID`) robi wyłącznie proces `sortownia` po `waitpid()` na wszystkich dzieciach.
