# RasPi-FPGA Part 4 - Raspberry Pi 5 and GPIO

[Back to Main Part 4](../readme.md)

## Bit-bang bytes from FPGA to Pi 5

The initial approach here is very similar to the approach used in [Part 1](../../Part1/readme.md). This involves writing firmware for the FPGA, which will produce 128 bytes of data every 20us, and this data will be read by a user application via a 'custom' parallel bus on the GPIO pins. The software will directly control the GPIO pins via memory mapped registers using a custom bit-banged approach.

### Create the FPGA Bitstream

Go into the [fpga](../fpga) folder and build the first project (should create a bitstream1.bit file):

```
cd fpga
make build N=1
```

Connect a USB cable from the Pi 5 to the USB connector on the Icepi Zero that is closest to the HDMI connector. Configure the FPGA:

```
make N=1
```

If all is well, the first LED should flash (about once a second). The FPGA is now generating 128 bytes of data every 20us. When data is ready, the FPGA informs the Pi 5 that data is available by pulling the frame signal high (on the GPIO); the Pi 5 must pulse the R_EN signal to clock each byte out of the FPGA. The FPGA numbers each packet sequentially. If a 20us period passes before the Pi 5 can read the data, data will be lost, and this can be verified by checking if we receive sequentially numbered packets with no gaps.

### Build the User App

Go into the [app](../app) folder and make the first project (executable files appear in the bin subfolder):

```
cd app
make app1
```

Note -  the GPIO is accessed differently on the Pi 5 than all previous Pi versions - the pins must be set to the alternative function 'RIO' (registered IO). So while the overall algorithm of reading buffers remain the same as in Part 1, the setup of the pins and registers, and how they are accessed must be changed.

### Run the User App

Since mmap is used, the app must be run as sudo (press CTRL-C to quit):

```
sudo ./bin/app1 INF
```

If all is well, something like the following will be produced in the terminal:

<div align="center">
  <a>
    <img src="../images/40-Bitbang-GPIO-01.png" alt="The output of user app1." width="800" >
  </a>
</div>

## Results

Unfortunately, this is NOT good. It shows that over 87% of the packets were lost! So what's going on here? Let's take a look at some timing.

<div align="center">
  <a>
    <img src="../images/40-Bitbang-GPIO-02.png" alt="Reading a packet." width="800" >
  </a>
</div>

The above image shows the time taken for the software to read a full packet - about 161us. In the above picture the scope channels are as follows: yellow = the 'frame' signal, magenta = the 'R_EN' signal, cyan = not used, and green = the 'go' signal.

The frame signal goes high at the start of a packet, and low when the packet is completely read into the Pi. The frame signal is staying high for about 161us! (Meanwhile, it is possible to see on the green channel how many 'go' pulses are occurring during this time - that's a lot of '20us' periods getting skipped by the software. The green pulses are faint, zooming in on the image helps.). The magenta channel shows that the software is very busy toggling the R_EN line to clock data out. The next picture zooms in on the timescale.

<div align="center">
  <a>
    <img src="../images/40-Bitbang-GPIO-03.png" alt="Read pulses." width="800" >
  </a>
</div>

A single clock pulse on the R_EN line takes 1.16us! (No surprise - all internet sources warned that accessing the GPIO in this manner would suffer from the PCIe protocol where a read cycle can take approximately 1us.) The software executes a simple loop when reading bytes - (1) read byte, (2) set R_EN high, and (3) set R_EN low - that is 3 PCIe packets, and that takes 1.16us.

This is a data rate of 795KBps! It is eight times slower than the goal (6.4MBps). 

It should be possible to double the data bus to 16 parallel bits and achieve 1.59MBps. This leaves no time for the CPU to do anything else except clock bytes in from the FPGA (although this is a multi-core CPU and other cores could be processing data while one core gathers the data).

This is one of the reasons that the Pi 5 was lamented by some people when it was released, and why anything that relied upon gpio libraries was not compatible with the Pi 5 architecture. The GPIO work a little differently, and as they are on the other side of the PCIe bus rather than interfacing directly with the CPU, 'bit-banged' protocols involving the CPU and software perform poorly compared to a Pi 4. (A Pi 4, using the undocumented SMI can achieve anywhere from 25-80MBps reportedly.) Because of this hardware limitation in the Pi 5 architecture, I will not attempt to duplicate the different approaches of Part 1 (kernel module drivers, IRQs, or bare metal coding) to be more performant - none of those approaches can overcome this limitation. Nor is there a need to stress the CPU, GPU, or IO while testing.

## Conclusion

Just using 8-bit wide parallel data, [Part 1](../../Part1/readme.md) demonstrated that a bit-banged protocol on a Pi 4 could achieve 5MBps. This experiment demonstrated that a Pi 5 bit-banged protocol can achieve 795KBps. **The Pi 5 is almost an order of magnitude slower.**

## What Next?

The RP1 contains a PIO module with 4 state machines (exactly the same as those in the RP2040, RP2350 chip etc.). The RP1 also contains a second core and DMA functionality. The main CPU contains DMA, and there is 64kB of shared RAM (separate from main RAM) between the CPU and the RP1. These functions are investigated in the [next](./42-No-FIFO.md) section. 

[Back to Main Part 4](../readme.md)
