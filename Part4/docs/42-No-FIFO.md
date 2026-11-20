# RasPi-FPGA Part 4 - Raspberry Pi 5 and GPIO

[Back to Main Part 4](../readme.md)

## Using the PIO in the RP1 - Pre-reqs

The RP1 has Programmable I/O (PIO) just like the Pi Pico products based upon the RP2040 and RP2350. Hopefully the PIO can be utilized to achieve a 6.4MBps data rate.

All of the development and experiments will henceforth use piolib.

### Install piolib

```
git clone https://github.com/raspberrypi/utils
cd utils
sudo sh prerequisites.sh
```

It is not necessary to build the whole utils project. It is only necessary to get the static '.a' libraries for pinctrl and piolib. Note that in the piolib subfolder, the 'make' command will stop with an error - this is OK as it will have already produced the needed piolib.a file.

```
cd pinctrl
cmake .
make
cd ..
cd piolib
cmake .
make
```

### Install pioasm

From https://github.com/raspberrypi/pico-sdk-tools/releases get pico-sdk-tools-2.3.1-aarch64-lin.tar.gz (or maybe a newer version). Then:

```
tar -xvf pico-sdk-tools-2.3.1-aarch64-lin.tar.gz
sudo cp  pioasm/pioasm /usr/local/bin
```

### Modify config.txt for GPIO

Edit /boot/firmware/config.txt to remove any 'dtparams' to make sure that we have access to all the GPIO. Put a '#' to comment out those lines (will need to be sudo to edit this file).

For example:

```
#dtparam=i2c_arm=on
#dtparam=i2s=on
#dtparam=spi=on
#dtparam=uart0=on
```

Once config.txt has been modified and saved, reboot.

## Using the PIO in the RP1

The folder [fpga](../fpga) contains a a second firmware program for the Icepi Zero. The second firmware does not contain a FIFO. Every 20us, it generates a buffer of 128 bytes containing a buffer number and a sequence of numbered bytes to represent data. It then sends this data out 8 pins on the GPIO and uses a 9th pin as a data clock. It simply presents the next 8 bits on the pins, then clocks the clock line high. The data rate is approximately 15MHz so that 128 bytes are clocked out in approximately 9us (leaving a 11us gap until the next buffer).

To compile this firmware and configure it into the Icepi Zero:

```
cd fpga
make build N=2
make N=2
```

The folder [app](../app) contains a C program and two PIO programs to run on the Pi 5. The first PIO program (a state machine clocked at 200MHz on the RP1) is designed to latch in a byte whenever it sees a rising edge on the data clock line from the FPGA. When a full 32-bits (4 bytes) have been latched, it will push the 32-bit word into the RX FIFO (the FIFO is 4 words deep). It is expected that a user app running on the cpu can (hopefully) read bytes from the RX FIFO very quickly. The second PIO program is just there to allow the user app to send a reset signal to the FPGA - whenever it receives a byte in the TX FIFO (sent from the user app), it writes the byte to some output pins. The user app can cause a reset of the FPGA by simply toggling the correct bit. The main C program sets up the PIO programs and starts them running on the RP1. It then uses function calls into piolib to grab buffers from the PIO (16KB at a time). It checks the data to look for errors in the data and continuity of the buffers.

Look at the simplicity of the first PIO program - 3 assembly instructions to catch a byte:

```
.program A

.wrap_target
    wait 0 pin 8        
    wait 1 pin 8        
    in pins, 8              
.wrap
```

Look at the simplicity of the second PIO program to send a byte to the FPGA (one instruction):

```
.program C

.wrap_target
    out pins, 8         
.wrap
```

To compile and run the user app (because it uses piolib instead of directly managing registers via mmap sudo is no longer needed):

```
cd app
make app2
./bin/app2 INF
```

When running, the FPGA should be flashing the LED twice, and the software should display something like the following:

<div align="center">
  <a>
    <img src="../images/42-No-FIFO-01.png" alt="Running app2." width="800" >
  </a>
</div>

## Results

It performs better than bit-banging. It lost approximately 1.9% in 9.32 seconds. This is much better than a loss of 87%, but is still unacceptable.

With the FPGA constantly sending 128 bytes every 20us, the user app will continually request a 16k buffer from the PIO RX FIFO (via function calls to piolib). If the timing were perfect, and the app requested a buffer just as the FPGA were sending the first byte of a 128 byte block, we could expect to receive exactly 128 blocks in 16k. So, in theory we could see 128 sequentially numbered packets in every DMA buffer. Then we could repeat the same request and read the next 128 sequential buffers.

The picture below shows the data clock (yellow) from the FPGA clocking 128 bytes immediately after getting the 'go' signal (there is a pulse on the green 'go' signal). The cyan is the side set from the PIO program showing it is receiving the bytes. It takes 9us to clock in 128 bytes.

<div align="center">
  <a>
    <img src="../images/42-No-FIFO-02.png" alt="FPGA clocking 128 bytes in 9us." width="543" >
  </a>
</div>

If the timescale is zoomed in, we can see the individual pulses of the go signal, data clock, and PIO sideset bit:

<div align="center">
  <a>
    <img src="../images/42-No-FIFO-03.png" alt="Clocking in 128 bytes - zoomed." width="543" >
  </a>
</div>

Let's zoom the timescale back out and look at where the problems lie. The software was temporarily modified to provide a signal which could be used to trigger the scope. The picture below shows many 128-byte packets being sent from the FPGA. Yellow is the data clock, magenta is a debug signal from the software, cyan is a sideset pin from the PIO, and green is the FPGA go signal. This picture shows about 7 packets in total. 

<div align="center">
  <a>
    <img src="../images/42-No-FIFO-04.png" alt="Gap - 47.6us." width="543" >
  </a>
</div>

After catching a 16KB buffer, the DMA transfer does not return to the software thread quickly enough to catch the next packet and in fact, by the time the next DMA transfer is active, the PIO starts catching bytes while in the middle of a second packet. So two packets are lost between DMA transfers in this scope capture.

This can also be seen in the trace file "output.txt" that the software creates while it runs. This file will show that all the errors (partially interrupted packets or skipped packets) occur at the start of the buffer where it detects a gap in the sequential numbering of the packets.

## Conclusion

The functions pio_sm_config_xfer and pio_sm_xfer_data are quite powerful by themselves. They set up DMA transfers intelligently, handle page boundaries, and get the data moved into userspace successfully - and this is wonderful. However, in this situation, the coverage of the incoming data between DMA transfers is poor. And while it is difficult to capture on the scope, sometimes the gap between captures is extended to at least a millisecond and hundreds of blocks of data are lost.

This approach was desirable because it was quite simple. The FPGA does not need to buffer anything, and the Raspberry Pi 5 does a lot of great work to catch a lot of valid data with just a couple of function calls (once the PIOs are set up and running).

This approach is performing at a data rate of 6.4MBps *but* the error rate is about 2%. The desired error rate is 0%!

## Next Steps

The assumption in this approach is that the Pi 5 is **always** ready to capture data, and therefore the FPGA can just spit out data as it arrives in real time. *This assumption is wrong.*

Buffering data in the FPGA, such as using a FIFO, could be a possible solution to the problem. This implies that we cannot assume the Pi 5 is ready to receive data at any moment, therefore it becomes necessary for the Pi 5 to provide feedback to the FPGA such as a signal to pause the FPGA or indicate when it is ready to receive data.

Another idea is to run dual threads and dual DMA captures so that when one DMA capture ends, the other DMA is automatically started. Or, use a kind of ring-buffer of DMA descriptors that link back to the start so the DMA continues indefinitely while other code processes data (and hopefully data is processed before DMA transfers in the ring would overwrite data).

The concept of dual DMA (ping-pong) transfers is tried in the [Next Link](./44-No-FIFO-Dual-DMA.md).

[Back to Main Part 4](../readme.md)
