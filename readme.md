# RasPi_FPGA

<a id="readme-top"></a>
RasPi_FPGA is a master project encapsulating all of my open source and open hardware projects that connect a FPGA (Lattice ice40HX4K and ECP5) to the Raspberry Pi 4 and Raspberry Pi 5 for real-time (relatively high-speed) data transfer via GPIO (primarily) and sometimes HDMI/CSI-2, USB, and PCIe. The goal is to achieve a data rate of 100 bytes every 20us - a total of 5MBps.

[Part 1](./Part1/readme.md) Raspberry Pi 4 with Lattice ice40HX4K FPGA using GPIO.

[Part 2](./Part2/readme.md) Raspberry Pi 5 with Lattice ECP5 FPGA using HDMI and CSI2.

[Part 3](./Part3/readme.md) Raspberry Pi 3A+,4,Zero W, and 5 with 'Framethrower' (RP2350) CSI2.

[Part 4](./Part4/readme.md) Raspberry Pi 5 with Lattice ECP5 FPGA using RIO (GPIO).

[Part 5](./Part5/readme.md) Raspberry Pi 5 with Lattice ECP5 FPGA on PiGA3 board.

[Part 6](./Part6/readme.md) Raspberry Pi 5, PiGA3 board (ECP5 FPGA), and 2MB PSRAM.

| Part | FPGA        | IO       | 8-bit Data Rate | 16-bit data rate |
| ---- | ----------- | ---------|---------------- | ---------------- |
| 1    | ice40HX4K   | GPIO     | 5 MBps          | 10MBps           |
| 2    | ECP5        | HDMI/CSI | 55 MBps         |-                 |
| 3    | RP2350      | HDMI/CSI | -               |-                 |
| 4    | ECP5        | GPIO     | 12.8 MBps *     |18.28MBps *       |
| 5**  | ECP5        |          |                 |                  |
| 6    | ECP5        | GPIO     | 6.4 MBps ***    |-                 |

.* Requires booting to text-mode. GUI desktop causes ~0.02% errors.

** Only tested FPGA configuration.
  
*** Works under desktop GUI - survives large graphics DMA interruptions, not tested for maximum data rate.
