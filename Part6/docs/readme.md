# RasPi-FPGA Part 6 - Raspberry Pi 5 and PiGA3

[Back to Main Part 6](../readme.md)

The PiGA3 contains a 2MB PSRAM chip to be used as a FIFO buffer. With 2MB, a time interruption of 330ms can be accommodated.

The firmware in the fpga (from Part 4) was modified - the internal 64KB FIFO was removed and modules were added to use the external 2MB PSRAM in 4-bit mode. The 2MB PSRAM is wrapped in a verilog module which creates read/write ping-pong buffers. The modules which generate 'dummy' sensor data will write to a staging buffer (128 bytes), which is then written into the PSRAM. Whenever there is data available in the PSRAM (and there is room in the read staging buffers), other code will read data out of the PSRAM and into a read staging buffer. When there is valid data in a read staging buffer, the Pi 5 will be signaled that it can read that data. While the Pi 5 is reading from one read staging buffer, the fpga firmware can be filling up the other read staging buffer from the PSRAM. The read/write staging buffers can hold two 128-byte packets; the PSRAM can hold 16,384 packets.

<div align="center">
  <a>
    <img src="../images/FPGA_logic.png" alt="FPGA and 2MB PSRAM." width="800" >
  </a>
</div>

To simulate the FPGA firmware:

```
cd fpga
iverilog -g2012 -o sim.vvp aps1604m_2mb_fifo.sv aps1604m_qpi_burst128.sv aps1604m_staging_wrapper.sv aps1604m_model.v gendata8.sv fillfifo.sv go.sv synchronizer.sv heartbeat.sv top.sv sim_stubs.v sim_pio.v tb1.v
vvp sim.vvp
/usr/bin/gtkwave dump.vcd
```

To make the FPGA firmware (create a bitstream file):

```
cd fpga
make build
```

Copy the bitstream.bit file into the 'app' directory.

The software is almost identical to that of parts 4 and 5 merged together. It will configure the FPGA with a hard-coded file 'bitstream.bit' and then it will start communicating with the FPGA to receive 128-byte packets. The 'make' command will generate two warnings because piolib.h is not fully C++ compliant (that is OK).

```
cd app
make
./bin/app INF
```

<div align="center">
  <a>
    <img src="../images/Part6_2MB_FIFO_Success.png" alt="The communications are successful." width="800" >
  </a>
</div>

The above image shows the communications running successfully. During the run time, the Chrome web browser was started (in Part 4 this always would create DMA interrupts that would cause the 64KB FIFO to overflow). In spite of user activity on the GUI desktop, the communications have no errors. Finally, this has achieved a 6.4MBps data transfer rate with 0% errors while running under a GUI desktop (Wayland) with user activity!

[Back to Main Part 6](../readme.md)
