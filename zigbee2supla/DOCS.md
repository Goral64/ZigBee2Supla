# Zigbee2Supla

Mostek pokazuje każde urządzenie ZigBee z zigbee2mqtt albo ZHA w Supli
jako osobne urządzenie.

## Pierwsze uruchomienie

1. W Supla Cloud włącz rejestrację nowych urządzeń i sprawdź limit urządzeń
   na koncie. Każde urządzenie ZigBee liczy się osobno.
2. W konfiguracji dodatku wpisz serwer Supli (np. `svr12.supla.org`, adres
   widoczny w Supla Cloud) i e-mail konta. Przy ZHA zmień źródło na `zha`.
3. Na początek wpisz kilka urządzeń w „Tylko te urządzenia” i obejrzyj je
   w Supli. Kanały raz utworzonego urządzenia zostają w Supli na stałe.
4. Uruchom dodatek. Postęp widać w zakładce Dziennik.

Przy zigbee2mqtt broker MQTT jest brany z dodatku Mosquitto, nic nie trzeba
wpisywać.

## Własny serwer Supli

Dla serwera z supla-docker ustaw weryfikację certyfikatu na `3`, skopiuj
plik `ssl/server/cert.crt` z katalogu supla-docker do katalogu dodatku
(`/addon_configs/<slug dodatku>/`, np. przez Samba albo File editor)
i w „Plik certyfikatu” wpisz `/config/cert.crt`.

## Kopia zapasowa

`identities.json` w katalogu `/addon_configs/<slug dodatku>/` to
tożsamość urządzeń w Supli. Bez niego po reinstalacji mostek zarejestruje
wszystkie urządzenia od nowa. Uwzględnij ten katalog w kopii zapasowej Home
Assistant. Nie uruchamiaj dwóch mostków z tym samym plikiem.

## Więcej

- opis opcji: https://github.com/Goral64/ZigBee2Supla#konfiguracja
- zachowanie urządzeń (przekaźniki, termostaty, syrena, czujnik w pokoju):
  https://github.com/Goral64/ZigBee2Supla/blob/main/docs/urzadzenia.md
- duplikaty w Home Assistant:
  https://github.com/Goral64/ZigBee2Supla/blob/main/docs/home-assistant.md
- ZHA: https://github.com/Goral64/ZigBee2Supla/blob/main/docs/zha.md
