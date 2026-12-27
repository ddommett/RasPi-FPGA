# RasPi-FPGA Part 6 - Pi 5, PiGA3, and 2MB FIFO

Can a Raspberry Pi 5, running Linux, gather 100 bytes from real-world sensors every 20us (5MBps) via the GPIO without any loss of data WHILE RUNNING A GUI DESKTOP?

Yes!

Using the hardware from [PiGA3](../Part5/PiGA3/readme.md) and software in [app](./app), communications between a Pi 5 and a Lattice ECP5 FPGA are run successfully at 6.4MBps under a GUI desktop (Wayland) with zero errors. See [documentation](./docs/readme.md).

(This was performed with Raspberry Pi OS released on 15 September 2026, 64-bit, kernel version 6.18, Debian version 13 (Trixie).)
