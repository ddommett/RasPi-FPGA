# RasPi-FPGA Part 4 - Raspberry Pi 5 and GPIO

[Back to Main Part 4](../readme.md)

## FIFO - 16 Bit Wide

The firmware and software were modified to create a 16-Bit wide FIFO. The FIFO depth was set to 32,768 words which still leaves us at a standard 64KB of buffering (and uses 32 of the 56 of the embedded RAM blocks inside the ECP5 chip (LFE5U-25)).

The LED will blink 7 times when the firmware is running:

```
cd fpga
make build N=7
make N=7
```

Build and run the software:

```
cd app
make app7
./bin/app7 INF
```

<div align="center">
  <a>
    <img src="../images/4C-16Bit-FIFO-18.28MBps-01.png" alt="16 Bit FIFO running at 18.28MBps." width="800" >
  </a>
</div>

The FPGA stores 64 words (16-bits) at regular intervals into the FIFO (initially every 20us), and the software will read out data as fast as it can with a 16-bit parallel interface. 

## Results

It ran without error at an interval of 7us (as long as the GUI desktop is quiet). The data rate was 18.28MBps.

## Conclusion

A 16-bit wide data bus (max 18.28MBps) on the GPIO can outperform an 8-bit wide bus (max 12.8MBps) by about 50%. The limiting factor in both cases is the maximum frequency of the read pulses - reading a packet of 128 bytes or 64 words takes a significant amount of time (5us or 9us). It would be possible to step the FPGA intervals in 0.5us steps and it *might* be possible to run at 6.5us (for example) to achieve slightly higher rates.

Final comments in [Final Comments](./Final_Comments.md).




[Back to Main Part 4](../readme.md)
