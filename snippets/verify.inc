python3 test/driver/check_firmware.py
python3 test/driver/check_config.py
python3 test/driver/check_matrix.py
(cd test/__embedded_target_manager && python3 target_manager.py -c CI.yaml)
cmake -S test/modbus -B build-sanitized -GNinja -DMODBUS_SANITIZERS=ON
cmake --build build-sanitized
ctest --test-dir build-sanitized --output-on-failure
mkdir -p reports/doxygen && (cd doc && doxygen Doxyfile)
