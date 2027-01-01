# Sterownik RTU

Porównaj [konfigurację portu](port.md) z `examples/modbus driver templates/STM32/modbus_driver_interface.c`.

- Zwracaj trwałą strukturę `modbus_RTU_driver_struct_t` przez `get_master_RTU_driver_interface()` lub `get_slave_RTU_driver_interface()`. W mostku rozdziel stan RX, timery i callbacki.
- Zaimplementuj `init`, `send`, `enable_rcev`, `disable_rcev`. Ogranicz zapis do pojemności bufora.
- Zachowaj callbacki błędów ramki, zakończenia TX i upływu czasu. Dla RS-485 sprawdź kierunek przy ostatnim bicie stopu. Koniec DMA może nastąpić wcześniej.

Domyślnie sterownik może zerować callbacki w `init`. Biblioteka rejestruje każdy callback jeden raz po inicjalizacji, przed odbiorem i nadawaniem. Jeśli sterownik wymaga callbacków już w `init`, jak port STM32, zwróć `true` z prywatnej funkcji `bool master_subscribe_before_init(void)` lub `bool slave_subscribe_before_init(void)` w module zawierającym interfejs. Wtedy zachowaj callbacki w `init`. Nie ma drugiej rejestracji.

## Odbiór i przeznaczenie timera STM32

| Stan | RX | Timer |
| --- | --- | --- |
| Master bezczynny | Bez bufora odpowiedzi | Wyłączony |
| Przygotowanie żądania | Tylko przypisanie bufora | Wyłączony |
| Nadawanie | Odrzucanie echa | Wyłączony |
| Oczekiwanie na odpowiedź | Otwarty od USART TC | Pozostały czas po RTOF |
| Opróżnianie po błędzie DMA | Ignorowanie echa | Czas opróżnienia TDR i rejestru przesuwnego |
| Oczekiwanie na ciszę | Obserwacja ruchu | Pełne 3,5T |
| Gotowość do ponowienia | Ruch unieważnia zgodę na TX | Przywrócona konfiguracja ramki |
| Nasłuch slave | Otwarty po inicjalizacji lub TX | Pozostały czas po RTOF |

STM32 korzysta z prywatnej funkcji `master_bind_rx_buffer()`. Dotychczasowe sterowniki zachowują `enable_rcev`. Usuń zaległe dane dopiero po zaakceptowaniu TX. Manager musi zachować bajty odebrane po TC. Przy zmianie przeznaczenia timera zapamiętaj PRIMASK, zablokuj przerwania, zatrzymaj timer i skasuj UIF przed zmianą stanu oraz uruchomieniem nowego odliczania. Na końcu przywróć PRIMASK.

W masterze STM32 przerwanie USART TC otwiera odbiór odpowiedzi jednocześnie dla bajtów, błędów ramki (FE, NE, PE, ORE) i callbacków 1,5T oraz 3,5T. Przed TC sterownik nadal obserwuje ruch podczas odzyskiwania po błędzie DMA. Zdarzenia poprzedniej próby nie mogą unieważnić kolejnej odpowiedzi. Slave nasłuchuje od inicjalizacji i wznawia odbiór przy TC.

Po 3,5T master STM32 wyłącza przerwania odbioru dla adresowanej ramki. Dane, długość, stan błędów i wynik sprawdzenia terminu pozostają niezmienne do obsługi przez managera. Późniejszy ruch nie powoduje timeoutu odpowiedzi odebranej na czas. Biblioteka przekazuje oczekiwany adres slave jako drugi argument prywatnej funkcji `master_bind_rx_buffer()`. Przy innym adresie sterownik po 3,5T odrzuca ramkę wraz z jej błędami i nadal nasłuchuje bez wywołania managera i bez ponownego uruchamiania timeoutu. CRC i PDU sprawdza biblioteka.

W obu rolach STM32 aktywny BUSY, RXNE lub oczekujący błąd FE, NE, PE albo ORE w chwili obsługi przerwania timera 3.5T oznacza niejednoznaczną granicę ramki. Sterownik odrzuca ramkę i ponownie czeka na ciszę. Ogranicz opóźnienia przerwań. Jeśli zaczął się już kolejny znak, opóźniona obsługa może odrzucić poprawną ramkę. Ruch po zamknięciu ramki przez mastera nie zmienia wyniku.

Na ATmega328P master również korzysta z `master_bind_rx_buffer()`. Sterownik zapamiętuje bufor i oczekiwany adres przy wyłączonym przerwaniu RX. Start TX wyłącza i opróżnia odbiornik. Po zakończeniu transmisji USART otwiera RX. Po 3,5T Timer1 zamyka adresowaną odpowiedź i zgłasza FE, DOR lub UPE przed sygnałem zakończenia. Obcą ramkę i jej błędy odrzuca bez odnawiania timeoutu. Oczekujący RXC0 unieważnia przerwaną ramkę, a przerwanie odbioru uruchamia od nowa dwa osobne odcinki (1,5T i 2T). AVR nie ma flagi BUSY dla odbieranego właśnie znaku. Sprawdź tę granicę i opóźnienie przerwań na sprzęcie.

## TX i błędy

Na G474 włącz w RCC zegary DMA1 i DMAMUX1. Po DMA TC zaczekaj na USART TC. Dla SW zwolnij DE przed callbackiem sukcesu. Dla HW linią steruje USART. TEIF ma pierwszeństwo przed TCIF i kończy próbę bez potwierdzenia wysłania. Master stosuje limit powtórzeń błędu ramki, a slave wraca do odbioru bez zdarzenia wysłania odpowiedzi.

Każdy sterownik, także starszy, musi tłumić echo od początku TX do końca ostatniego bitu stopu. Przy FC06 echo jest identyczne z odpowiedzią. ATmega328P wyłącza RXEN0 i RXCIE0 przed ustawieniem DE i uzbraja odbiór w przerwaniu TXC. Zachowaj pierwszy bajt odebrany po TXC, nawet gdy pętla główna jeszcze nie ruszyła.

Po TEIF STM32 zatrzymuje DMA i czeka 23 czasy bitu na opróżnienie TDR i rejestru przesuwnego. Przy braku TC resetuje UE, także po błędzie przed pierwszym bajtem. Po zwolnieniu DE odmierza pełne 3,5T (1750 µs powyżej 19200 baud). Odrzuca echo i zaczyna przerwę od nowa przy RXNE lub BUSY. Dopiero po ciszy udostępnia błąd bibliotece.

Jeśli po TEIF master czeka na ciszę, pierwsze wykrycie tego stanu przez managera rozpoczyna odliczanie `MODBUS_MASTER_RESP_TIME_OUT_MS`. Po upływie limitu master zgłasza `MODBUS_MASTER_RESP_TIMEOUT_ERR` dla bieżącego żądania. Pozostałe żądania czekają w kolejce aż do pełnej ciszy. Slave czeka bez limitu na wolną magistralę i nie zgłasza sukcesu TX. Obecny interfejs slave nie ma callbacku błędu transmisji. Obie role ignorują echo podczas przerwy. STM32 oblicza RTOR i pozostały czas z rzeczywistego dzielnika BRR.

Jeśli cisza po TEIF zakończy się przed ostatnim tickiem, opóźniony manager nadal może ponowić żądanie. Tuż przed przejęciem TX master STM32 blokuje przerwania i sprawdza BUSY, RXNE oraz aktywność zapamiętaną przez przerwanie USART. Odczyt RDR nie kasuje tej informacji. Nowy ruch rozpoczyna pełną przerwę 3,5T, nawet gdy RTOF uruchomił już timer ramki. Odroczenie nie zużywa próby i nie zeruje biegnącego timeoutu. Przed kolejnym nadaniem manager zeruje długość odpowiedzi. Ta kontrola nie rozstrzyga kolizji dwóch niezależnych nadajników startujących jednocześnie.

Jeżeli własny sterownik mastera może odroczyć nadawanie, zgłoś wynik bezpośrednio po `send` przez prywatną funkcję `master_modbus_tx_deferred()`. Zwróć true tylko wtedy, gdy TX nie wystartował. Podczas przerwy `master_modbus_tx_blocked()` ma zwracać true. Ponowieniem zajmuje się manager. Nie planuj samodzielnego nadania z bufora przekazanego przez bibliotekę, bo po upływie timeoutu może on zostać zwolniony. Domyślna funkcja weak zwraca false dla dotychczasowych sterowników.

Przy własnym DMA nadpisz słabą funkcję `master_modbus_tx_failed()` lub `slave_modbus_tx_failed()` w obiekcie pobieranym przez inicjalizację. Utrzymaj informację o błędzie do następnego `send` lub `init`. Prywatne funkcje `master_baud_rate_is_correct()` i `slave_baud_rate_is_correct()` pozwalają portowi sprawdzić prędkość. Dostarczone porty wymagają obsługi symboli weak przez GCC lub Clang.

Zmieniaj ustawienia tylko przy bezczynnym porcie i pustej kolejce. STM32 wyłącza UE i ustawia ponownie parzystość oraz bity stopu.

## Podstawa czasu

Według `doc/Modbus_over_serial_line_V1_02.pdf` przy 9600 baud i 11 bitach znak trwa 11/9600 s. Sprawdź przerwę 1,5 znaku (około 1,72 ms) i rozdzielenie ramek 3,5 znaku (około 4,01 ms). Powyżej 19200 baud przyjmij odniesienia 750 i 1750 µs. Uwzględnij czas wykrycia bezczynności UART przed startem timera. Na STM32 po RTO odmierz pozostałą część 3,5T. Sprawdź zaokrąglenia na przewodzie.

Zarejestruj RX, TX i DE analizatorem. Wymuś przerwy po obu stronach każdego progu i sprawdź następną poprawną ramkę. Osobno zmierz milisekundowy timeout mastera.

Przy odbiorze użyj `modbus_RTU_store_byte()`. Przy false (brak bufora lub odebrano już 255 bajtów) zgłoś błąd ramki i zaczekaj na przerwę.
