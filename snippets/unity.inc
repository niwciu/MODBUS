cmake -S test/modbus -B test/modbus/out -G Ninja
cmake --build test/modbus/out
ctest --test-dir test/modbus/out -V
