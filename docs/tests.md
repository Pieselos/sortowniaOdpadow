# Propozycje testów – Sortownia odpadów
# Do zweryfikowania 
Dokument opisuje zestaw testów funkcjonalnych, brzegowych i obciążeniowych weryfikujących wymagania z [wytyczne_clean.md](wytyczne_clean.md).

## Checklista po każdym teście

Po zakończeniu przebiegu sprawdź:
- [ ] **Brak wiszących zasobów IPC:** `ls /dev/mqueue` nie zawiera starych kolejek `sortownia_*`, a `ipcs -m -s` nie zawiera segmentów/semaforów pozostałych po symulacji.
- [ ] **Brak procesów zombie / osieroconych:** `ps aux | grep -E "sortownia|logger|dyspozytor|kasa|pracownik|smieciarka"`.
- [ ] **Bilans odpadów (spójność logów):**
  - liczba odpadów zrzuconych na taśmę 1 = liczba odpadów posortowanych przez `P1`–`P3` = liczba pozycji zarejestrowanych przez `kasa` (dla normalnego zamknięcia sygnałem 3),
  - liczba odpadów `F1` + `F2` odłożonych przez `P1`–`P3` = liczba odpadów odebranych z taśmy 2 i wywiezionych przez `P4`.
- [ ] **Brak błędów w `stderr`:** brak `perror`, `Invalid argument`, `Permission denied`, segfaultów.
- [ ] **Poprawny plik logu w `logs/`:** czysty tekst (bez kodów ANSI `\033[`), spójna kolejność i sensowne znaczniki `D<dzien> HH:MM:SS`.

---

## 1. Infrastruktura (logger, zegar, shutdown)

### T1.1 – Skalowanie czasu (`1x`, `100x`, `500x`)
- **Cel:** potwierdzić, że wszystkie procesy mają zsynchronizowany zegar i skalują `sleep` / czas dnia.
- **Kroki:** `./run.sh -s 100` (a potem `-s 500`), zmierzyć czas rzeczywisty od `D1 06:00:00` do `D1 18:00:00`.
- **Oczekiwany wynik:**
  - przy `100x`: 12 h symulacji trwa ~432 s rzeczywistych (~7 min 12 s),
  - przy `500x`: ~86 s rzeczywistych,
  - wszystkie procesy logują zgodne czasy w tym samym momencie.

### T1.2 – Zrzut logów i `O_NONBLOCK` po stronie nadawców
- **Cel:** sprawdzić, że pełna kolejka logów nie zatrzymuje symulacji (`EAGAIN`) oraz że `logger` dopisuje resztę logów przed zamknięciem.
- **Kroki:** tymczasowo zmniejszyć `MAX_MSG_COUNT` (np. do `5`) lub uruchomić dużo procesów przy wysokim `--tscale` (np. `500x`).
- **Oczekiwany wynik:** symulacja nie zawiesza się na `mq_send()`; po wysłaniu `SIGTERM` do `loggera` ostatnie wpisy z kolejki trafiają do pliku `.log`.

### T1.3 – Przerwanie przez `Ctrl+C` (`SIGINT`)
- **Cel:** sprawdzić czyste sprzątanie przy wcześniejszym przerwaniu.
- **Kroki:** uruchomić symulację i w połowie nacisnąć `Ctrl+C`.
- **Oczekiwany wynik:** `sortownia` zamyka procesy robocze, na końcu wysyła `SIGTERM` do `loggera` (który ignoruje `SIGINT`), opróżnia kolejkę logów, usuwa wszystkie zasoby IPC (`/dev/mqueue`, `ipcs`) i kończy się bez zombie.

### T1.4 – Brak wymaganych argumentów / zmiennych środowiskowych
- **Cel:** sprawdzić obsługę błędów uruchomienia.
- **Kroki:** uruchomić bezpośrednio `./build/debug/bin/logger` bez ustawionej zmiennej `LOGGER_MQ`; uruchomić `./run.sh -s 0` i `./run.sh -s abc`.
- **Oczekiwany wynik:** czytelny komunikat błędu na `stderr`, niezerowy kod wyjścia, brak segfaulta.

---

## 2. Hala wyładowcza i limity taśmy 1

### T2.1 – Limit 3 śmieciarek w hali i 1 przy taśmie
- **Cel:** sprawdzić, że w hali jednocześnie przebywają maksymalnie 3 śmieciarki, a rozładunek wykonuje wyłącznie pierwsza.
- **Kroki:** uruchomić z `S = 10`, krótkim `Ti` (śmieciarki często wracają pod bramę) i logować zdarzenia `ENTER_HALL`, `START_UNLOAD`, `END_UNLOAD`, `LEAVE_HALL` wraz z licznikiem obecnych w hali.
- **Oczekiwany wynik:** w żadnym momencie w logu liczba śmieciarek w hali nie przekracza `3`, a liczba aktywnie rozładowujących się nie przekracza `1`.

### T2.2 – Limit objętości `K` na taśmie 1
- **Cel:** sprawdzić, że łączna objętość odpadów na taśmie 1 nigdy nie przekracza `K`.
- **Kroki:** wymusić ładunki lekkie objętościowo duże (`E`: vol=5, mass=1; `F1`: vol=6, mass=1).
- **Oczekiwany wynik:** bieżąca objętość na taśmie `<= K`; kolejna sztuka czeka, aż `P1`–`P3` zwolnią miejsce.

### T2.3 – Limit masy `M` na taśmie 1 (`K * 6 > M`)
- **Cel:** sprawdzić, że łączna masa na taśmie 1 nigdy nie przekracza `M`, nawet gdy jest wolna objętość `< K`.
- **Kroki:** wymusić ładunki z samych najcięższych odpadów (`F2`: vol=1, mass=6; `A`: vol=1, mass=5).
- **Oczekiwany wynik:** mimo wolnych miejsc objętościowych zrzut zostaje wstrzymany, gdy `current_mass + item.mass > M`.

### T2.4 – Ładunek śmieciarki w granicach ładowności `M` i pojemności `P`
- **Cel:** sprawdzić generator ładunków.
- **Kroki:** logować sumę masy i objętości każdego wygenerowanego ładunku dla `S` śmieciarek przez kilka kursów.
- **Oczekiwany wynik:** dla każdego kursu `load_mass <= TRUCK_MAX_MASS` oraz `load_volume <= TRUCK_MAX_VOLUME`.

### T2.5 – Zakaz zakleszczenia przy pojedynczym dużym odpadzie
- **Cel:** sprawdzić przypadek, gdy np. na taśmie jest wolne miejsce objętości `5`, ale czeka odpad `F1` (objętość `6`).
- **Kroki:** wymusić mieszankę `A`–`E` i `F1`/`F2` z małym `K` (np. `K = 8`, `M = 20`).
- **Oczekiwany wynik:** śmieciarka czeka aż pracownicy zdejmą wystarczającą ilość odpadów — brak deadlocka (zakładając `max(item.vol) <= K` i `max(item.mass) <= M`).

---

## 3. Kasa, cennik i umowy kierowców

### T3.1 – Poprawność naliczania wg cennika (wszystkie 7 typów)
- **Cel:** zweryfikować kwoty dla `A` (`+1,00 zł`), `B` (`+2,00 zł`), `C` (`+3,00 zł`), `D` (`+2,00 zł`), `E` (`+1,00 zł`), `F1` (`-1,50 zł`), `F2` (`-2,50 zł`).
- **Kroki:** uruchomić z kontrolowanym ładunkiem zawierającym po 1 szt. każdego typu (oczekiwana suma: `1 + 2 + 3 + 2 + 1 - 1.50 - 2.50 = +5,00 zł`).
- **Oczekiwany wynik:** saldo wyliczone przez `kasa` dokładnie wynosi `500 gr` (`5,00 zł`), bez błędów zaokrągleń.

### T3.2 – Rozliczenie 2 razy dziennie (środek i koniec dnia)
- **Cel:** potwierdzić, że kierowcy rozliczają się dokładnie w środku dnia i na końcu dnia (po wjeździe na teren sortowni i podejściu do kasy).
- **Kroki:** uruchomić pełny dzień `Tp=6`, `Tk=18` (środek dnia = `12:00`) przy `S = 4`.
- **Oczekiwany wynik:** w logu pojawiają się rozliczenia śród-dzienne (po `12:00`) oraz końcowe (przy zakończeniu dnia); żaden kierowca nie rozlicza się podwójnie za ten sam okres.

### T3.3 – Spłata długu z gotówki kierowcy
- **Cel:** sprawdzić przypadek ujemnego rozliczenia, gdy kierowca ma wystarczająco pieniędzy.
- **Kroki:** ustawić ładunki głównie z `F1`/`F2` i wysoką początkową gotówkę kierowcy (np. `50,00 zł`).
- **Oczekiwany wynik:** dług jest natychmiast potrącany z gotówki kierowcy, a umowa pozostaje aktywna (śmieciarka kontynuuje pracę).

### T3.4 – Rozwiązanie umowy przy niespłaconym długu
- **Cel:** sprawdzić przypadek, gdy `gotowka_kierowcy < |dlug|`.
- **Kroki:** ustawić minimalną gotówkę początkową (np. `1,00 zł`) i ładunek samych `F2` (`-2,50 zł` / szt.).
- **Oczekiwany wynik:** kasa rozwiązuje umowę z kierowcą, loguje to zdarzenie, a odpowiedni proces śmieciarki kończy pracę (pozostałe śmieciarki działają dalej).

---

## 4. Odpady niebezpieczne (`P4` i taśma 2)

### T4.1 – Segregacja na taśmę 2
- **Cel:** sprawdzić, że na taśmę 2 trafiają wyłącznie odpady `F1` i `F2`.
- **Kroki:** zwykły przebieg z losowymi typami `A`–`F2`.
- **Oczekiwany wynik:** brak `A`–`E` na taśmie 2; każde `F1` i `F2` po posortowaniu przez `P1`–`P3` trafia na taśmę 2 i jest raportowane do kasy.

### T4.2 – Ładowanie ciężarówki `P4` do pełna (`W`, `V`) i blokada odbioru w trasie
- **Cel:** sprawdzić, że `P4` nie wyjeżdża z niepełną ciężarówką (bez sygnału 2), a podczas jego nieobecności (`Tp`) nikt nie zdejmuje odpadów z taśmy 2.
- **Kroki:** ustawić małe `W`/`V` (np. `W = 12, V = 12`) i zauważalny czas powrotu `Tp`.
- **Oczekiwany wynik:** `P4` wyjeżdża dopiero, gdy kolejny odpad z taśmy 2 nie mieści się już w `W` lub `V`; w czasie trasy `P4` w logu nie ma żadnych zdarzeń odbioru z taśmy 2, a odpady czekają na taśmie 2 (aż do zapełnienia bufora, co wstrzyma `P1`–`P3`).

---

## 5. Sygnały dyspozytora (1, 2, 3)

### T5.1 – Sygnał 1 (przerwanie rozładunku śmieciarki przy taśmie)
- **Cel:** sprawdzić, że śmieciarka przy taśmie przerywa rozładunek, odjeżdża z resztą ładunku i **zwalnia** stanowisko oraz miejsce w hali.
- **Kroki:** podczas rozładunku śmieciarki wysłać sygnał 1.
- **Oczekiwany wynik:**
  - śmieciarka przerywa zrzut (część ładunku nadal zostaje na niej lub wraca),
  - zwalnia stanowisko przy taśmie 1 i miejsce w hali (kolejna czekająca śmieciarka natychmiast zaczyna rozładunek),
  - odpady już wrzucone na taśmę 1 są normalnie sortowane i rozliczane,
  - brak deadlocka i brak błędnego podwójnego podniesienia semafora.

### T5.2 – Sygnał 2 (wymuszony wyjazd niepełnej ciężarówki `P4`)
- **Cel:** sprawdzić, że `P4` odjeżdża z niepełną ciężarówką natychmiast po sygnale 2.
- **Kroki:** poczekać, aż na ciężarówce `P4` będzie np. 1 odpad `F1` (niepełna), wysłać sygnał 2.
- **Oczekiwany wynik:** `P4` wyjeżdża mimo niezapełnionego `W`/`V`, po czasie `Tp` wraca pustą ciężarówką i kontynuuje odbiór z taśmy 2.
- **Przypadek brzegowy:** sygnał 2 wysłany, gdy `P4` jest już w trasie albo ciężarówka jest pusta (`0` odpadów) — program nie może się zawiesić ani zepsuć liczników.

### T5.3 – Sygnał 3 (zakończenie pracy)
- **Cel:** sprawdzić poprawną kolejność zamykania całej sortowni.
- **Kroki:** wysłać sygnał 3 w momencie, gdy:
  - kilka śmieciarek jest w kolejce / przy taśmie,
  - na taśmie 1 leżą nieposortowane odpady,
  - na taśmie 2 leżą odpady `F1`/`F2`, a `P4` ma częściowo załadowaną ciężarówkę.
- **Oczekiwany wynik:**
  - wszyscy kierowcy kończą pracę (żadne nowe śmieciarki nie wrzucają odpadów),
  - `P1`–`P3` kończą pracę **dopiero po posortowaniu wszystkich odpadów z taśmy 1**,
  - `P4` odbiera resztę `F1`/`F2` z taśmy 2 i bezpiecznie kończy pracę (nie wisi wiecznie w oczekiwaniu na pełną ciężarówkę!),
  - `kasa` kończy po rozliczeniu wszystkich zdarzeń,
  - `logger` opróżnia kolejkę i zamyka plik na samym końcu.

---

## 6. Testy brzegowe i obciążeniowe

### T6.1 – Minimalna konfiguracja (`S = 1`)
- **Cel:** brak błędów indeksowania i zakładania minimum 3 śmieciarek w hali.
- **Oczekiwany wynik:** poprawny przebieg i czyste zamknięcie.

### T6.2 – Duże obciążenie (`S = 20`, `--tscale 500`)
- **Cel:** wykryć wyścigi (race conditions), deadlocki i przepełnienia buforów przy dużym równoczesnym ruchu.
- **Kroki:** uruchomić `./run.sh -s 500` (kilka razy pod rząd, w tym w trybie `--release`).
- **Oczekiwany wynik:** pełny dzień kończy się bez zawieszenia, bilans odpadów się zgadza, brak wiszących zasobów IPC.

### T6.3 – Wszyscy kierowcy bankrutują przed końcem dnia
- **Cel:** sprawdzić, co robi symulacja, gdy wszystkie śmieciarki rozwiążą umowę przed `Tk`.
- **Oczekiwany wynik:** `P1`–`P3`, `P4`, `kasa`, `dyspozytor` i `sortownia` nie zawieszają się; symulacja normalnie doczekuje do `Tk` (albo kończy się wcześniej po sygnale 3) i czysto sprząta IPC.

### T6.4 – Sanitizer (AddressSanitizer + UndefinedBehaviorSanitizer)
- **Cel:** wyłapać wyjścia poza tablice, niezainicjalizowaną pamięć i błędy UB.
- **Kroki:** zbudować testowo z `-fsanitize=address,undefined` i puścić T6.2.
- **Oczekiwany wynik:** zero raportów ASan/UBSan.
