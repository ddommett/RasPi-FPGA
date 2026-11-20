# RasPi-FPGA Part 4 - Raspberry Pi 5 and GPIO

[Back to Main Part 4](../readme.md)

## FIFO - 112KB Deep

The FIFO inside the FPGA was increased until it used all 56 of the embedded RAM blocks inside the ECP5 chip (LFE5U-25). This was 114,688 bytes or 112KB and should cover an interruption of 17.9ms.

It took about 1.5 minutes of clicking tabs in a web browser to cause an error and lose data!

This exceeds the current FPGA capabilities to buffer our way around GUI interruptions to the DMAs!

If 112KB of FIFO is insufficient, the idea of using a complicated DMA approach and using the 64KB shared RAM between the RP1 and CPU also seems likely to be insufficient. Afterall, what are the chances that 176KB is a large enough buffer?

The Icepi Zero *does* have a 32MB SDRAM on board. So it would be possible to design a SDRAM controller in the FPGA and use a 32MB external FIFO. That requires staging buffers for reads/writes and refresh cycles but is doable since the premise is that every 20us, 128 bytes would be burst written into the SDRAM, leaving enough time that multiple 128-byte packets could burst read out if the FIFO is not empty. When interrupts occur in our DMA cycles, it should be possible to empty the external FIFO faster than it is filling up (assuming the interrupts to our DMAs are not excessive). But honestly, isn't it easier at this stage to just say "operate without a desktop GUI" for an application like this? If it was necessary to design for using an external FIFO, something like a PSRAM could be preferential to minimize complexity and PCB routing (well suited to FIFO, and this application is not performing random reads/writes to memory locations).

As another side diversion, let's go back to the standard kernel and see *how* fast we can run the communications between the FPGA and Pi 5, see [Next Link](./4A-8Bit-FIFO-21MBps.md).

[Back to Main Part 4](../readme.md)
