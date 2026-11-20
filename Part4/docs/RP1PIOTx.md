# RasPi-FPGA Part 4

[Back to Main Part 4](../readme.md)

## RP1 - Three PIO Programs

The goals I set for this work has very asymmetrical communication - the FPGA sends a lot of data continually, but it only needs to receive small amounts of control information sporadically. I thought it was time to add in the part where the Raspberry Pi 5 would have to communicate some information to the FPGA.

In addition to the two original ping-pong PIO programs, a third PIO program was added. (The RP1 has 4 state machines available in the single PIO module it contains.) This 3rd PIO program is to constantly pull words out of its TX FIFO and place those words onto some output GPIO pins. Here is the program:

```
.program C

.wrap_target
public main:
    out pins, 11    [10]    ; Shift out the 11-bit data payload.
    out null, 5     [5]     ; Shift and discard the 5 padding bits.
.wrap
```

This program handles high-speed parallel output. It automatically pulls 11-bit words from the TX FIFO and streams them out. Because the FIFOs are 32-bit wide words, it is nice to keep a protocol where the bits are grouped by 8 or 16. In this case, the 11 bits are padded by 5 unused bits to make a '16-bit command/data' from the Pi 5 to the FPGA. In this way, two of these structures can fit into each 32-bit word in the FIFO.

| PAD[4..0] | Resetn | Frame | Strobe | D[7..0 |
|-----------|--------|-------|--------|--------|

In previous applications, the user app used mmap() to toggle the reset pin to the FPGA, and this required sudo privileges. To avoid needing sudo privileges, the reset pin is now part of this new approach, which lets us use piolib to handle the reset line.

C.pio is just two assembly instructions. It would be possible to make C.pio more complex (like handling the strobe clock itself, or accepting 'commands' to just pulse the reset line or send a byte), but the PIO only contains 32 assembly instructions, which must be shared across all state machines that are running. Therefore, it was decided to let the software handle reset lines, frames, strobe clocks etc. Afterall, in this scenario, the sending of data is a lot more relaxed than the reception of data.

So, the plan is to have the user app pack 11 bits into 16 bits and then pack two 16 bit words into a 32-bit and then send that to the state machine. The software will set the frame high prior to sending real data and clock. In order to send a byte of data, the software will actually put the data into the 32-bit word twice - first with the strobe bit set low, then with the strobe set high. Again, not optimal from the software viewpoint, but optimal from the viewpoint of using less assembly instructions in the PIO state machine. Once per second, the user app will send 64 bytes of data to the FPGA via DMA.

The folder [46-FPGA-Tx](../46-FPGA-Tx) contains the FPGA firmware that will now receive data from the Pi 5 when the Frame signal is high and data is strobed in with the strobe signal. It will pass the two LSBs from the bytes to a couple of LEDs. Compile it and configure the FPGA with:

```
cd 46-FPGA-Tx
make build
make
```

The folder [47-UserApp-Tx](47-UserApp-Tx) contains the C software and the third PIO program in C.pio. Compile and run with:

```
cd 47-UserApp-Tx
make
./app4 INF
```

When running, the first LED will blink four times and the 2nd and 3rd LED will count each second from 0 to 3 to demonstrate that the FPGA is receiving regular information from the Pi 5.

Sending data from the Pi 5 to the FPGA was a little diversion. Getting back to the reliability of receiving data error-free from the FPGA, it is time to add a FIFO into the FPGA, see [Next Link](./RP1PIOFIFODMA.md).

[Back to Main Part 4](../readme.md)
