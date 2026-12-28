project=examples/STM32G474RE_MODBUS_SLAVE
cmake -S "$project" -B "$project/out" -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build "$project/out" --verbose
