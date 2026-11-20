# RasPi-FPGA Part 4 - Raspberry Pi 5 and GPIO

[Back to Main Part 4](../readme.md)

## Dual PIO Programs and Dual DMAs

This approach will set up two DMAs - each on a separate thread. When one DMA finishes, the other will automatically and immediately begin. This will require having two PIO programs (nearly identical), both of which shall listen to the data from the FPGA and take turns to feed data into the DMAs.

The two PIO programs shall be called 'A' and 'B' (A3.pio and B3.pio). Look first at the PIO program called 'A':

```
.program A
.side_set 1

public main:
    irq clear 4   side 0
    irq clear 5   side 0
    mov y, osr    side 0       ; Pre-load loop counter (e.g. 4095)

    ; Wait for data clock to be low for a while
.wrap_target
reset_timer:
    set x, 29     side 0 ; Load 29 into X (loops 30 times total)

stabilize:
    nop           side 1 ; should be in loop for about 1us with nops
    nop           side 0 
    nop           side 1 
    jmp pin, reset_timer side 0 
    jmp x--, stabilize side 0 

loop:
    wait 1 pin 8  side 1      ; Wait for FPGA clock High
    in pins, 8    side 1      ; Ingest 8 data lines (GPIO 0-7)
    wait 0 pin 8  side 1      ; Wait for FPGA clock Low
    jmp y--, loop side 1  

    irq set 4     side 0      ; Signal B to wake up on this low phase

    mov y, osr    side 0      ; Pre-load loop counter (e.g. 4095)
    wait 1 irq 5  side 0      ; When B waits for irq 4 high, it gets auto-cleared
.wrap
```

A3.pio starts by clearing IRQ 4 and 5. IRQs 4 and 5 are used as communication between A and B. When A completes its work, it will assert IRQ 4, which will trigger B to begin doing its work. Then, A will wait for B to finish and assert IRQ 5 before it repeats. In this manner, A and B are ping-ponging back and forth between capturing the data from the FPGA.

A3.pio first loads in a value from the OSR which tells it how many bytes to capture (this value must be loaded by the main 'C' application before A3.pio is executed).

Because the FPGA is continually spitting out data, there is a good chance that it will be in the middle of sending a packet when A3.pio is started. So, the second thing A3.pio will do is wait for the data clock to be low during the dead-time (it rapidly toggles a side pin on the GPIO so this can be monitored on a scope) - now A3.pio is ready to enter the main loop of capturing bytes and be synchronized with the start of the next packet from the FPGA. (Again, to monitor the main loop with a scope, a side pin is held high during the main loop.)

In the main loop, A3.pio waits for data clock to go high (sampled at a rate of 200MHz in the RP1), then it shifts in 8 bits into the ISR, then it waits for the data clock to go low. It repeats this until it has counted the correct number of bytes. The PIO is configured to 'auto-push', which means that after 4 bytes have been shifted into the ISR (total 32-bits), the ISR is automatically pushed into the RX FIFO. The RX FIFO is only 4 words deep (each word is 32-bits), so something else had better be pulling these out of the FIFO as quickly as possible and moving them somewhere.

Finally, A3.pio sets IRQ 4 to signal B3.pio, then it re-loads the byte count and waits for IRQ 5 to be asserted before returning back to the start.

For example, if the main 'C' application wants to catch 4096 bytes, it preloads the OSR with 4095 (this means the loop will run 4096 times). A3.pio synchronizes with the next FPGA packet and starts catching bytes on the rising edge of the data clock until 4096 bytes have been captured. A3.pio signals B3.pio to start, and it waits until B3.pio signals back.

The whole purpose of ping-ponging A and B in this way is so that there is enough time to configure the next DMA transfer before the DMA must actually *do* the transfer. The DMA for A is configured/started while B is running, and as DMA B is finishing up and returning, DMA A is already working. The DMA for A is ready to run as soon as A is allowed to run. Likewise, the DMA for B is setup while A is running and is ready as soon as B is allowed to run.

<div align="center">
  <a>
    <img src="../images/FlowchartA.png" alt="Flow Chart A." width="543" >
  </a>
</div>

Now look at the program B3.pio (quite similar to A3.pio):

```
.program B
.side_set 1

public main:
    nop             side 0    ; Necessary delay
    nop             side 0
    nop             side 0
    nop             side 0
.wrap_target
public main2:
    mov y, osr      side 0    ; Pre-load loop counter (4095)
    wait 1 irq 4    side 0    ; The irq gets auto cleared to 0
    
loop:
    wait 1 pin 8    side 1    ; Wait for FPGA clock High
    in pins, 8      side 1    ; Ingest 8 data lines (GPIO 0-7)
    wait 0 pin 8    side 1    ; Wait for FPGA clock Low
    jmp y--, loop   side 1

    irq set 5       side 0    ; Signal A to take the next block
.wrap
```

B3.pio initially delays while A starts up and initializes IRQs. B3.pio does not synchronize with the FPGA; it relies on the fact that A is synchronizing with the FPGA packets and the timing of when A signals B will fall within the dead-time so that B is also synchronized with the FPGA start of packet.

B3.pio waits for IRQ 4 to be asserted, then, like A, it clocks in the correct number of bytes. Then it signals A to start again by setting IRQ 5 and goes back to the start of its main loop and waits for IRQ 4 to be asserted again.

A3.pio and B3.pio are tiny programs - just a handful of assembly instructions. The main software application must load them across the PCIe bus and into the RP1.

Here are some of the relevant functions called in the software application to get the PIO programs loaded and configured.

A3.pio uses GPIO 25 as external feedback by 'side-setting' (B3.pio uses GPIO 23 for similar functionality). GPIOs 25 and 23 can be seen on a scope to watch the progress of A and B. The following lines enable this functionality for A3.PIO:

```
pio_gpio_init(pio, 19);                         // A uses pin 19 as feedback to FPGA
pio_sm_set_consecutive_pindirs(pio, sm_A, 19, 1, true);
sm_config_set_sideset_pins(&c, 25);
```

The following function configures A3.pio to use GPIO lines beginning at GPIO 0 (data is on GPIO 0-7 and the clock is on GPIO 16):

```
sm_config_set_in_pins(&c, 0);                 // All inputs (data bus and data clock) are relative to gpio 0
```

Unique to A3.pio, pin 16 must be set as a 'JMP' pin for the jmp instruction:

```
sm_config_set_jmp_pin(&c, 16);
```

Both A3.pio and B3.pio are set to 'push-left' (true), 'auto-push' (true), and push after 32 bits:

```
sm_config_set_in_shift(&c, true, true, 32);
```

Before A3.pio or B3.pio are started, the application must push the buffer size (the count of bytes to capture in a single loop) into the respective OSRs:

```
pio_sm_put_blocking(pio, sm_A, BUFFER_SIZE-1);
pio_sm_exec(pio, sm_A, pio_encode_pull(false, false));
```

These functions are not **all** of what is required to get the PIO programs loaded into the RP1, but they are the important aspects for this application.

The PIO programs are not allowed to begin operating until the DMA transfers are set up, so they are started after the separate threads (and DMAs) are started.

A few of the above statements called functions in piolib - a library produced to help with managing PIO tasks in RP1. It's very fortunate that piolib exists because it does some 'heavy-lifting' which would otherwise have to be done by the user (managing RP1 registers and DMA registers in the RP1 and the CPU).

After setting up the PIO programs A and B, the software must spawn two threads (separate from its main thread) and must configure separate DMA transfers - one on each thread to occur repeatedly. This has to be done because this will make use of some piolib functions that are blocking in nature. While this adds a little complexity, only two functions are required to be called in piolib, and they hide a lot of the complexity of DMA, the 64K of bytes shared between RP1 and CPU, page sizes, cache coherency, DREQs, etc.

First, to configure a DMA transfer of BUFFER_SIZE bytes *from* RX FIFO in a PIO via piolib:

```
pio_sm_config_xfer(pio, sm_A, PIO_DIR_FROM_SM, BUFFER_SIZE, 1);
```

Secondly, to actually do the DMA transfer:

```
pio_sm_xfer_data(pio, sm_A, PIO_DIR_FROM_SM, BUFFER_SIZE, ptr);
```

The function pio_sm_xfer_data is a blocking function - it will not return to this thread of execution until the data has been DMA'd. So, if BUFFER_SIZE bytes will take one millisecond to be captured from the FPGA, then no more work can be done for that millisecond unless we have other threads doing useful work. Therefore, pio_sm_xfer_data is called on its own thread.

The software configures and starts a DMA transfer on thread 'A' for A3.pio and thread 'B' for B3.pio *before* it allows A3.pio or B3.pio to begin execution. The delay while configuring the DMAs is only incurred once and before the thread loops execute

The final thing for the main app to do is start both A3.pio and B3.pio simultaneously:

```
pio_set_sm_mask_enabled(pio, (1 << sm_A) | (1 << sm_B), true);
```

<div align="center">
  <a>
    <img src="../images/FlowchartThread.png" alt="Flow Chart of Threads." width="543" >
  </a>
</div>

(The above flowchart may be incorrect. Piolib might DMA straight from the PIO FIFOs into userspace RAM. The shared 64KB RAM may not be used at all - I have not verified this.)

Now, there are 5 'things' running concurrently: the main thread, thread A, thread B, A3.pio, and B3.pio. The three threads (main, A, and B) are running on the CPU, and the two PIO programs are running on the RP1. (The software does begin a third PIO program called C3.pio which enables the software to send a reset signal but it is not relevant to the main focus of this experiment.)

When A3.pio is running, B3.pio is blocked (and vice versa). 

Threads A and B are mostly blocked, waiting for their DMAs to finish. 

If A3.pio is running, then thread A will become unblocked **much** sooner than thread B because thread B's DMA has to wait until A3.pio finishes and then for B3.pio to start and finish before it will become unblocked.

<div align="center">
  <a>
    <img src="../images/FlowchartTiming.png" alt="Timing." width="543" >
  </a>
</div>

The main thread is processing gathered buffers.

In theory, the main CPU should not be very busy as the PIOs and DMAs run 'in the background' off the CPU, although there is always the chance of bus contention during memory accesses etc. but it is hoped that this is minimal (or else this may not work). In fact, it would be quite wonderful if a user could be heavily using the CPU in another application (like a web browser), while all of this continues to run *mostly* 'in the background' without dropping packets!

This is where a lot of credit goes to piolib and the two functions - pio_sm_config_xfer and pio_sm_xfer_data - they really do a great job of setting up the system on the Raspberry Pi 5 to keep up with the pace of data flowing in from the FPGA to the RX FIFOs and continually DMA'ing it into main userspace memory.

This is all great in theory, but does it *actually* work?

By running the third firmware and 'app3', it was possible to see the communications work very well. 

To build the firmware and configure the FPGA (it will flash the LED 3 times when running):

```
cd fpga
make build N=3
make N=3
```

To make and run the software:

```
cd app
make app3
./bin/app3 INF
```

It should show something like the following:

<div align="center">
  <a>
    <img src="../images/44-No-FIFO-Dual-DMA-01.png" alt="Dual DMA running." width="800" >
  </a>
</div>

## Results

For the first few updates there are ZERO errors. This is fantastic! However, just selecting another application on the desktop (like the web browser) will cause errors. So, it lost about 0.1% of the data packets in approximately two minutes.

Initially, the software and FPGA communicate flawlessly without errors, but as soon as anything occurs on the GUI desktop (such as moving a window, activating a web browser, or sometimes just moving the mouse), packets are lost. This occurs with both Wayland and X11. Given how easy it is to cause errors by selecting another desktop application, there was no point in running any stress tests such as Sysbench or glmark2.

When there is no interrupting activity this approach achieves the goal - 6.4MBps and 0% errors! With desktop activity - 0.1% errors.

## Conclusion

This emphasizes that a real-time application needs to be designed carefully. No matter how well it appears to perform when all is quiet, Wayland/X11 certainly do not guarantee it will perform without interruption. Running very well under Wayland when nothing is happening, does not preclude the necessity of realizing that a FIFO in the FPGA is necessary for a real-time system. Running without a GUI desktop would help a lot, but even in a pure text mode, there is nothing in the Raspberry Pi OS that guarantees no significant interruptions to our user app or the DMAs.

*Understanding* the RIO and PIO in the RP1 on the Raspberry Pi 5 is more difficult than understanding the GPIO on all previous Raspberry Pi models, but once understood, *implementing* a custom communication over GPIO becomes a lot more powerful, and is possible with fewer lines of code.

If a FIFO is added to the FPGA, and the communications modified so that data from the FPGA can be paused when interruptions occur, then confidence is high that the design will be robust and reliable (as much as it can be without using a real-time OS). If the user app could gather data for 24 hours under Wayland without errors, we might be comfortable that it has achieved the goals (without resorting to a non-GUI mode).

As a diversion before adding a FIFO, let's see how fast this approach *can* work when nothing else is happening on the system, see [Next Link](./46-No-FIFO-Dual-DMA-12.8MBps.md).

[Back to Main Part 4](../readme.md)
