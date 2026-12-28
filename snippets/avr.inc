project=examples/ATmega328P_MODBUS_SLAVE
cmake -S "$project" -B "$project/out" -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build "$project/out" --verbose
