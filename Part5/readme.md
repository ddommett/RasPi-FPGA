# RasPi-FPGA Part 5 - Raspberry Pi 5 and PiGA3

It was time to create my own PCB layout containing a Lattice ECP5 FPGA that included a 40-pin GPIO interface for configuration/communication and lots of extra general purpose I/O (no USB, HDMI etc.), and connect this custom board to a Pi 5.

The open source Kicad files for the PCB layout are in [PiGA3](./PiGA3/readme.md)

The goal was to use JTAG to configure the FPGA via the Pi 5 GPIO (and therefore eliminate the need for a USB cable). Software to configure the FPGA is in [documentation](./docs/Introduction.md) (includes a simple example FPGA firmware file).

(This was performed with Raspberry Pi OS released on 15 September 2026, 64-bit, kernel version 6.18, Debian version 13 (Trixie).)


