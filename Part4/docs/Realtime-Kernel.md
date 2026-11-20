# RasPi-FPGA Part 4 - Raspberry Pi 5 and GPIO

[Back to Main Part 4](../readme.md)

## FIFO with Real-time Kernel

Install a real-time kernel for the Pi 5:

```
sudo apt update
sudo apt install linux-image-rpi-v8-rt
```

(To remove it later:

```
sudo apt purge linux-image-rpi-v8-rt
```
)

Then add the following to the end of /boot/firmware/config.txt (must be sudo) and reboot:

```
kernel=kernel8.img
reboot
```

After rebooting, running the software was terrible. It loses many packets! Here is an image of a scope trace showing how our DMA is now constantly getting interrupted. The 'almost_full' signal is often high and the activity of Rd_En is insufficient to ever empty the FIFO. (Even trying to increase priority with commands like 'chrt' made no difference.) 

<div align="center">
  <a>
    <img src="../images/FIFO_Realtime_Kernel.png" alt="FIFO running with a real-time kernel." width="800" >
  </a>
</div>

So, simply switching to a real-time kernel is not an easy solution!

As another side diversion, let's go back to the standard kernel and increase the FIFO to 112KB, see [Next Link](./FIFO_112K_Deep.md).

[Back to Main Part 4](../readme.md)
