# RasPi-FPGA Part 4 - Raspberry Pi 5 and GPIO

Can a Raspberry Pi 5, running Linux, gather 100 bytes from real-world sensors every 20us (5MBps) without any loss of data by using the GPIO?

YES! (But the Raspberry Pi 5 cannot use the same approach as the Pi 4.)

Using a 'bit-banged' software approach similar to [Part 1](../Part1/readme.md), the ~1us it takes to perform a single PCIe read cycle limits the data throughput to approximately 795KBps.

Using the Pi 5's RP1, PIO state machines, and DMA transfers, an 8-bit wide bus on the GPIO pins achieved 12.8MBps, and a 16-bit wide bus achieved 18.28MBps.

Complete documentation of the rationale, experiments, and projects, is in the [documentation](./docs/Introduction.md).

## TL;DR Summary (Valid November 2026)

Use the [Icepi Zero](https://github.com/cheyao/icepi-zero) (with an onboard Lattice ECP5 FPGA), to feed data at a high data rate into a Raspberry Pi 5 via the GPIO interface.

(This was performed with Raspberry Pi OS released on 15 September 2026, 64-bit, kernel version 6.18, Debian version 13 (Trixie).)

Multiple projects were built to test the capabilities of the Pi 5 and the GPIO. The following table summarizes their features and performance.

| Approach | Width (bits) | FIFO | DMA | Data Rate | Max. Data Rate | Error(%) | No-GUI Error(%) |
| -------- | ------------ | ---- | --- | --------- | -------------- | -------- | --------------- |
| bit-bang | 8            |  No  | No  |   795KBps |   795KBps      |  87%     | 87%             |
| DMA      | 8            |  No  | Yes |   6.4MBps |   6.4MBps      |  2%      | 2%              |
| Dual DMA | 8            |  No  | Dual|   6.4MBps |   12.8MBps     |  0.1%    | 0%              |
| FIFO+DMA | 8            | 64KB | Yes |   6.4MBps |   12.8MBps     |  0.02%   | 0%              |
| FIFO+DMA | 16           | 64KB | Yes |   6.4MBps |   18.28MBps    |  -       | 0%              |

The 'Error' column in the above table refers to running the designs when booting to a GUI desktop (Wayland or X11). The 'No-GUI Error' column refers to running the designs when just booting to the text-mode terminal. 

If a project needs a data rate on the Pi 5 GPIO that exceeds an SPI interface (20MHz ~ 2.5MBps theoretical), it is not viable to use a simple/custom 'bit-banged' software approach with a Pi 5.

It is necessary to use DMA transfers to achieve any significant data rate across the PCIe bus in order to access the GPIO pins handled by the RP1 chip. Due to system-wide DMA transfer interruptions while running under a GUI desktop, it was **not** possible to avoid loss of data with a 64KB FIFO in the FPGA (which could cover 10ms interruptions in this example). When booting to text mode only, it **was** possible to achieve an error-free data stream.

Without an external FIFO in the FPGA, using dual DMAs in a 'ping-pong' design, performed remarkably well at catching real-time data (128 bytes every 20us to a maximum of 128 bytes every 10us). 

With a FIFO in the FPGA, able to buffer data when the Pi 5 was unable to service the data in real-time, the DMA transfers performed even better.

The problem with most of these approaches is that they rely on DMA for speed and throughput, *but* DMA transfers can be interrupted by other DMAs from other drivers in the system. The graphics drivers when running a GUI desktop are heavy users of the DMA system and therefore could produce interruptions to the DMA cycles that interrupted the communication stream for periods longer than 10ms.

While it would be possible to explore further examples to completely mitigate the DMA interruptions under a GUI desktop (such as a larger FIFO or hacking at the kernel level), this project did not attempt that here.

In text-mode, it is quite easy to achieve up to 12.8MBps data rate with an 8-bit bus without errors on the GPIO. To do so, install piolib and pioasm as shown in [Install piolib/pioasm](./docs/42-No-FIFO.md), and then use firmware and software as shown in [6.4MBps FIFO example](./docs/48-8Bit-FIFO-6.4MBps.md) or [12.8MBps FIFO example](./docs/4A-8Bit-FIFO-21MBps.md).

Unfortunately, for those familiar with the Secondary Memory Interface (SMI - undocumented and reverse-engineered) on the Pi 4 etc., this is under-whelming, as the SMI can be clocked at 100MHz and easily allows for 25MBps (and apparently up to 80MBps?). **BUT** it is demonstrated here that the Pi 5 *can* outperform the *"supported"* GPIO functionality of the Pi 4 while using the standard OS kernel, modern device-tree/overlays, open source tools, cheap FPGAs, and user-space programming (no kernel-mode code/drivers).

(Side note: the Pi 5 has the hardware crypto extensions which allow us to calculate CRCs in hardware at very fast speeds, and even encryption (such as AES) at hardware speeds, again offloading the main CPU!)

It is doubtful that we shall see a future Pi with an exposed SMI. It is assumed that the Raspberry Pi Foundation and Raspberry Pi Holdings plc are guiding their community to a more 'mature' design for high-performance applications. ('Mature' may not be as simple or friendly to the DIY'er, hobbyist or small engineering company.) They provide the Raspberry Pi community with a modern design of hardware and software, which requires the use of such things as DMA for good performance. Quite possibly they assume that any project requiring bandwidth beyond what was achieved here (12.8-18.28MBps) will have the resources to produce something akin to a PCIe design. 


