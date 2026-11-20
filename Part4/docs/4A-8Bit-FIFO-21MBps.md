# RasPi-FPGA Part 4 - Raspberry Pi 5 and GPIO

[Back to Main Part 4](../readme.md)

## FIFO - Maximum Speed

The firmware code runs at 166MHz (up from 100MHz) and it sends a packet of 128 bytes every 10us:

```
cd fpga
make build N=6
make N=6
```

When running, the LED on the board will flash 6 times.

The read data rate has been pushed to approximately 13MHz:

```
cd app
make app6
./bin/app6 INF
```

It should produce something like:

<div align="center">
  <a>
    <img src="../images/4A-8Bit-FIFO-12.8MBps-01.png" alt="FIFO running at 12.8MBps." width="800" >
  </a>
</div>

It successfully runs. This is a data rate of 12.8MBps. However, it is more susceptible to interruptions and it *does* get errors occasionally (once every few minutes) even when nothing else much is happening on the GUI desktop. Boot to the terminal without a GUI and it ran for over an hour without any errors!

<div align="center">
  <a>
    <img src="../images/4A-8Bit-FIFO-12.8MBps-02.png" alt="Timing with packets every 10us." width="800" >
  </a>
</div>

As can be seen above, reading a packet of 128 bytes takes 9us, therefore it is not possible to run the FPGA much faster than a packet every 10 us. Below shows the timing of the read pulses that are clocking each byte out.

<div align="center">
  <a>
    <img src="../images/4A-8Bit-FIFO-12.8MBps-03.png" alt="Timing of the read pulses." width="800" >
  </a>
</div>

## Results

The FIFO design *can* run at 12.8MBps with zero errors as long as **nothing** else is happening on the desktop.

## Next Steps

Just for curiosity, let's see if we can double our data rate by using a 16-bit wide data bus: see [Next Link](./4C-16Bit-FIFO-21MBps.md).


[Back to Main Part 4](../readme.md)
