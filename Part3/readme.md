# RasPi-FPGA Part 3

Part 2 used the TC358743 HDMI-CSI2 chip in a C790 module to convert HDMI from an FPGA to a valid CSI-2 stream, but are there other good alternatives? Why can't an FPGA generate the CSI-2 stream itself? (Answer: it can, but can it be done without heavy software tools, vendor IP, and licensing costs?)

In the Amiga world, there is a nice project called [PiStorm](https://pistorm.github.io/) which replaces the CPU in an Amiga computer with a Raspberry Pi (typically a 3A+) which emulates the 680X0 cpu. An addition to this project is the [Framethrower](https://github.com/PiStorm/Framethrower_Denise). The Framethrower catches the Amiga's original video, converts it to a CSI-2 stream, and sends it across a ribbon cable to the PiStorm CSI port. (This enables the PiStorm to pass through original graphics onto its own HDMI output - a very nice feature for those in the retro-Amiga world!)

The PiStorm and Framethrower projects are on github, created by Michal Schulz. Credit goes to him for creating these products which have given many hours of joy to those in the retro Amiga world. If you appreciate his work, you can donate on one of his links (e.g. [PiStorm Link](https://github.com/PiStorm/pistorm32-lite-hardware) at the bottom of the page) - I did.

I decided to examine the Framethrower to see if it could serve as the basis of an approach to feed data into the CSI port of a Raspberry Pi 5 without needing a chip such as the TC358743.

Since the PiStorm is released under the MIT license, my work here in Part 3 inherits the MIT license.

Complete documentation of the experiments is in the [documentation](./docs/Introduction.md).

## TL;DR Summary (Valid September 2026)

(This was performed with Raspberry Pi OS released on 15 Sept 2026, 64-bit, kernel version 6.18.50, Debian version 13 (trixie).)

A RP2350, with this modified firmware, can successfully send CSI-2 streams into a Raspberry Pi 3A+, 4, and Zero W. Attempts to capture a test pattern via CSI-2 on a Raspberry Pi 5 failed (so far). It is assumed that the RP1 has stricter requirements on the Mipi stream than the previous Raspberry Pi Models, which used the Broadcom Mipi ports instead. It is assumed that the RP1 chip is blocking the stream from the RP2350 at the hardware level. Further progress may require: digging deeper into kernel debugging, scoping signal timing, most certainly modifying the RP2350 firmware, and possibly producing an FPGA board. Given that a TC358743 HDMI-CSI2 chip is available on a PCB for $20, rather than invest time in the aforementioned activities, the decision was made to pause this part of the project and come back to it at a later time.

