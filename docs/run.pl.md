# 01 · Uruchom przykład

[Edit all eight examples · Edycja ośmiu przykładów](targets.md)

Użyj stanowiska odłączonego od instalacji produkcyjnej. Przed podłączeniem przeczytaj [listę usterek](migration.md). Zacznij od slave’a G474RE i zewnętrznego mastera RTU.

## Kompilacja i debugowanie

Zainstaluj CMake 3.20+, Ninja i arm-none-eabi-gcc z newlib. Uruchom w katalogu repozytorium.
```sh
--8<-- "snippets/build.inc"
```
Domyślnie ten przykład używa SLAVE, TX przez IRQ i sprzętowego DE. Przed podłączeniem sprawdź **Current configuration**.
Otwórz wynikowy ELF w debuggerze. Wybierz STM32G474RE i ST-LINK/SWD. Sprawdź płytkę, zaprogramuj i zweryfikuj obraz, zresetuj układ i zatrzymaj się w `main_app_slave`. Wznów przed wysłaniem ramki. Pułapki zmieniają timing.

Dla ATmega328P wybierz [kompilację AVR](testing.md). Sprawdź 16 MHz, kierunek na PD2 i 9600 baud. Przed wdrożeniem zmierz zapas stosu pod obciążeniem.

## Pierwszy odczyt

Według `Drivers/modbus_slave/modbus_driver_config.h` podłącz USART3 PB10 TX, PB11 RX i PB14 DE przez zgodny transceiver RS-485 do adaptera testowego. Dla tego przykładu ustaw 115200 8N2 (NONE ustawia USART_CR2_STOP_1).
<div class="bus"><span>115200 · NONE · ID 1</span><b>→</b><span>FC03 · 0 · qty 1</span><b>→</b><span>2001 · 0x07D1</span></div>
To wartość oczekiwana przed zapisem. Przy ciszy sprawdź RX i DE, identyfikator i surowy adres 0. W inicjalizatorze tablicy `hreg_data` w `examples/src/main_app_slave.c` zmień pierwszy element na 2002, przebuduj i powtórz odczyt.

Baud zmień w wywołaniu w `Core/Src/main.c`, parzystość przy inicjalizacji we wspólnym module aplikacji. Uzgodnij jego `Slave_ID` (1) z `SLAVE_ADDRES_EXAMPLE_NODE` (1) w `Core/Inc/main.h` mastera. Zmiany współdzielone obejmują wszystkie płytki.

## Sprawdź z komputera

Użyj adaptera USB–RS-485 z automatycznym sterowaniem kierunkiem. Podłącz A/B i odniesienie sygnału (GND) zgodnie z obiema dokumentacjami; oznaczenia A/B nie są uniwersalne. Zastosuj odpowiednią terminację; nie podłączaj RS-485 bezpośrednio do pinów MCU.

```sh
python3 -m venv .venv-modbus
. .venv-modbus/bin/activate
python -m pip install pyserial==3.5
python snippets/pc_rtu.py --dry-run
python snippets/pc_rtu.py --port /dev/ttyUSB0
```

Test dry-run sprawdza kodowanie RTU bez sprzętu. Kolejne wywołanie wysyła FC03 do ID 1, surowy adres 0 i wyświetla `FC03 address 0: 2001 (PASS)`. Zmień nazwę portu na własną (np. COM4 na Windows). Po zmianie wartości w przykładzie dodaj `--expected 2002`.

Tylko na odłączonym stanowisku testowym dodaj `--write-coil`, aby przełączyć cewkę 21 (FC05), potwierdzić stan (FC01) i przywrócić stan początkowy. Dioda powinna reagować. Skrypt próbuje przywrócić wartość także przy błędzie; po przerwaniu sprawdź stan cewki. Domyślnie nie zapisuje cewek.

[Lista testów sprzętowych i diagnostycznych](testing.md).

[Przenieś sterownik →](port.md)
