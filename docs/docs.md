# Dokumentacja techniczna – Sortownia odpadów

Dokument opisuje architekturę projektu, odpowiedzialność poszczególnych modułów oraz mechanizm synchronizacji buforów cyklicznych (taśm 1 i 2) na semaforach System V.

Powiązane pliki:
- [wytyczne_clean.md](wytyczne_clean.md) – treść zadania,
- [TODO.md](TODO.md) – lista zadań i kolejność prac,
- [tests.md](tests.md) – plan testów.

---

## 1. Przegląd architektury

Projekt jest pisany w czystym **C11** (`-std=c11 -Wall -Wextra -Wpedantic -Wshadow`, `_POSIX_C_SOURCE=200809L`, `_XOPEN_SOURCE=700`) i budowany przez CMake (`CMakeLists.txt`, presety `debug` i `release` w `CMakePresets.json`).

```text
.
├── CMakeLists.txt       # biblioteka statyczna `common` + osobna binarka dla każdego src/processes/*.c
├── CMakePresets.json    # presety debug i release (build/debug, build/release)
├── run.sh               # wrapper: konfiguracja CMake, build i uruchomienie `sortownia` z flagami
├── docs/                # wytyczne, TODO, plan testów i niniejsza dokumentacja
├── include/             # publiczne pliki nagłówkowe (.h)
├── logs/                # raporty z przebiegu symulacji (*.log)
└── src/
    ├── common/          # moduły współdzielone (bez main()), linkowane jako libcommon.a
    └── processes/       # osobne programy (każdy plik ma main() -> build/<preset>/bin/<nazwa>)
```

### Zasada własności zasobów IPC
- **Proces nadrzędny (`sortownia`)** tworzy wszystkie globalne zasoby IPC (kolejkę `LOGGER_MQ`, segmenty SHM, zestawy semaforów SysV), przekazuje ich identyfikatory/nazwy przez `setenv()` przed `fork()`/`execv()`, czeka na zakończenie wszystkich dzieci (`waitpid`) i na samym końcu usuwa zasoby (`mq_unlink`, `IPC_RMID`).
- **Procesy potomne** wyłącznie się podłączają (`*_connect`) i odłączają (`mq_disconnect`, `shm_disconnect`) — **nie** usuwają globalnych zasobów z jądra.

---

## 2. Moduły wspólne (`include/` + `src/common/`)

| Moduł | Pliki | Odpowiedzialność |
| :--- | :--- | :--- |
| **Konfiguracja** | [config.h](../include/config.h) | Stałe i wartości domyślne symulacji: `Tp`, `Tk`, skala czasu, `S`, `M` (śmieciarka), `P`, `K`, `M_belt` (taśma 1), `W`, `V` (ciężarówka `P4`), czasy `Ti` / `Tp_p4` / `unload` / `sort`, gotówka kierowcy, limity (`MAX_TRUCKS`, `SORTER_COUNT`, `HALL_MAX_TRUCKS`, `MAX_WASTE_UNIT_SIZE`), `MAX_MSG_SIZE`, `MAX_MSG_COUNT`, `MQ_NAME_LEN`, `LOG_PATH`. |
| **Kody błędów** | [errors.h](../include/errors.h) | Enum `ErrCode` używany jako kody wyjścia procesów (`ERR_OK`, `ERR_MSQCREATE`, `ERR_MSQCONNECT`, `ERR_ENV_CHANGE`, `ERR_LOGGER_EXEC`, `ERR_NOENV`, `ERR_LOG_OPEN`, `ERR_SIGNAL`, `ERR_INVALID_ARG`). |
| **Typy odpadów** | [types.h](../include/types.h), [types.c](../src/common/types.c) | Enum `wasteType` (`A`–`E`, `F1`, `F2`), struktury `WasteItem` (`type`, `driver_id`) i `WasteSpec` (nazwa, objętość `v`, masa `m`, cena w groszach, flaga `hazardous`), tabela cennika i `waste_get_spec()` (jedno źródło prawdy). *(Planowane: `DriverState` dla rozliczeń w kasie.)* |
| **Niskopoziomowe IPC** | [ipc.h](../include/ipc.h), [ipc.c](../src/common/ipc.c) | Wrappery systemowe bez logiki biznesowej i bez `exit()`:<br>• **Kolejki POSIX (`mq_struct`):** `mq_create`, `mq_destroy`, `mq_connect`, `mq_disconnect`, `mq_read`, `mq_write` (FIFO prio `0`), `mq_write_prio`.<br>• **Pamięć dzielona SysV (`shm_struct`):** `shm_create` (z `memset(0)` i `IPC_EXCL` dla `key != IPC_PRIVATE`), `shm_connect_id` (`IPC_STAT` przed `shmat`), `shm_connect_key`, `shm_disconnect`, `shm_destroy`.<br>• **Semafory SysV (`sem_struct`):** `sem_create` (`0600`, `IPC_EXCL` dla `key != IPC_PRIVATE`), `sem_connect_id`, `sem_connect_key`, `sem_op`, `sem_down`, `sem_up`, `sem_setval` (przez `union semun`), `sem_destroy`.<br>Spójna obsługa `errno` oraz logowanie błędów przez `log_pwarn()` (z wyciszeniem `EINTR` i `EAGAIN` w `mq_read`, `mq_write_prio` i `sem_op`). |
| **Taśmy (ring buffer)** | [belt.h](../include/belt.h), [belt.c](../src/common/belt.c) | Struktura `BeltBuffer` (bufor cykliczny w pamięci dzielonej z flexible array member `WasteItem items[]`), uchwyt `BeltHandle` (`shm_struct`, `sem_struct`, `BeltBuffer *`), indeksy semaforów `BeltSemIndex` oraz `belt_handle_reset()`. Docelowo obsługuje **dwie osobne instancje** taśm (taśma 1 i taśma 2), obie z tymi samymi limitami `K` i `M_belt`. *(W trakcie implementacji: `belt_create`, `belt_connect`, `belt_disconnect`, `belt_destroy`, `belt_push`, `belt_pop`, `belt_close`.)* |
| **Czas symulacji** | [sim_time.h](../include/sim_time.h), [sim_time.c](../src/common/sim_time.c) | Struktura `SimTime` (`real_start_ns`, `time_scale`, `start_hour`), wspólny zegar oparty na `CLOCK_MONOTONIC` bez procesu-zegara (eksport/import przez `SIM_START_NS`, `SIM_SCALE`, `SIM_START_HOUR`). Zapewnia `sim_now_sec()`, `sim_format_time()` (`D<dzień> HH:MM:SS`), `sim_current_day()`, `sim_sec_of_day()` oraz `sim_sleep_sec()` na `nanosleep()`. |
| **Klient logów** | [logger.h](../include/logger.h), [logger_client.c](../src/common/logger_client.c) | Enum `LogRole` i `log_set_role()` (wywoływane raz na początku `main()`, dzięki czemu moduły z `src/common/` logują rolę wywołującego procesu).<br>• `log_event()` — kolor na `stdout` + czysty tekst do `LOGGER_MQ` (`O_WRONLY \| O_NONBLOCK`).<br>• `log_stdout()` — tylko kolorowy `stdout`.<br>• `log_notice()`, `log_warn()`, `log_pwarn()`, `log_fatal()`, `log_pfatal()` — diagnostyka i błędy na `stderr` (z zachowaniem `errno`; warianty `p*` dopisują `: <strerror(errno)>`).<br>Kolory ANSI wyłączają się automatycznie, gdy wyjście nie jest terminalem (`isatty()`). |
| **Procesy** | [process.h](../include/process.h), [process.c](../src/common/process.c) | `spawn_process(path, argv)` — `fork()` + `execv()` + `_exit(127)` przy błędzie. |
| **CLI i konfiguracja** | [cli.h](../include/cli.h), [cli.c](../src/common/cli.c) | Parsowanie (`--opt val`, `--opt=val`, krótkie flagi) i ścisła walidacja (`strtol`, `Tk > Tp`, `>= 6`, `K * 6 > M_belt`, `0 <= min <= max`) do struktury `SimConfig`. |
| **Nagłówek sortowni** | [sortownia.h](../include/sortownia.h) | Struktury `SimConfig` (parametry uruchomieniowe) oraz `ChildPids` (PID-y wszystkich procesów potomnych symulacji). |

---

## 3. Procesy (`src/processes/`)

### Zaimplementowane
- **`sortownia`** ([sortownia.c](../src/processes/sortownia.c)) — proces główny: parsuje argumenty CLI, inicjalizuje i eksportuje `SimTime`, tworzy `LOGGER_MQ`, uruchamia procesy potomne (obecnie `logger`), zbiera je przez `waitpid()` i sprząta zasoby IPC.
- **`logger`** ([logger.c](../src/processes/logger.c)) — osobny proces odbierający logi z `LOGGER_MQ` w trybie blokującym (`O_RDONLY`, 0% CPU w bezczynności). Zapisuje czysty tekst do `logs/YYYY-MM-DD_HH-MM-SS_sortownia_odpadow.log` z `fflush()` po każdej linii. Reaguje na `SIGTERM` (`sigaction` bez `SA_RESTART`), po czym przełącza kolejkę na `O_NONBLOCK` i opróżnia pozostałe wpisy przed `fclose()`.

### Planowane
- **`kasa.c`** — odbieranie informacji o posortowanych odpadach od `P1`–`P3`, naliczanie salda wg cennika, rozliczenia 2 razy dziennie (środek i koniec dnia), egzekwowanie długu i rozwiązywanie umów.
- **`pracownik.c`** (`P1`, `P2`, `P3`) — zdejmowanie odpadów z taśmy 1, raportowanie do kasy, odkładanie `F1`/`F2` na taśmę 2; kończą po opróżnieniu taśmy 1 po sygnale 3.
- **`pracownik_p4.c`** (`P4`) — odbiór `F1`/`F2` z taśmy 2, ładowanie ciężarówki do pełna (`W`, `V`), wywóz na losowy czas `Tp` (brak odbioru z taśmy 2 w trasie), obsługa sygnału 2.
- **`smieciarka.c`** (`S` instancji) — losowy ładunek (`M`, `P`) i gotówka, kolejka do hali (max 3) i taśmy 1 (max 1), rozliczenie w kasie, powrót po `Ti`, obsługa sygnałów 1 i 3.
- **`dyspozytor.c`** — wysyłanie sygnałów 1, 2 i 3.

---

## 4. Synchronizacja taśm (`BeltBuffer` i semafory System V)

Obie taśmy używają tej samej struktury bufora cyklicznego `BeltBuffer` w pamięci dzielonej (osobny segment SHM i osobny zestaw 3 semaforów dla każdej taśmy).

### Wartości początkowe semaforów w `belt_create()`

| Semafor | Indeks | Wartość startowa | Znaczenie |
| :--- | :---: | :---: | :--- |
| `BELT_SEM_MUTEX` | `0` | **`1`** | Wyłączny dostęp do pól `BeltBuffer` (`head`, `tail`, `count`, `curr_vol`, `curr_mass`, `waiting_producers`, `closed`, `items[]`). |
| `BELT_SEM_ITEMS` | `1` | **`0`** | Liczba odpadów gotowych do zdjęcia przez konsumentów (`P1`–`P3` lub `P4`). |
| `BELT_SEM_SPACE` | `2` | **`0`** | „Dzwonek do budzenia” dla producentów czekających na zwolnienie miejsca, objętości `K` lub masy `M_belt`. |

### Dlaczego `BELT_SEM_SPACE` startuje od `0`, a nie od `capacity`?

W klasycznym problemie producenta–konsumenta jest tylko jeden limit (liczba slotów), więc semafor `EMPTY` startuje od `capacity`.

Tutaj mamy **dwa limity naraz** (`curr_vol + spec->v <= max_vol` oraz `curr_mass + spec->m <= max_mass`) plus `count < capacity`. Dlatego:
- **Producent nie robi `sem_down(BELT_SEM_SPACE)` przed próbą wrzucenia** — najpierw zajmuje `BELT_SEM_MUTEX` i sprawdza warunek `belt_can_push()`.
- Dopiero gdy odpad się **nie mieści**, producent robi `waiting_producers++`, zwalnia `BELT_SEM_MUTEX` i zasypia na `sem_down(BELT_SEM_SPACE)` — ponieważ semafor ma wartość `0`, natychmiast przechodzi w stan uśpienia (0% CPU).
- Gdy konsument zdejmie odpad pod `BELT_SEM_MUTEX` i widzi **`waiting_producers > 0`**, robi `waiting_producers--` oraz **`sem_up(BELT_SEM_SPACE)`** (`0 → 1`), budząc producenta, aby ponownie sprawdził `belt_can_push()`.

### Po co licznik `waiting_producers`?
Bez niego konsument robiłby `sem_up(BELT_SEM_SPACE)` po każdym zdjętym odpadzie — nawet gdy nikt nie czeka. Wartość semafora urosłaby np. do `500` i później zapełniona taśma spowodowałaby 500 bezużytecznych obrotów *busy waiting* zamiast uśpienia producenta. Licznik gwarantuje, że `BELT_SEM_SPACE` budzi dokładnie tyle procesów, ile faktycznie śpi.

### Przebieg operacji
- **`push` (producent):**
  1. `sem_down(MUTEX)` (ponawiane przy `EINTR`).
  2. Jeśli `belt_can_push()` zwraca `true` → zapis w `items[tail]`, aktualizacja `tail`, `count`, `curr_vol`, `curr_mass`, `sem_up(MUTEX)`, `sem_up(ITEMS)`, koniec.
  3. Jeśli się nie mieści → `waiting_producers++`, `sem_up(MUTEX)`, `sem_down(SPACE)`.
     - Jeśli `sem_down(SPACE)` zostanie przerwane sygnałem (`EINTR`, np. **sygnał 1** na śmieciarce) → pod `MUTEX` zrobić `if (waiting_producers > 0) waiting_producers--;`, zwolnić `MUTEX` i zwrócić `-1` z `errno = EINTR`.
     - W przeciwnym razie wrócić do kroku 1 i sprawdzić `belt_can_push()` ponownie (nawet jeśli konsument zdążył zrobić `sem_up(SPACE)` między `sem_up(MUTEX)` a `sem_down(SPACE)`, żeton `1` nie ginie — brak *lost wakeup*).
- **`pop` (konsument):**
  1. `sem_down(ITEMS)`.
  2. `sem_down(MUTEX)`.
  3. Jeśli `count == 0 && closed` → `sem_up(MUTEX)`, zwrócić `0` (koniec pracy).
  4. Odczyt z `items[head]`, aktualizacja `head`, `count`, `curr_vol`, `curr_mass`.
  5. Jeśli `waiting_producers > 0` → `waiting_producers--`, `sem_up(SPACE)`.
  6. `sem_up(MUTEX)`, zwrócić `1`.

### 3 zasady zapobiegające deadlockowi
1. **Każdy typ odpadu mieści się na pustej taśmie:** `K >= 6`, `M_belt >= 6`, `capacity >= 1` (wymuszone walidacją w `cli.c`).
2. **Brak zagnieżdżonych locków:** nigdy nie trzymać `MUTEX` taśmy 1 i taśmy 2 jednocześnie (`P1`–`P3` zdejmują z taśmy 1, oddają lock, sortują z `sim_sleep_sec()`, dopiero potem wrzucają na taśmę 2).
3. **Kaskadowe zamykanie po sygnale 3:** kończą **śmieciarki** → zamykamy taśmę 1 (`closed = true` + `sem_up(ITEMS)` dla `P1`–`P3`) → kończą **`P1`–`P3`** → zamykamy taśmę 2 (`closed = true` + `sem_up(ITEMS)` dla `P4`) → kończy **`P4`**.

---

## 5. Komunikacja i synchronizacja z kasą (`KasaHandle`)

Proces `kasa` komunikuje się z resztą symulacji przez dwa zasoby IPC zebrane w `KasaHandle` ([kasa.h](../include/kasa.h), [kasa_ipc.c](../src/common/kasa_ipc.c)):
- **Kolejka POSIX `/sortownia_kasa_<PID>`** o rozmiarze komunikatu `sizeof(KasaMsg)` — przyjmuje binarne wiadomości `KASA_MSG_WASTE_REPORT` (od `P1`–`P3`), `KASA_MSG_SETTLE_REQ` (od śmieciarek) oraz `KASA_MSG_SHUTDOWN` (od `sortownia`).
- **Jeden zestaw `S` semaforów System V (`settle_sem`)** — po jednym semaforze o indeksie `driver_id` (`0 .. S - 1`), zainicjalizowanym na `0` (operacje z flagą `0`, bez `SEM_UNDO`).

### Dlaczego osobny semafor per kierowca (1 zestaw o rozmiarze `S`)?
- **Brak błędnego wybudzenia (vs 1 wspólny semafor):** w hali wyładowczej mogą jednocześnie przebywać do 3 śmieciarki. Gdyby dwie z nich wysłały `KASA_MSG_SETTLE_REQ` i czekały na jednym wspólnym semaforze odpowiedzi, `sem_up()` po rozliczeniu kierowcy A mogłoby wybudzić kierowcę B, zanim `kasa` zdąży rozliczyć jego saldo. Osobny indeks `driver_id` gwarantuje, że `kasa_notify_settled(handle, driver_id)` budzi wyłącznie właściwego kierowcę.
- **Brak problemu z limitem kolejek (vs osobna kolejka odpowiedzi POSIX per kierowca):** limit `/proc/sys/fs/mqueue/queues_max` w Linuksie często wynosi `256`, więc dla większego `S` zabrakłoby kolejek. Zestaw semaforów System V zajmuje w jądrze zawsze tylko **1 identyfikator IPC** (`1` wpis w `ipcs -s`), a limit semaforów w jednym zestawie (`SEMMSL`) to typowo `32000` (przy naszym `MAX_TRUCKS = 4096`).
- **Brak *busy waiting* i zbędnej serializacji (vs dodatkowy mutex „okienka kasy”):** kierowca wysyła `KASA_MSG_SETTLE_REQ` do kolejki i natychmiast zasypia na `sem_down(&settle_sem, driver_id, 0)` (0% CPU), bez konieczności blokowania innych kierowców przed wysłaniem własnego żądania do kolejki.

---

## 6. Strumienie wyjścia i uruchamianie

- **`logs/*.log`** — czysty raport z przebiegu symulacji (bez kodów ANSI), zapisywany wyłącznie przez `log_event()`.
- **`stdout`** — kolorowany podgląd zdarzeń i komunikatów `log_stdout()` (wyciszalny przez `>/dev/null`).
- **`stderr`** — wyłącznie diagnostyka i błędy (`log_notice`, `log_warn`, `log_pwarn`, `log_fatal`, `log_pfatal`), przekierowywalne osobno przez `2> err.txt`.

Przykłady uruchomienia (szczegóły: `./run.sh --help`):
```bash
./run.sh                        # preset debug, skala 1x
./run.sh -s 100                 # skala 100x
./run.sh -s 500 --release       # preset release, skala 500x
./run.sh -s 500 >/dev/null      # bez logów zdarzeń na ekranie (błędy i raport w logs/ nadal działają)
./run.sh -s 500 2> err.txt      # błędy i ostrzeżenia zapisane do osobnego pliku
```
