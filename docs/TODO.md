# TODO – Sortownia odpadów

## Przyspieszany zegar symulacji (`1x`, `10x`, `100x`, `500x`, ...)

Symulacja działa w czasie rzeczywistym, ale z możliwością skalowania prędkości upływu czasu we wszystkich procesach naraz.

### Założenia
- Na starcie procesu głównego (`sortownia`) pobieramy czas bazowy z `clock_gettime(CLOCK_MONOTONIC, &ts)` i przeliczamy na nanosekundy (`real_start_ns`).
- Przekazujemy do procesów potomnych przez `setenv()` przed `fork()`/`exec()`:
  - `SIM_START_NS` – czas rzeczywisty startu symulacji w nanosekundach,
  - `SIM_SCALE` – mnożnik przyspieszenia (np. `1`, `10`, `100`, `500`; np. z argumentu CLI `./sortownia 500`),
  - `SIM_START_HOUR` – godzina otwarcia `Tp` (np. `6`).
- Aktualny czas symulacji (w sekundach od północy):
  ```text
  sim_now_sec = Tp * 3600 + ((real_now_ns - real_start_ns) * time_scale) / 1e9
  ```
- Każdy proces inicjalizuje moduł czasu raz po starcie i używa:
  - `sim_now_sec()` / `sim_format_time()` – do sprawdzania pory dnia (środek dnia, `Tk`) oraz formatowania czasu `HH:MM:SS` w loggerze,
  - `sim_sleep_sec()` (oparte na `nanosleep()`, nie na `sleep()`) – do skalowanego czekania (`Ti` śmieciarek, `Tp` pracownika `P4`, czas rozładunku/sortowania).

### Szkic modułu (`include/sim_time.h`, `src/common/sim_time.c`)

```c
#include <time.h>
#include <stdint.h>
#include <stdio.h>
#include <errno.h>

static int64_t g_real_start_ns = 0;
static int     g_time_scale    = 1;
static long    g_sim_start_sec = 6 * 3600; /* Tp */

static int64_t now_monotonic_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}

void sim_time_init(int64_t real_start_ns, int time_scale, int start_hour) {
    g_real_start_ns = real_start_ns;
    g_time_scale    = (time_scale > 0) ? time_scale : 1;
    g_sim_start_sec = (long)start_hour * 3600L;
}

double sim_now_sec(void) {
    int64_t elapsed_real_ns = now_monotonic_ns() - g_real_start_ns;
    double elapsed_sim_sec = ((double)elapsed_real_ns * g_time_scale) / 1e9;
    return (double)g_sim_start_sec + elapsed_sim_sec;
}

void sim_format_time(char *buf, size_t size) {
    long total = (long)sim_now_sec();
    int day = (int)(total / 86400) + 1;
    int h   = (int)((total / 3600) % 24);
    int m   = (int)((total % 3600) / 60);
    int s   = (int)(total % 60);
    snprintf(buf, size, "D%d %02d:%02d:%02d", day, h, m, s);
}

int sim_current_day(void) {
    return (int)((long)sim_now_sec() / 86400) + 1;
}

long sim_sec_of_day(void) {
    return (long)sim_now_sec() % 86400;
}

int sim_sleep_sec(double sim_seconds) {
    if (sim_seconds <= 0.0) {
        return 0;
    }
    int64_t real_ns = (int64_t)((sim_seconds * 1e9) / g_time_scale);
    struct timespec req = {
        .tv_sec  = real_ns / 1000000000LL,
        .tv_nsec = real_ns % 1000000000LL
    };
    return nanosleep(&req, NULL); /* przy sygnale zwraca -1 i errno == EINTR */
}
```

### Uwagi przy implementacji
- **Wielodniowość:** do logów, godzin pracy (`Tp..Tk`) i rozliczeń (2x dziennie) używać `sim_current_day()` oraz `sim_sec_of_day()` (`% 86400`), zamiast porównywać surowy `sim_now_sec()` z `Tk * 3600`.
- **Używać `nanosleep()`, nie `sleep()`** – przy `500x` np. 30 s czasu symulowanego to `60 ms` czasu rzeczywistego (`sleep()` obciąłby to do `0` lub `1 s`).
- **Nie robić `sim_sleep_sec()` wewnątrz sekcji krytycznej** (pod zablokowanym semaforem taśmy/hali).
- **Obsługa `EINTR`:** jeśli `sim_sleep_sec()` ma być przerwane przez sygnał dyspozytora, sprawdzamy zwrot `-1` i `errno == EINTR`; jeśli ma dospać do końca mimo sygnałów, używamy pętli z `rem` w `nanosleep(&req, &req)`.

---

## Kolejki komunikatów POSIX (`include/ipc.h`, `src/common/ipc.c`)

- [ ] Poprawić zduplikowaną deklarację `mq_read` w `include/ipc.h` i dodać `mq_write`.
- [ ] W `src/common/ipc.c` uprościć `mq_write()`, żeby wywoływało `mq_write_prio(mq, buffer, 0)` zamiast duplikować kod (plus poprawić literówki `recieve` → `receive`, `sent` → `send`).
- [ ] Dodać funkcję otwierania istniejącej kolejki (np. `mq_open_existing(const char *name, int flags)` bez `O_CREAT`) oraz zamykania po stronie dziecka (`mq_close_only`, bez `mq_unlink`):
  - `logger` otwiera kolejkę blokująco (`O_RDONLY`),
  - procesy robocze otwierają z `O_WRONLY | O_NONBLOCK`, żeby logowanie nigdy nie zatrzymało symulacji (`EAGAIN` przy pełnej kolejce).
- [ ] W procesie `sortownia` przekazać nazwę kolejki przez `setenv("LOGGER_MQ", ...)` przed `fork()`/`exec()`, a na końcu posprzątać przez `mq_destroy()`.
