# RasPi-FPGA Part 5 - Raspberry Pi 5 and PiGA3

[Back to Main Part 5](../readme.md)

## Introduction

The JTAG requires four signals and these were mapped to the GPIO:

| Signal | GPIO |
|--------|------|
| tdo    | 24   |
| tdi    | 25   |
| tck    | 26   |
| tms    | 27   |

The JTAG pins were mapped to the upper four GPIO pins so that the lower 24 GPIO pins could be used for main communications. (Some of the JTAG pins can be used for I/O after the FPGA is configured.)

The software program to configure the FPGA is similar to that documented in [Part 2 JTAG](../../Part2/docs/JTAG.md). Some changes have to be made for this example because it will use the PIO on the Pi 5. The Icepi Zero has an FTDI chip on the first USB port that was accessed via the ftdi library to produce the JTAG waveforms. Now JTAG pins of the FPGA are tied directly to the GPIO pins without USB and without the FTDI chip. 

The software approach for the PiGA3 will be to execute a small PIO state machine on the RP1 and use simple piolib functions to push words (or bytes) to it. The software is still generating the JTAG waveform bit-by-bit and clock-edge-by-clock-edge, but is calling functions in piolib instead of the ftdi library. It *would* be quite possible to configure the JTAG pins as GPIO and manipulate the GPIO pins directly, however this would require sudo privileges and each edge of each bit would incur the PCIe cycle delay.

The idea is to encode a bit pattern into a nibble (4 bits) as follows:

| 3        | 2   | 1   | 0   |
|----------|-----|-----|-----|
| read Cmd | tms | tck | tdi |

The lower three bits simply represent the next state of those JTAG pins (high or low). The 'read Cmd' bit is set high if the PIO should read and shift in a bit from tdo. So, all the PIO program has to do is wait to receive data, push out 3 bits, read back one bit (if commanded) and then go back to waiting for the next command. Because the TX FIFO is 32 bits wide, the software can send eight (8) commands in a single write. (This is nice because the software has to set the clock low in the first command, and then set the clock high in the next - and repeat this for each bit that must be clocked out. Therefore, with a single 32-bit write, it is possible to 'clock' four JTAG bits out of the GPIO.)

So, a single 32-bit word contains 8 command nibbles (the PIO will shift right from its OSR so the least significant nibble is the first command):

| 31..28 | 27..24 | 23..20 | 19..16 | 15..12 | 11..8 | 7..4 | 3..0 |
|--------|--------|--------|--------|--------|-------|------|------|
| 8      | 7      | 6      | 5      | 4      | 3     | 2    | 1    |

Here is the PIO state machine code:

```
.program J 
.side_set 1

.define DELAY 15

public main:

.wrap_target
    ; When data is in TX FIFO, write out TDI & TMS
    out pins, 3    [DELAY]  side 1; Output TDI, TCK, TMS on 25,26,27  
    nop            [DELAY]  side 1;
    nop            [DELAY]  side 1;
    nop            [DELAY]  side 1;
    nop            [DELAY]  side 1;
    nop            [DELAY]  side 1;
    nop            [DELAY]  side 1;
    out x, 1    [DELAY]  side 1; Read Command
    jmp !x, no_read      side 1; bit 4 is set (bit 0 now) if we want to read back
                               ; The expectation is that the clock was low and now high, so read
    in pins, 1           side 0; Read in TDO on 24
no_read:
    out pins, 3    [DELAY]  side 1; Output TDI, TCK, TMS on 25,26,27  
    nop            [DELAY]  side 1;
    nop            [DELAY]  side 1;
    nop            [DELAY]  side 1;
    nop            [DELAY]  side 1;
    nop            [DELAY]  side 1;
    nop            [DELAY]  side 1;
    out x, 1       [DELAY]  side 1; Dump 1 padding bit

.wrap
```

In the PIO program, the 'nop' instructions are just a delay so the frequency is not too fast for configuring the FPGA. (The sideset pin is only there for debugging/scoping, and if eliminated, the delay constant could be increased and the number of nop statements reduced.) Because the PIO state machine is designed to be used in tandem with specific software, it assumes that data will be sent in chunks of at least 8 bits at a time and that only the first nibble contains a valid 'read Command'. The reason for this is because the first nibble will be a 'clock low' nibble, and the second nibble will be a 'clock high' nibble, and the read should occur immediately before the clock goes high, and a read should only occur once per every two nibbles.

For example, if the software wanted to send the JTAG 'RESET' and 'IDLE' waveform (to put the FPGA's JTAG state machine into the RESET state and then transition to the IDLE state), it would need to send five 1's and a '0' on the TMS signal. The software would send the following sequence of nibbles:

| read Cmd | tms | tck | tdi | Hex Nibble |
|----------|-----|-----|-----|------------|
| 0        | 1   | 0   | 0   | 4          |
| 0        | 1   | 1   | 0   | 6          |
| 0        | 1   | 0   | 0   | 4          |
| 0        | 1   | 1   | 0   | 6          |
| 0        | 1   | 0   | 0   | 4          |
| 0        | 1   | 1   | 0   | 6          |
| 0        | 1   | 0   | 0   | 4          |
| 0        | 1   | 1   | 0   | 6          |
| 0        | 1   | 0   | 0   | 4          |
| 0        | 1   | 1   | 0   | 6          |
| 0        | 0   | 0   | 0   | 0          |
| 0        | 0   | 1   | 0   | 2          |
| 0        | 0   | 1   | 0   | 2          |
| 0        | 0   | 1   | 0   | 2          |
| 0        | 0   | 1   | 0   | 2          |
| 0        | 0   | 1   | 0   | 2          |

Now, five ones and a zero sum up to 6 bits and produce 12 nibbles. Because the interface with the PIO is a 32-bit interface (set by the software) all sequences are padded with nibbles until the total reaches a multiple of 16 - tms and tdi are set to zero and the clock is held high so no state changes occur.

When packed into a couple of 32-bit words, The above sequence looks like:

Word 1: 0x64646464

Word 2: 0x22222064

## Configuring the FPGA

For this example, a simple FPGA bitstream file is created in [fpga](../fpga). It will just flash the LED. The reason for this is to make sure that the FPGA has the IO pins properly configured so that no output drivers conflict with output drivers on the Pi 5. Make and copy the FPGA bitstream file:

```
cd fpga
make build
cp bitstream.bit ../app
```

The software is in [app](../app):

```
cd app
make
./prog bitstream.bit
```

(Note that when making the project, piolib.h may produce a warning: invalid conversion from ‘void*’ to ‘irq_handler_t’ - this is OK.)

The software loads the PIO state machine, then it operates very similar to [Part 2 JTAG](../../Part2/docs/JTAG.md) - it loads the bitstream file and sends the bytes to configure the FPGA by sending nibbles to the PIO with pio_sm_put_blocking function calls.

(It would be possible to use DMA to send/receive data between the software app and the PIO state machine. In my experimentation, I found that mixing 'blocking' function calls with 'dma' function calls in piolib produced unexpected results. I'm not sure if I was doing something wrong or if there is a bug in piolib when mixing the two. Given that the FPGA configuration ran comfortably fast enough with pio_sm_put_blocking, I did not bother with a full DMA example that used no blocking functions.)

## Results and Conclusion

The FPGA is successfully configured via the GPIO pins (in PIO mode) and the LED flashes to indicate that the FPGA is running the firmware. It is now possible to create some more complex firmware for the FPGA and have it perform real work.

[Back to Main Part 5](../readme.md)
