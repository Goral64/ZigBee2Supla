# Urządzenia ZigBee w Supli

Jak mostek przenosi urządzenia z zigbee2mqtt do Supli. Mapowanie odbywa
się na podstawie opisu urządzenia w zigbee2mqtt (`exposes`
z `zigbee2mqtt/bridge/devices`), więc nie zależy od producenta ani modelu:
urządzenie obsługiwane przez zigbee2mqtt dostaje kanały według tego, co
udostępnia. Przy ZHA zasady są te same, różnice opisuje [zha.md](zha.md).

## Spis kanałów

| zigbee2mqtt | Kanał Supli |
|---|---|
| `switch` → `state`, `state_l1`, `state_l2`… | przekaźnik (włącznik zasilania) |
| `light` z `brightness` | ściemniacz, z `color_temp` i kolorem także barwa bieli i RGB |
| `light` bez `brightness` | przekaźnik (włącznik światła) |
| `temperature` + `humidity` | termometr z higrometrem |
| `temperature` | termometr |
| `humidity` | higrometr |
| `pressure` | ciśnienie |
| `contact` | czujnik otwarcia drzwi (1 = zamknięte) |
| `occupancy`, `presence` | czujnik ruchu |
| `water_leak` | czujnik zalania |
| `smoke`, `gas`, `carbon_monoxide`, `vibration` | czujnik binarny |
| `energy` (kWh) z `power`, `voltage`, `current` | licznik energii (jedna faza) |
| `power` (W), `voltage` (V), `current` (A) bez `energy` | pomiar ogólny, osobno każda wartość (bez urządzeń bateryjnych) |
| `illuminance` (lx) | pomiar ogólny „natężenie światła” |
| `flow` (m³/h, np. zawór SONOFF SWV) | pomiar ogólny „przepływ” |
| `current_device_status` (zawór SONOFF SWV) | czujnik zalania „wyciek” i czujnik binarny „brak wody” |
| `action` (przyciski, piloty) | wyzwalacz akcji, osobny kanał na każdy przycisk |
| `siren_on` (syrena SONOFF SNZB-09P) | przekaźnik „syrena” i osobny przekaźnik na każdy dźwięk |
| `climate` z `current_heating_setpoint` albo `occupied_heating_setpoint` (głowice, termostaty) | termometr + termostat |

Oprócz tego każdy kanał pokazuje stan urządzenia: baterię, zasilanie
i siłę sygnału ZigBee (rozdział [Bateria i sygnał](#bateria-i-sygnał)).

**Układ kanałów jest stały.** Kanały, które urządzenie dostało przy
pierwszym połączeniu z Suplą, zostają na zawsze w tej samej kolejności:
Supla nie pozwala zmieniać ich typu ani usuwać ich z działającego
urządzenia. Nowe możliwości (np. po aktualizacji mostka) są dopisywane na
końcu. Kanał, którego urządzenie już nie udostępnia, jest offline.

## Pomijane urządzenia

* koordynator, urządzenia wyłączone w zigbee2mqtt (`disabled`),
  nieobsługiwane przez zigbee2mqtt i jeszcze nie sparowane do końca,
* urządzenia bez żadnej z funkcji z tabeli,
* urządzenia, których główna funkcja nie jest jeszcze obsługiwana: rolety
  (`cover`), zamki (`lock`), wentylatory (`fan`) i urządzenia `climate`
  bez ustawianej temperatury grzania (np. klimatyzatory). Ich dodatkowe
  przełączniki i czujniki utworzyłyby w Supli układ kanałów, którego nie
  da się potem zmienić. Mostek wypisuje w logu, które urządzenia pominął
  z tego powodu.

Które urządzenia trafiają do Supli, można też ograniczyć opcjami
`include` i `exclude` (README, rozdział „Konfiguracja”).

## Nazwy i podpisy

Urządzenie w Supli ma nazwę z zigbee2mqtt (`friendly_name`). Zmiana nazwy
w zigbee2mqtt zmienia ją w Supli; urządzenie zostaje tym samym urządzeniem
(tożsamość zależy od adresu IEEE).

Po rejestracji mostek podpowiada podpis każdego kanału: „<nazwa
urządzenia> – <rodzaj kanału>”, np. „Salon – termometr”, „Kuchnia –
przekaźnik L1”, „Drzwi – kontaktron”. Serwer Supli zapisuje go tylko
wtedy, gdy kanał nie ma jeszcze podpisu, więc podpisy nadane w Supla Cloud
nie są zmieniane.

## Przekaźniki

Włączanie i wyłączanie z Supli; stan zmieniony poza Suplą (przyciskiem,
w Home Assistant) jest widoczny w Supli w ciągu ułamka sekundy od
komunikatu zigbee2mqtt. Przekaźnik, którego stan nie jest jeszcze znany,
jest offline i nie przyjmuje poleceń; mostek pyta o stan zaraz po starcie.

**Włączanie na czas.** Jeśli przekaźnik ma własny timer, w aplikacji Supli
można ustawić czas przed włączeniem, a w Cloud wybrać funkcję „włącznik
schodowy”. Odlicza i wyłącza samo urządzenie, więc zadziała także przy
awarii mostka, brokera albo połączenia z Suplą; aplikacja pokazuje
pozostały czas.

| zigbee2mqtt | Urządzenia (przykłady) | Zakres |
|---|---|---|
| `countdown`, `countdown_l1`, `countdown_l2`… (s) | gniazdka i przełączniki Tuya i pokrewne | do `value_max`, zwykle 12 h, co 1 s |
| `timer` (min) razem z `time_left` | sterowniki nawadniania, np. Lidl Parkside PSBZS A1 | do `value_max`, co 1 min (czas zaokrąglany w górę) |

Przekaźnik bez timera nie oferuje włączania na czas: mostek nie odlicza
zamiast urządzenia i takie polecenie odrzuca. Czas dłuższy, niż pozwala
urządzenie, też jest odrzucany.

Zawory, które zigbee2mqtt pokazuje jako zwykły włącznik (np. Aqara VC-X01D
Valve controller T1), są w Supli przekaźnikiem z funkcją „włącznik
zasilania”. Włączony = zawór otwarty.

## Światła

Światło z regulacją jasności dostaje w Supli kanał ściemniacza. Funkcja
zależy od tego, co potrafi lampa:

| zigbee2mqtt | Supla |
|---|---|
| `brightness` | ściemniacz |
| `brightness`, `color_temp` | ściemniacz z barwą bieli (CCT) |
| `brightness`, `color_xy` albo `color_hs` | RGB |
| wszystko powyżej | ściemniacz CCT i RGB |

Włączenie z Supli przywraca jasność ustawioną ostatnio w lampie. Lampa
z barwą bieli i kolorem świeci w danej chwili albo na biało, albo
w kolorze, więc jedna z dwóch jasności w Supli jest zerem; przesunięcie
drugiego suwaka przełącza lampę. Kolor idzie do zigbee2mqtt jako RGB,
a lampa zgłasza go z powrotem jako x/y, więc po przeliczeniu może się
trochę różnić od wybranego.

Lampa, która była już w Supli, zanim mostek obsługiwał ściemnianie, zostaje
przekaźnikiem (tylko włącz/wyłącz), bo Supla nie pozwala zmienić typu
kanału. Żeby dostała ściemniacz, zatrzymaj mostek, usuń urządzenie
w Supla Cloud i wpis z jej adresem IEEE z `identities.json`, a potem
uruchom mostek. Historia urządzenia przepadnie.

## Czujniki

Temperatura, wilgotność, ciśnienie i czujniki dwustanowe trafiają do Supli
od razu po każdym raporcie urządzenia. Czujnik bez żadnego odczytu jest
offline.

Czujnik otwarcia (`contact`) ma w Supli wartość 1, gdy drzwi są zamknięte
(odwrotnie niż w zigbee2mqtt). Czujniki dymu, gazu, CO i drgań są na razie
ogólnymi czujnikami binarnymi.

**Pomiar ogólny** (natężenie światła, przepływ, moc, napięcie, prąd bez
licznika) dostaje domyślną jednostkę i liczbę miejsc po przecinku (np.
„lx”, „W”) oraz włączoną historię. Ustawienia zmienione w Supla Cloud zostają.

Przepływ jest w m³/h. Żeby mieć go w L/min, w ustawieniach kanału w Supla
Cloud zmień jednostkę na „L/min” i ustaw mnożnik 1000 oraz dzielnik 60.
Sama zmiana jednostki zmienia tylko napis, liczby zostają w m³/h. Jednostka
ustawiona w Home Assistant (przy ZHA) nie ma znaczenia, mostek i tak
przelicza na m³/h.

## Licznik energii

Gniazdko z pomiarem energii dostaje kanał licznika: energię, moc,
napięcie i prąd, z historią i kosztami w Cloud. Jeśli urządzenie ma jeden
przekaźnik, mostek podpowiada serwerowi, że licznik go mierzy, więc
aplikacja pokazuje pobór przy włączniku; powiązanie wybrane w Cloud ma
pierwszeństwo.

Licznik jest przekazywany tak, jak podaje go urządzenie; zerowania
z Supli nie ma. Licznik bez znanej energii jest offline, żeby do historii
nie trafiło zero. Zmiana energii jest wysyłana od razu, a moc, napięcie
i prąd najczęściej co 5 s.

## Przyciski i piloty

Każdy przycisk to w Supli wyzwalacz akcji; reakcje przypisujesz w Supla
Cloud. Wartości `action` z zigbee2mqtt:

| zigbee2mqtt | Supla |
|---|---|
| `single`, `click`, `press`, `short_release` | krótkie naciśnięcie ×1 |
| `double`, `double_press` / `triple` / `quadruple` | krótkie naciśnięcie ×2 / ×3 / ×4 |
| `hold`, `long`, `long_press` | przytrzymanie |
| `on`, `off` | włącz, wyłącz |
| `rotate_left`, `rotate_right` | obrót w lewo, w prawo |

Numer przycisku w wartości (`1_single`, `button_2_hold`,
`dots_1_short_release`) daje osobny kanał na przycisk („przycisk 1”,
„przycisk 2”…). Osobny kanał dostają też przyciski z nazwą: `toggle`,
`volume_up`, `volume_down`, `track_previous`, `track_next` (np. IKEA
SYMFONISK E2123) oraz strzałki `arrow_left`, `arrow_right` (IKEA STYRBAR).
Sama nazwa albo `_click` to krótkie naciśnięcie, `_hold` przytrzymanie.
Inne wartości (np. `brightness_move_up`, `release`, `initial_press`,
`single_left`) są pomijane. Akcja zachowana przez broker (*retain*) albo
z czasu, gdy urządzenie nie było połączone z Suplą, nie jest wysyłana:
spóźniona akcja uruchomiłaby automatyzację w nieoczekiwanej chwili.

Piloty z dwoma przyciskami do ściemniania, które wysyłają `on`, `off`,
`brightness_move_up` i `brightness_move_down` (np. IKEA RODRET E2201,
TRADFRI E1743), dostają dwa kanały: „przycisk włącz” i „przycisk
wyłącz”. Każdy ma krótkie naciśnięcie (`on` / `off`) i przytrzymanie
(`brightness_move_up` / `brightness_move_down`); puszczenie
(`brightness_stop`) jest pomijane. Strzałki STYRBAR dostają kanały
„strzałka w lewo” i „strzałka w prawo”. Taki pilot dodany do Supli przez
starszą wersję mostka miał jeden kanał „przycisk”; zostaje on offline,
a nowe są dopisywane. STYRBAR dodany wcześniej dostaje strzałki jako
dopisane kanały.

## Termostaty i głowice

Urządzenie `climate` z ustawianą temperaturą grzania
(`current_heating_setpoint`, w Aqara SRTS-A01 `occupied_heating_setpoint`),
temperaturą pomieszczenia i trybem `heat` dostaje dwa kanały: termometr
(`local_temperature`, główny termometr termostatu) i termostat. Termostat
reguluje sam; Supla nim steruje:

* **włączanie i wyłączanie** (`system_mode`) i **temperatura zadana**
  (w zakresie i z krokiem urządzenia),
* ustawienie temperatury przełącza urządzenie z jego własnego programu
  w tryb ręczny (`preset` `manual` albo `hold`), bo inaczej program by ją
  nadpisał,
* **„tryb programu”** w Supli przełącza urządzenie na jego **własny**
  program (`preset` `schedule`, `program`, a w Aqara `auto`); Supla
  pokazuje, że urządzenie pracuje według programu,
* Supla pokazuje, czy urządzenie grzeje, a przy głowicach otwarcie
  zaworu.

Nowa temperatura i tryb są widoczne w Supli od razu, choć urządzenie
potwierdza je z opóźnieniem (termostaty Tuya po 10–25 s). Do urządzenia
idzie tylko to, co się zmienia.

Ograniczenia:

* **harmonogram z zakładki „Tydzień” aplikacji Supli nie jest
  wykonywany.** Termostat ma harmonogram tylko dlatego, że aplikacja bez
  niego nie pokazuje sterowania; jego edycja nic nie zmienia. Program
  urządzenia ustawia się jak dotąd: na urządzeniu albo w zigbee2mqtt,
* włączanie na czas, presety (eco, komfort, boost) i dodatkowe ustawienia
  urządzenia (wykrywanie okna, blokada przycisków…) nie są przekazywane;
  działają w urządzeniu jak dotąd,
* głowice bateryjne nie odpowiadają na pytanie o stan, więc ich termostat
  jest w Supli offline do pierwszego raportu urządzenia (zwykle kilka
  minut); po restarcie mostka pokazuje ostatni zapisany stan.

### Temperatura z czujnika w pokoju

Głowica mierzy temperaturę tuż przy grzejniku. Jeśli w pokoju jest osobny
czujnik ZigBee, mostek może przekazywać głowicy jego odczyty. W Supli tego
nie ustawisz, bo każde urządzenie ZigBee jest tam osobnym urządzeniem,
a termostat korzysta tylko z termometru swojego urządzenia. Pary podaje
się w opcji `thermostat_sensors`:

```yaml
thermostat_sensors:
  - Głowica salon=Czujnik salon
  - Głowica sypialnia=0x00158d0001a2b3c4
```

Na razie działa to z głowicami, które same przyjmują temperaturę z
zewnątrz (`external_temperature_input` i wybór czujnika `sensor`, np.
Aqara SRTS-A01). Mostek przełącza głowicę na czujnik zewnętrzny i wysyła
jej każdą zmianę temperatury z czujnika (tę samą najwyżej co pół
godziny, żeby oszczędzać baterię głowicy). Termometr termostatu w Supli pokazuje
wtedy temperaturę, według której głowica reguluje. Dla innych głowic
mostek wypisuje w logu ostrzeżenie i nic nie zmienia. Opcja działa tylko
z zigbee2mqtt.

## Syrena

Syrena SONOFF SNZB-09P (`siren_on`) dostaje przekaźnik „syrena”, który
włącza alarm z dźwiękiem ustawionym w urządzeniu, i osobny przekaźnik na
każdy dźwięk, jaki zna (`alarm_sound_type`, np. „syrena: dzwonek do
drzwi”). Reakcje i sceny w Supli umieją tylko włączać i wyłączać kanały,
więc różne dźwięki to różne kanały: np. czujnik zalania włącza „syrena:
syrena alarmowa”, a kontaktron drzwi „syrena: dzwonek do drzwi”.
Wyłączenie któregokolwiek kanału wyłącza syrenę.

Kanał dźwięku ustawia ten dźwięk w syrenie i zostaje on ustawiony także
później, więc zwykły kanał „syrena” gra potem ostatnio użyty. Głośność,
czas trwania i światło ustawia się w zigbee2mqtt. Syrena z firmware 1.1.9
i nowszym sama zgłasza koniec alarmu; ze starszym kanał zostaje włączony
w Supli, choć syrena już ucichła, dopóki go nie wyłączysz.

## Bateria i sygnał

Każdy kanał pokazuje w Supli stan całego urządzenia:

* poziom baterii (`battery`), a gdy urządzenie podaje tylko `battery_low`
  – stan baterii (słaba / w porządku); część czujników Tuya podaje tylko
  `battery_state`, wtedy `low` / `medium` / `high` daje 10 / 50 / 100 %,
* zasilanie z baterii lub sieci (`power_source`); urządzenie, które podaje
  cokolwiek o baterii, jest pokazywane jako bateryjne, nawet gdy zgłasza
  zasilanie sieciowe (tak robią niektóre Tuya),
* siłę sygnału ZigBee (`linkquality` 0–255, przeliczone liniowo na
  0–100 %).

Zmiana baterii jest wysyłana od razu; siła sygnału, która zmienia się
prawie z każdą wiadomością, tylko wtedy, gdy otworzysz informacje
o kanale w aplikacji.

## Dostępność

Dostępność urządzenia w zigbee2mqtt (`<urządzenie>/availability`) decyduje
o jego połączeniu z Suplą: urządzenie zgłoszone jako niedostępne rozłącza
się od serwera Supli, tak jak wyłączone urządzenie, i łączy ponownie, gdy
wróci do sieci ZigBee. Wymaga to włączonej funkcji *availability*
w zigbee2mqtt; urządzenia zasilane z sieci są wtedy uznawane za
niedostępne po kilku minutach, a bateryjne po około dobie bez żadnej
wiadomości.

Gdy niedostępny jest sam zigbee2mqtt albo broker MQTT, urządzenia
pozostają połączone z Suplą, a ich kanały przechodzą w stan offline.

## Po restarcie mostka

zigbee2mqtt domyślnie nie zostawia w brokerze ostatnich stanów urządzeń,
a czujniki na baterie nie odpowiadają na pytanie o stan. Żeby po
restarcie mostka nie były w Supli offline aż do swojego raportu
(kontaktron nawet do otwarcia drzwi), mostek zapisuje ostatni stan
każdego kanału w `states.json` w katalogu ze stanem (co 5 minut i przy
zatrzymaniu) i po starcie go odtwarza. Stan starszy niż doba nie jest
odtwarzany, wtedy kanał czeka na raport. Przekaźniki i tak są pytane
o stan zaraz po starcie.

Można też włączyć w zigbee2mqtt opcję *retain* dla urządzeń (w ustawieniach
urządzenia albo `retain: true` w `devices` w `configuration.yaml`). Broker
trzyma wtedy ostatni stan i mostek dostaje go od razu po połączeniu, także
gdy `states.json` jest stary albo go nie ma.
