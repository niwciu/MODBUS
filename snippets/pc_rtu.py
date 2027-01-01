"""Bench-only Modbus RTU client for the documented G474RE slave."""
import argparse
import struct
import time


def crc16(data):
    crc = 0xffff
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0xa001 if crc & 1 else 0)
    return crc


def frame(unit, function, address, value):
    body = struct.pack(">BBHH", unit, function, address, value)
    return body + struct.pack("<H", crc16(body))


def decode(reply, unit, function):
    if len(reply) < 5 or crc16(reply[:-2]) != int.from_bytes(reply[-2:], "little"):
        raise ValueError("Invalid response length or CRC")
    if reply[0] != unit:
        raise ValueError("Wrong slave ID")
    if reply[1] == (function | 0x80) and len(reply) == 5:
        raise ValueError(f"Modbus exception 0x{reply[2]:02x}")
    if reply[1] != function:
        raise ValueError("Wrong response function")
    if function == 3 and len(reply) == 7 and reply[2] == 2:
        return int.from_bytes(reply[3:5], "big")
    if function == 1 and len(reply) == 6 and reply[2] == 1:
        return bool(reply[3] & 1)
    if function == 5 and len(reply) == 8:
        return reply
    raise ValueError("Unexpected response length or byte count")


def transact(port, unit, function, address, value):
    request = frame(unit, function, address, value)
    time.sleep(0.005)  # Inter-frame silence at the documented 115200 baud
    port.reset_input_buffer()
    port.write(request)
    port.flush()
    header = port.read(3)
    if len(header) != 3:
        raise TimeoutError("No complete response header")
    remaining = 2 if header[1] & 0x80 else {1: 3, 3: 4, 5: 5}[function]
    response = header + port.read(remaining)
    if len(response) != 3 + remaining:
        raise TimeoutError("Incomplete response")
    result = decode(response, unit, function)
    if function == 5 and result != request:
        raise ValueError("FC05 echo mismatch")
    return result


def self_test():
    assert frame(1, 3, 0, 1).hex() == "010300000001840a"
    body = bytes.fromhex("01030207d1")
    assert decode(body + struct.pack("<H", crc16(body)), 1, 3) == 2001
    bad = body + b"\x00\x00"
    try:
        decode(bad, 1, 3)
    except ValueError:
        pass
    else:
        raise AssertionError("Corrupt CRC was accepted")
    print("CRC, request and response checks passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="USB RS-485 adapter, e.g. /dev/ttyUSB0")
    parser.add_argument("--expected", type=int, default=2001)
    parser.add_argument("--write-coil", action="store_true", help="Explicitly allow test coil 21 to toggle")
    parser.add_argument("--dry-run", action="store_true", help="Check protocol encoding without hardware")
    args = parser.parse_args()
    if args.dry_run:
        self_test()
        return
    if not args.port:
        parser.error("--port required unless using --dry-run")
    import serial
    with serial.Serial(args.port, 115200, bytesize=8, parity=serial.PARITY_NONE,
                       stopbits=serial.STOPBITS_TWO, timeout=1) as port:
        actual = transact(port, 1, 3, 0, 1)
        if actual != args.expected:
            raise ValueError(f"Expected {args.expected}, received {actual}")
        print(f"FC03 address 0: {actual} (PASS)")
        if args.write_coil:
            initial = transact(port, 1, 1, 21, 1)
            try:
                transact(port, 1, 5, 21, 0 if initial else 0xff00)
                if transact(port, 1, 1, 21, 1) == initial:
                    raise ValueError("Coil did not change")
                print("FC05 coil 21 and FC01 read-back (PASS)")
            finally:
                transact(port, 1, 5, 21, 0xff00 if initial else 0)
            if transact(port, 1, 1, 21, 1) != initial:
                raise ValueError("Coil restore failed")
            print("Coil restored (PASS)")


if __name__ == "__main__":
    main()
