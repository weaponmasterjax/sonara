# Sonara

Sonara is a Linux control panel for the final ZE3000 SV headphones (WuQi chipset), built with Qt6 Widgets and Qt Bluetooth.
The wire protocol was worked out from the vendor's Android app (final CONNECT 1.7.11) and verified on real hardware
(RFCOMM channel 1, SPP UUID 1101). The UI is in Chinese.

## Features

- ANC modes: off / active noise cancelling / ambient / wind-noise reduction
- 7-band equalizer (+/-6 dB) with presets
- Touch control, gaming mode, multipoint, voice prompt tone and language
- Battery level (left/right) and serial number

Firmware update is not supported.

## Build

    sudo apt install qt6-base-dev qt6-connectivity-dev cmake g++ ninja-build
    cmake -S . -B build -G Ninja && cmake --build build
    ctest --test-dir build        # protocol unit tests
    ./build/sonara                # pair and connect the headset first (bluetoothctl)

Debian package: `./packaging/build-deb.sh` produces `dist/sonara_<version>_amd64.deb`.

Set `SONARA_DEBUG=1` to show the raw TX/RX log. `sonara --shot out.png` saves a screenshot and exits.

## Protocol

Raw bytes over RFCOMM, no outer framing.

    frame: [seq (0-15), cmd, type, 1, len, data...]
    type:  1 = request, 2 = response, 3 = notify

| cmd   | meaning              | data                                                |
|-------|----------------------|-----------------------------------------------------|
| 50    | read serial number   | 19 bytes                                            |
| 65    | read battery (also pushed as notify) | left, right percent (>100 = not present) |
| 53/54 | get/set noise control| 0 = off, 1 = ANC, 2 = ambient, 3 = wind-noise reduction |
| 51/52 | get/set EQ           | 7, bank, 7 gains; gain dB = -6 + 0.5 * v (12 = 0 dB) |
| 66/67 | get/set EQ bank      | bank                                                |
| 55/56 | gaming mode          | 0/1                                                 |
| 57/58 | multipoint           | 0/1                                                 |
| 59/60 | prompt language      | 0 = English, 1 = Japanese                           |
| 61/62 | prompt tone          | 0/1                                                 |
| 63/64 | touch control        | 0/1                                                 |

After a setter is acknowledged, the vendor app re-reads the value; Sonara does the same.
Writes need roughly 100 ms spacing.

Debugging helper: `python3 tools/probe.py [MAC] [channel,list]`
