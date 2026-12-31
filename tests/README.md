# wolfHAL Test Suite

## Hardware Tests

### Building

```
make BOARD=<board>
```

Each board defines its supported tests in `boards/<board>/board.mk`. The output binary
is placed in `build/<board>/`.

### Selecting Tests

By default, all supported tests for the specified board will be built. Override
the `TESTS` variable to build a subset:

```
make BOARD=stm32wb55xx_nucleo TESTS=gpio
make BOARD=stm32wb55xx_nucleo TESTS="gpio uart"
```

### Test Structure

Tests are organized by device type:

```
tests/
  main.c          # Test runner entry point
  test.h          # Test macros (WHAL_ASSERT_EQ, WHAL_TEST, etc.)
  Makefile
  gpio/
    test_gpio.c          # Generic API tests
    test_<platform>_gpio.c  # Platform-specific tests
  clock/
    test_<platform>_clock.c # Clock has no generic API — only platform tests
  ...
```

Each device directory contains:

- `test_<device>.c` — Generic tests that exercise the wolfHAL API.
- `test_<platform>_<device>.c` — Platform-specific tests. These are
  automatically detected and compiled when building for the matching board.

Clock is a board-level driver with no generic API, so the `clock/` directory
contains only platform-specific tests.

Board support (device instances, linker scripts, etc.) lives in the top-level
`boards/` directory. See [boards/README.md](../boards/README.md) for details.

### Peripheral Devices

External peripheral drivers (SPI-NOR flash, SD cards, IMUs, etc.) are opt-in.
Enable them using the `PERIPHERALS` variable when building:

```
make BOARD=stm32wb55xx_nucleo PERIPHERALS="spi_nor_w25q64"
make BOARD=stm32wb55xx_nucleo PERIPHERALS="bmi270" TESTS="bmi270"
make BOARD=stm32wb55xx_nucleo PERIPHERALS="spi_nor_w25q64 bmi270"
```

Peripheral devices are automatically tested by their matching test suite (e.g.,
`flash` tests iterate all entries in `g_peripheralFlash[]`, `bmi270` tests
use `g_peripheralSensor[]`).

### Peer Tests

Some tests need a second board. They live in `test_<device>_peer.c`, are left
out of every board's default `TESTS`, and run against the firmware in
`peer/<device>/` on the second board. The test board does all the checking and
printing; the peer only follows its commands.

The `ieee802154_peer` tests send those commands over the radio, so the peer
needs only power. Flash it once, then build and flash the tests on the other
board. `RADIO=1` needs libraries that `fetch_blobs.sh` downloads; see
[boards/README.md](../boards/README.md#radio-support).

```
../boards/esp32c6_xiao/fetch_blobs.sh
make -C peer/ieee802154 BOARD=esp32c6_xiao
make clean
make BOARD=esp32c6_xiao RADIO=1 TESTS=ieee802154_peer
```

The peer's LED is on while it is ready. Keep only one pair of boards in range at
a time, since every pair uses the same channel and addresses. If the peer does
not answer, the first test fails and the rest are skipped.

## Core Tests

Host-side unit tests (bitops, dispatch, endian, reg, timeout) live in `core/`
and build with the native compiler:

```
cd core && make && make run
```

## Sim Tests

Host-side tests that drive a driver against a simulated device, and so cannot
run on a target, live in `sim/`, one directory per driver class (`sim/rot/`
for the TS50x root of trust). They build with the native compiler:

```
cd sim && make && make run
```

## QEMU Tests

The `versal2_vek385` board runs the hardware tests on QEMU 10.1 or later
(`amd-versal2-virt` machine, Micron MT35XU02G OSPI flash model). Results
print on UART1. Its `TESTS` include `pl011_uart` (`uart/test_pl011_uart.c`,
the PL011 driver against an emulated register block) and the OSPI
platform tests, which run on QEMU's OSPI controller, OSPI DMA and flash
models (and on the board): `spimem/test_versal2_spimem.c`,
`dma/test_versal2_dma.c` and `flash/test_versal2_flash.c`. The PL011
platform tests use UART0 in loopback; the flash tests use the last 256 KB
of the OSPI flash:

```
make BOARD=versal2_vek385
make BOARD=versal2_vek385 qemu QEMU=/path/to/qemu-system-aarch64
```

The `imx6q_sabrelite` board runs on QEMU only (`sabrelite` machine, i.MX6Q,
in `qemu-system-arm` 8.2 or later). Its console is UART1 on the i.MX UART
driver (`imx_uart`), so every result goes through that driver on QEMU's UART
model. Its `TESTS` are `uart`, with the platform tests on UART2
(`uart/test_imx6q_uart.c`), and `imx_uart` (`uart/test_imx_uart.c`, the
driver against an emulated register block):

```
make BOARD=imx6q_sabrelite
make BOARD=imx6q_sabrelite qemu
```
