# RasPi-FPGA Part 4 - Raspberry Pi 5 and GPIO

[Back to Main Part 4](../readme.md)

## Dual PIO Programs and Dual DMAs - Max Speed 12.8MBps

To build the 4th firmware and configure the FPGA (it will flash the LED 4 times when running):

```
cd fpga
make build N=4
make N=4
```

To make and run the software:

```
cd app
make app4
./bin/app4 INF
```

<div align="center">
  <a>
    <img src="../images/46-No-FIFO-Dual-DMA-12.8MBps-01.png" alt="Dual DMA at 12.8MBps." width="800" >
  </a>
</div>

It runs at **12.8MBpps** (as long as nothing occurs on the GUI desktop).

It is now time to add a FIFO to the FPGA, see [Next Link](./48-8Bit-FIFO-6.4MBps.md).

[Back to Main Part 4](../readme.md)
