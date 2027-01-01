# MODBUS · Od płytki do aplikacji

![MODBUS — biblioteka C dla systemów wbudowanych, Master, Slave i Bridge](assets/modbus_banner.png)

[Kandydat do wydania v0.1.0](changelog.md) · [Migracja](migration.md)

Najpierw odczytaj znaną wartość. Wymieniaj po jednej warstwie i po każdej zmianie powtórz odczyt. Masz już zgodny sterownik? Zacznij od kroku 3.

<div class="path"><a href="run/"><small>01</small>Uruchom przykład</a><a href="port/"><small>02</small>Przenieś sterownik</a><a href="link/"><small>03</small>Dołącz bibliotekę</a><a href="roles/"><small>04</small>Połącz aplikację</a></div>

## Gdzie są dane?

<div class="bus"><span>UART / ISR</span><b>→</b><span>RTU · CRC</span><b>→</b><span>PDU · FC03</span><b>→</b><span>hreg_data[0]</span></div>

Sterownik zbiera bajty. RTU wyznacza granice ramki i sprawdza jej integralność. Kod funkcji wybiera operację na danych aplikacji. Gdy wynik jest błędny, sprawdź kolejno te granice.

[API](api.md) · [EN / PL · Lista plików](inventory.md) · [Unity](testing.md)
