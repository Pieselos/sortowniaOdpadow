# Temat 7 – Sortownia odpadów

Sortownia odpadów pracuje w godzinach od `Tp` do `Tk`. Dla sortowni pracuje `S` śmieciarek o ładowności `M` i pojemności `P`, które zbierają odpady o typach od `A` do `F`. Kierowcy prowadzą JDG, posiadają określoną (losową) ilość pieniędzy i rozliczają się z sortownią 2 razy dziennie – w środku i na końcu dnia (zawsze wtedy, gdy śmieciarka wjedzie na teren sortowni i kierowca pójdzie do kasy) – kasa wypłaca każdemu kierowcy określoną kwotę wg cennika (kwota ta może być ujemna i oznacza dług kierowcy względem sortowni). Ewentualny dług powinien być zapłacony przez kierowcę z posiadanych pieniędzy natychmiast po otrzymaniu rozliczenia. Jeżeli kierowca nie spłaci długu, sortownia rozwiązuje z nim umowę (śmieciarka kończy pracę).

Śmieciarki pojawiają się przed bramą wjazdową w losowych momentach czasu, zapełnione losową liczbą odpadów. Na teren hali wyładowczej w danym momencie może wjechać maksymalnie 3 śmieciarki, przy czym rozładunek wykonuje pierwsza, pozostałe czekają w kolejce. Po rozładowaniu śmieciarka wyjeżdża po kolejny ładunek i wraca po losowo określonym czasie `Ti` – czas inny dla każdej śmieciarki.

Możliwy jest odbiór 7 różnych typów odpadów oznaczonych literami z zakresu od `A` do `F`. Poszczególne typy odpadów mają swoją objętość i masę:

- **Typ A**: objętość 1 jednostka, masa 5 jednostek, cena `1,00 zł`;
- **Typ B**: objętość 2 jednostki, masa 4 jednostki, cena `2,00 zł`;
- **Typ C**: objętość 3 jednostki, masa 3 jednostki, cena `3,00 zł`;
- **Typ D**: objętość 4 jednostki, masa 2 jednostki, cena `2,00 zł`;
- **Typ E**: objętość 5 jednostek, masa 1 jednostka, cena `1,00 zł`;
- **Typ F1**: objętość 6 jednostek, masa 1 jednostka, odpad niebezpieczny, cena `-1,50 zł`;
- **Typ F2**: objętość 1 jednostka, masa 6 jednostek, odpad niebezpieczny, cena `-2,50 zł`.

Śmieciarki zrzucają odpady w hali wyładunkowej bezpośrednio na taśmę. Taśma może przetransportować w danej chwili maksymalnie `K` jednostek objętości. Jednocześnie jednak taśma ma ograniczony udźwig: maksymalnie do `M` jednostek masy, tak, że niedopuszczalne jest położenie np. samych tylko najcięższych odpadów (`K * 6,00 jednostek > M`). Na końcu taśmy pracuje trzech pracowników oznaczonych przez `P1`, `P2` i `P3`, którzy przeprowadzają segregację odpadów. Pracownicy sortują odpady na taśmie wg typu i przekazują informacje do kasy, który kierowca dostarczył dany surowiec.

W hali znajduje się również pracownik `P4`, który jest odpowiedzialny za wywóz odpadów niebezpiecznych. Pracownicy `P1`, `P2` i `P3` odkładają niebezpieczne odpady na drugą taśmę, na końcu której stoi ciężarówka o ładowności `W` jednostek oraz dopuszczalnej objętości ładunku `V` jednostek, którą należy zawsze załadować do pełna. Po załadowaniu pracownik `P4` wywozi odpady niebezpieczne i wraca po losowym czasie `Tp` z powrotem na halę – w tym czasie nie można odbierać odpadów niebezpiecznych z taśmy 2.

- Na polecenie dyspozytora (**sygnał 1**) śmieciarka, która w danym momencie stoi przy taśmie rozładunkowej, może odjechać z hali, nie kończąc rozładunku.
- Po otrzymaniu od dyspozytora polecenia (**sygnał 2**) pracownik `P4` odjeżdża ciężarówką z niebezpiecznymi odpadami, nawet jeżeli jest niepełna.
- Po otrzymaniu od dyspozytora polecenia (**sygnał 3**) wszyscy kierowcy kończą pracę. Pracownicy kończą pracę po posortowaniu wszystkich odpadów.

---

Napisz programy symulujące działanie dyspozytora, pracowników, kasy i śmieciarek/kierowców. Raport z przebiegu symulacji (logi) zapisać w pliku (plikach) tekstowym.

https://github.com/Pieselos/sortowniaOdpadow
