# RasPi-FPGA Part 4 - Raspberry Pi 5 and GPIO

[Back to Main Part 4](../readme.md)

## FIFO

The FPGA will manage a 64KB synchronous FIFO to buffer 10 milliseconds worth of data. A single PIO state machine, combined with DMA transfers, will pull data from the FPGA when the Pi 5 is ready to receive it.

A synchronous FIFO is easier and less complicated to code than an asynchronous FIFO, however, the reality is that the interface with the Pi 5 *is* asynchronous and the firmware will have to synchronize some signals. The FPGA will provide a 'Not Empty' signal to the Pi 5 on one of the GPIO pins whenever there is **more** than one packet of data to be read (a cautious skid zone to avoid underflow, matched by a skid zone when almost full). When 'Not Empty' goes high, the Pi 5 can safely start clocking data out of the FIFO. The Pi 5 will clock data out by pulsing a 'Rd_en' signal high; it will have to hold the 'Rd_en' signal high long enough that it gets through meta-stability flip-flops, and is seen by the FPGA, before being brought low again; it will have to stay low long enough such that the total cycle allows data to be gated to the GPIO pins safely. The FPGA will have to 'synchronize' the Rd_en signal with its clock to make sure that one and only one data byte is clocked out per pulse.

A Lattice ECP5-25 FPGA has 56 sysMEM EBR (Embedded Block RAM) blocks. Each can hold 2K 8-bit bytes. Instead of using logic gates to build up a FIFO memory, it is useful to use 32 EBRs to create a 64K FIFO. When building the firmware, you can verify that the generated binary uses the EBRs by looking for a line like the following in the output from YoSYS and Trellis:

```
Info: 	              DP16KD:      32/     56    57%
```

We already know from earlier trials that using a single PIO with a single thread configuring DMA transfers cannot keep up with the data rate due to the latency of beginning/ending a DMA transfer (even though the DMA itself happens very quickly). Therefore, we expect that every time a DMA completes, the FIFO will start to fill up during the time that the Pi 5 takes to move onto the next DMA. But once the next DMA is executing, it should catch up very quickly and empty the FIFO.

<div align="center">
  <a>
    <img src="../images/FIFOTiming1.png" alt="FIFO Timing." width="800" >
  </a>
</div>

Note that the FIFO will overflow after 126 packets due to the 2 packet skid zone. Note also that because the FIFO is considered 'empty' when it contains one full packet, 129 packets must be written before 64KB are read out. (The last buffer written to the FIFO can never be read out!) The timing diagram shows that when a full buffer is DMA'd, the FIFO starts to fill up with multiple packets while the CPU thread configures the next DMA. The DMA can quickly empty the buffer due to its speed. Likewise, if anything else in the system (such as the V3D graphics driver) interrupts the DMA at any point in time, then the FIFO starts to fill up. A FIFO of 64KB can cover about 10 milliseconds at this data rate. If an interruption exceeds 10 milliseconds data is lost. Also, if a long interruption (less than 10ms) causes the FIFO to fill up close to full, a second interruption could cause it to overflow if it occurs quickly enough before the DMA has had time to catch up.

The following picture shows the Rd_En signal when we zoom in on the timing:

<div align="center">
  <a>
    <img src="../images/FIFOTiming2.png" alt="Rd_En Timing." width="800" >
  </a>
</div>

It takes time for the Rd_En signal to get through the logic on the FPGA, then the read pulse is generated to clock the next byte out of the FIFO, then it takes time for the output data to make it to the Pi 5 and through the Pi 5 meta-stability flip-flops where it becomes ready to read.

Build the 5th firmware [fpga](../fpga) and configure the board (it will flash the first LED 5 times):

```
cd fpga
make build N=5
make N=5
```

The A5.pio program is quite simple:

```
.program A
.side_set 1

.define HIGH 8 
.define LOW  7

public main:
    
.wrap_target
    wait 1 pin 16     side 0      ; Wait for Frame High
    in pins, 8       side 0       ; Ingest 8 data lines (GPIO 0-7)

    set pins, 1  [HIGH] side 1    ; Set ren high for a few cycles
    set pins, 0  [LOW] side 0     ; Set ren low
.wrap
```

Build and run the software:

```
cd app
make app5
./bin/app5 INF
```

Here is a picture of the software running in the terminal:

<div align="center">
  <a>
    <img src="../images/48-8Bit-FIFO-6.4MBps-01.png" alt="FIFO running." width="800" >
  </a>
</div>

The software runs without error *unless* something happens on the GUI. In this case, between 00:00:51.58 and 00:01:17.38, the web browser window was used momentarily, and it resulted in lost packets.

Sysbench was run to test CPU and I/O performance and it made no difference to the results. glmark2 was run and on *rare* occasions, it would cause an error.

(We should note that using these stress tests are really not useful. We now know that the main thing that causes data loss is the interruptions to our DMA cycles. CPU activity, IO activity, and most of the GPU activity has no effect. Only the GPU activity, when DMA'ing new surfaces/textures has any effect upon us. Honestly, a user manually opening a web browser is a more useful and consistent test of breaking this software.)

Let's take a look at some signals on the scope. For the next 5 pictures: yellow is the 'almost_full' signal, magenta is the internal 'go' signal inside the FPGA occurring once every 20us, cyan is the 'not empty' signal, and green is the 'Rd_En' signal from the Pi 5 to the FPGA to clock data out.

The following picture shows how busy the communications are when everything is flowing correctly. While it is at a time scale that does not show details, the 'not empty' and 'Rd_En' signals are constantly busy.

<div align="center">
  <a>
    <img src="../images/FIFO_Good_Busy.png" alt="FIFO running successfully." width="800" >
  </a>
</div>

The following picture shows the 'end' of a DMA cycle. It has caught a 68us gap in the communications. The 'not empty' signal is high (cyan), but no Rd_En (green) pulses are occurring. This is due to the latency of the CPU returning from one DMA and initiating the next DMA. After 68us, the DMA must be going because the 'Rd_En' (green) signal is extra busy - evidence of the DMA 'catching up' and emptying the FIFO.

<div align="center">
  <a>
    <img src="../images/FIFO_Good_End_DMA.png" alt="FIFO at end of DMA cycle." width="800" >
  </a>
</div>

The next picture has zoomed in a little more on the end of a DMA cycle. It is possible to see a little activity on the Rd_En signal at the start of the time gap - this is the PIO state machine filling up its own shallow RX FIFO before it must stall and wait for the DMA to be configured. (If you zoom in on the pixels, you can also see three 'go' pulses occurring during the time gap - for each pulse, the FPGA is writing a packet of 128 bytes into the FIFO.)

<div align="center">
  <a>
    <img src="../images/FIFO_Good_End_DMA2.png" alt="FIFO at end of DMA cycle - more detail." width="800" >
  </a>
</div>

The next image shows what happens when we perform some activity that is sufficient to interrupt the DMA cycle for long enough that we lose data packets (like opening a new instance of a web browser). This interruption is longer than 10ms. The 'almost_full' FIFO signal (yellow) goes high after exactly 10.2ms (the size of the 64KB deep FIFO at the current data rate of 128 bytes per 20us). The 'almost_full' signal even stays high for at least another 1ms before the DMA continues for our software application.

<div align="center">
  <a>
    <img src="../images/FIFO_Full_10ms.png" alt="FIFO 10ms interruption." width="800" >
  </a>
</div>

This is the basic problem of running under a desktop GUI - long interruptions that stall our DMAs for too long. (Most likely caused by the V3D graphics driver needing to set up numerous pages in RAM, moving textures, and performing its own DMA transfers.) The next picture shows another long interruption followed by a *second* interruption that causes more loss of data because our own DMA did not have enough time to empty the FIFO before the second interruption occurred.

<div align="center">
  <a>
    <img src="../images/FIFO_Full_2Pulses.png" alt="FIFO two interruptions." width="800" >
  </a>
</div>

## Results

Using a 64KB FIFO in the FPGA achieves 6.4MBps with 0% errors when there is no desktop activity. With GUI activity, the errors are of the order of 0.01-0.02%.

## Conclusion 

This approach performs better than any previous approach. At times it is difficult to cause a loss of data. A user can do quite a lot on the desktop and NOT cause data loss, however, it is very dependent upon what is being done. Opening a new window, starting a new GUI application etc. are usually going to cause a error, but often, once open, a user can perform lots of activity inside the application (such as switching tabs, downloading web pages) without data loss. 

## Next Steps

The V3D graphics driver can cause long stalls due to the compositor reallocating RAM for textures and graphical surfaces. Burst cache trashing can flush the application's data out of L1, L2, and L3. Isolating the software to a single core and routing all software and hardware interrupts to other cores would not stop system wide DMA interruptions.

So what can be done to avoid these stalls?

Possible improvements:

(1) A larger FIFO in the FPGA could help. With 56 EBRs in the ECP5, we might get to 112KB of FIFO depth.

(2) Use a different FPGA (larger, pricier) with a very large FIFO buffer.

(3) Avoid piolib and manage the RP1 and associated registers manually to set up a buffer ring for the chaining DMA transfers (possibly even using the 64KB shared between the RP1 and the CPU). This would require writing a custom kernel driver and no longer using the very helpful piolib.

(4) Understand the system of all modules and drivers in the OS. Write a custom kernel driver to prioritize the DMA transfers for this application over all other DMAs (this may require pre-emptible real-time kernel).

(5) A real-time OS kernel could be used, however, a real-time kernel does not help a much as one would think - it depends on the application - making everything pre-emptible and interruptible sometimes requires considerable redesign of a system.

The only *easy* options are increasing the FPGA FIFO and using the real-time OS kernel. Using a larger FPGA increases cost and possibly requires a redesign of the circuit. The other options get increasingly exotic and take us further away from the 'nice' option of using a standard kernel and staying in user space.

What if we increase the FPGA FIFO to 112KB and it's not enough? The LFE5U-45 costs at least an extra $30 and could give 216KB deep FIFO. The LFE5U-85 costs at least $60 more and could give 416KB deep FIFO, *but* it is not available in a 256 pin BGA package and therefore would definitely require considerable redesign of the circuit. FIFOs of 112KB, 216KB, and 416KB, provide coverage for 17.9ms, 34.5ms, and 66.5ms. All these are supported by the open source development tools. An FPGA from Intel(Altera) or AMD(Xilinx) could be used but require proprietary support.

Let's try a real-time kernel in the [Next Link](./Realtime-Kernel.md).

[Back to Main Part 4](../readme.md)
