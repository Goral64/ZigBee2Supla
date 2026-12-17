# Zmiany

## 0.4.8

- Syrena SONOFF SNZB-09P: kanał „syrena” i osobny kanał na każdy dźwięk,
  żeby reakcje i sceny w Supli mogły puszczać różne dźwięki.
- Nowa opcja `thermostat_sensors`: głowica może brać temperaturę
  z czujnika w pokoju (`głowica=czujnik`). Na razie dla głowic
  z wejściem na czujnik zewnętrzny, np. Aqara SRTS-A01.

## 0.4.7

- Protokół Supli zaktualizowany do wersji z supla-device v26.12. Mostek
  działa jak dotąd (domyślnie protokół 28), w logu jest czytelny opis
  błędu, gdy serwer wymaga szyfrowanego połączenia.

## 0.4.6

- Kreator `z2s.sh` ma osobną opcję dla ConBee I, RaspBee i RaspBee II
  i ustawia im prędkość portu 38400. zigbee2mqtt od wersji 2.14.3 łączy
  się z nimi domyślnie z prędkością 115200 i bez tego się nie uruchamia.
  Ręcznie: `ZIGBEE2MQTT_SERIAL_BAUDRATE=38400` w `.env`. Sam dodatek bez
  zmian w działaniu.

## 0.4.5

- Po restarcie mostka czujniki od razu pokazują w Supli ostatni stan,
  zamiast być offline do swojego następnego raportu (kontaktron nawet do
  otwarcia drzwi). Mostek zapisuje stany w `states.json` obok
  `identities.json`; stan starszy niż doba nie jest odtwarzany.

## 0.4.4

- Obraz zbudowany na nowszym Alpine Linux (3.24, na armv7 3.22), bo
  wspierana do tej pory wersja 3.21 nie dostaje już poprawek. Bez zmian
  w działaniu.

## 0.4.3

- ZHA: piloty IKEA (RODRET, TRADFRI on/off, STYRBAR, SYMFONISK gen2)
  dostają takie same przyciski jak przy Zigbee2MQTT, z przytrzymaniem
  przy włącz/wyłącz i głośności.
- Kreator `z2s.sh` pyta przy nowej sieci o kanał ZigBee i może go dobrać
  do kanału Wi-Fi.

## 0.4.2

- Bez zmian w dodatku. Wydanie dotyczy zestawu Docker z własnym
  koordynatorem: zigbee2mqtt startuje bez strony pierwszego uruchomienia,
  a kreator `z2s.sh` pyta o układ koordynatora USB.

## 0.4.1

- Pilot IKEA STYRBAR: strzałki w lewo i w prawo jako osobne przyciski.
- Przyciski IKEA SOMRIG i pilot SYMFONISK gen2 (kropki, odtwarzanie,
  głośność, utwory).
- Głowica Aqara SRTS-A01 jako termostat.
- Po odrzuceniu rejestracji z powodu limitu urządzeń albo wyłączonego
  urządzenia mostek ponawia próbę co 2 minuty, bez restartu. Log mówi,
  kiedy będzie następna próba.

## 0.4.0

- Pierwsza wersja bez bety.
- Czujniki Tuya, które podają baterię tylko jako niska / średnia / wysoka
  (np. ZTH05), pokazują w Supli 10 / 50 / 100 %.
- Urządzenie z informacją o baterii jest pokazywane jako bateryjne, nawet
  gdy zgłasza zasilanie z sieci.

## 0.4.0-beta.4

- Światła z regulacją jasności (Zigbee2MQTT) są w Supli ściemniaczami,
  z barwą bieli i kolorem, jeśli lampa je ma. Lampy dodane wcześniej
  zostają włącznikami.
- Piloty IKEA RODRET i TRADFRI on/off: dwa przyciski, każdy z krótkim
  naciśnięciem i przytrzymaniem.
- Protokół Supli 28 (wymagany).

## 0.4.0-beta.3

- Zawór SONOFF SWV: alarmy wycieku (czujnik zalania) i braku wody (czujnik
  binarny), z ZHA i z Zigbee2MQTT.
- Opis, jak pokazać przepływ w L/min (docs/urzadzenia.md).

## 0.4.0-beta.2

- Opcje `include` i `exclude` przyjmują adres IEEE także w zapisie z Home
  Assistanta (`A4:C1:38:75:21:38:45:E3`), nie tylko `0xa4c13875213845e3`.
- Przepływ (np. zawór SONOFF SWV) jako pomiar ogólny w m³/h.

## 0.4.0-beta.1

- Urządzenia można brać z ZHA (integracja ZigBee w Home Assistant)
  zamiast z zigbee2mqtt: opcja `source` ustawiona na `zha`. MQTT nie jest
  wtedy potrzebne. Opis: docs/zha.md w repozytorium.
- Dodatek nie wymaga już dodatku Mosquitto, jeśli urządzenia są w ZHA.
- W Dockerze kreator `z2s.sh` pyta też o ZHA.
- Nazwa mostka: Zigbee to Supla bridge.

## 0.3.0-beta.3

- Nowy sposób instalacji w Dockerze, także bez Home Assistanta: skrypt
  `z2s.sh` z paczki wydania sam konfiguruje mostek, a przy własnym
  koordynatorze (USB albo sieciowym) dokłada zigbee2mqtt i Mosquitto.
- Sam dodatek bez zmian.

## 0.3.0-beta.2

- Identyfikator klienta MQTT ma postać `zigbee2supla-<nazwa hosta>`,
  więc dwa mostki przy jednym brokerze już się nie rozłączają.
- Nowa opcja `mqtt_client_id`.

## 0.3.0-beta.1

- Pierwsze wydanie publiczne. Każde urządzenie z zigbee2mqtt jest w Supli
  osobnym urządzeniem: przekaźniki i gniazdka (także z licznikiem energii),
  czujniki, przyciski i piloty, termostaty i głowice.
