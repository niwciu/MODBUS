# Migracja i warunki wydania

**Publikacja wymaga zgody opiekuna. Fizyczne testy HIL planujemy później. Nie blokują CI ani wydania.**

## Przeniesienie sterowników do CMake

1. Zachowaj publiczne API, obiekty danych i callbacki aplikacji. Usuń z listy źródeł poprzednie implementacje sterowników oraz ręcznie wpisane źródła biblioteki.
2. [Skopiuj port](port.md) i przenieś ustawienia sprzętowe do `modbus_driver_config.h`. Zastąp `MASTER_USE_DMA` i `SLAVE_USE_DMA` wyborem IRQ/DMA. Zamiast `*_USART_DE_HW_CONTROLL` wybierz SW/HW. Stare makra nie wybierają już źródeł.
3. Usuń bezpośrednie dołączanie `modbus.cmake`. Użyj `add_subdirectory` i `target_link_libraries` z `modbus_lib`. [Podłącz target](link.md) w CMake 3.20+. Na G474 sprawdź żądania TX DMAMUX dla USART1–3 oraz UART4–5 (25, 27, 29, 31, 33). Sprawdź [piny DE zależne od trybu](targets.md) przed zmianą okablowania. Dla G070 w mostku DMA slave’a używa DMA1 Channel1.

## Przeniesienie aplikacji

1. Zmień ścieżki biblioteki z `src` na `lib/modbus` w konfiguracji kompilacji, IDE i analizatorach. Zachowaj `examples/src` dla aplikacji. Wyczyść katalog wynikowy i [dołącz modbus_lib](link.md).
2. Dostosuj prototypy, funkcje pośrednie i atrapy obu inicjalizacji. Wynik zmienił się z `void` na `e_modbus_init_t`. Kontynuuj po `MODBUS_INIT_OK`. Osobno zgłaszaj `MODBUS_INIT_INVALID_ARG_ERR` i `MODBUS_INIT_DRIVER_INIT_ERR`. Unikaj ponownej inicjalizacji aktywnej roli.
3. Zmień `fun_conde` na `fun_code` w obsłudze odpowiedzi, błędów i inicjalizatorach struktur. Porównaj z `modbus_public_type.h`.
4. Uzgodnij sygnaturę wysyłania z `volatile const modbus_buf_t *tx_msg`. W `modbus_req_resp_t` pole `data` wskazuje na bajty volatile, a `len` jest volatile. Popraw sygnatury zamiast usuwać kwalifikatory rzutowaniem. Osobno sprawdź synchronizację ISR z pętlą.
5. Przelicz czas i RAM. Przy 9600 baud i 11 bitach na znak sama transmisja 25 bajtów trwa około 28,6 ms. Sprawdź początek i koniec odmierzania domyślnych 1000 ms. Na AVR przeanalizuj mapę linkera i zmierz szczyt stosu z zagnieżdżonymi przerwaniami.

## Zmiany w b78f143

Odrzucone init zachowuje aktywną konfigurację. Sprawdź długości przed zapisem oraz funkcję, liczbę bajtów i echo w odpowiedzi. Raporty FC05/06 mają ilość 1. Timeout zmienił się z 20 na 1000 ms i obejmuje całą odpowiedź z ciszą RTU. Wywołuj `update_modbus_master_timout_timer()` co 1 ms. Oba porty mostka mają ID 1 na osobnych magistralach. Oba mostki używają SysTick. Sprawdź TIM7_LPTIM2_IRQHandler na G070RB.

Slave AVR korzysta z lokalnego `Core/Inc/modbus_config.h` z 22 cewkami i 20 pozycjami każdej pozostałej tabeli. Raport kompilacji Release podaje 1390 B statycznie / 658 B wolnych dla slave oraz 1676 B statycznie / 372 B wolnych dla mastera. Zmierz głębokość stosu z przerwaniami.

W kolejnym etapie wykonaj [testy na stanowisku](testing.md), zmierz odstępy RX, DE i DMA, potwierdź zegary, piny i zachowanie mostka po przerwaniu łączności.

Sterowniki zerujące callbacki w `init` działają bez zmian. Jeśli zakładasz wcześniejszą rejestrację, wybierz ją jawnie dla każdej roli według [kontraktu sterownika](driver.md). Sprawdź [warunki ponownego init](api.md).
