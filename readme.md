# RasPi_FPGA

RasPi_FPGA is a master project encapsulating my open source and open hardware projects that connect a FPGA (Lattice ice40HX4K and ECP5) to the Raspberry Pi 4 and Raspberry Pi 5 for real-time (relatively high-speed) data transfer via GPIO (primarily) and sometimes HDMI/CSI-2, USB, and PCIe. 

<div align="center">
  <a>
    <img src="./Part5/images/PiGA3_Circuit.jpg" alt="PiGA 3 Circuit Board" width="600" >
  </a>
</div>

The goal is to achieve a data rate of 100 bytes every 20us - a total of 5MBps. The PiGA3 board (pictured above), combined with the software in [Part 6](./Part6/readme.md) performs reliably with a Raspberry Pi 5 - maximally open source, low cost, nicely-featured FPGA, zero errors, robust at 6.4MBps (up to 18MBps), long product lifetime, standard Linux kernel, and minimal dependencies and software complexity. 

| Part                          | Pi         | FPGA         | IO            | 8-bit Data Rate | 16-bit data rate |
| ----------------------------- | ---------- | ------------ | --------------|---------------- | ---------------- |
| [Part 1](./Part1/readme.md)   | 4          | ice40HX4K    | GPIO          | 5 MBps          | 10MBps           |
| [Part 2](./Part2/readme.md)   | 5          | ECP5         | HDMI/CSI      | 55 MBps         |-                 |
| [Part 3](./Part3/readme.md)   | 3A+,4,0W,5 | RP2350       | HDMI/CSI      | -               |-                 |
| [Part 4](./Part4/readme.md)   | 5          | ECP5         | GPIO (RIO)    | 12.8 MBps *     |18.28MBps *       |
| [Part 5](./Part5/readme.md)** | 5          | ECP5 (PiGA3) |               |                 |                  |
| [Part 6](./Part6/readme.md)   | 5          | ECP5 (PiGA3) | GPIO (+PSRAM) | 6.4 MBps ***    |-                 |

.* Requires booting to text-mode. GUI desktop causes ~0.02% errors.

** Only tested FPGA configuration.
  
*** Works under desktop GUI - survives large graphics DMA interruptions, not tested for maximum data rate.

The software demonstrating the communications appears rather boring on its own. (Here is a picture of the software in Part 6 verifying error-free communications at 6.4MBps under a Wayland desktop.) 

<div align="center">
  <a>
    <img src="./Part6/images/Part6_2MB_FIFO_Success.png" alt="Software running at 6.4MBps under Wayland." width="600" >
  </a>
</div>

Scope pictures of the electrical signals are more exciting. Below is an example scope image of software communicating with an ECP5 FPGA at 12.8MBps.

<div align="center">
  <a>
    <img src="./Part4/images/4A-8Bit-FIFO-12.8MBps-02.png" alt="12.8MBps (8-bit wide)" width="600" >
  </a>
</div>

Most visually interesting are the pictures of the desktop when stress-testing software by loading memory, I/O, CPU, and GPU:

<div align="center">
  <a>
    <img src="./Part2/images/jellyfish.png" alt="Stress testing." width="600" >
  </a>
</div>



