cmake -S test/modbus -B test/modbus/out -G Ninja
cmake --build test/modbus/out
./test/modbus/out/modbus_test -v
