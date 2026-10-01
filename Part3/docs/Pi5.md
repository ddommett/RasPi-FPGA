# RasPi-FPGA Part 3

[Back to Main Part 3](../readme.md)

## Raspberry Pi 5 connected to Framethrower

<div align="center">
  <a>
    <img src="../images/Pi5-setup.jpg" alt="Raspberry Pi 5." width="543" >
  </a>
</div>

## "Removing" the Amiga part from Framethrower

(See the instructions in the [Introduction](../Introduction.md).)

### VSCode

Run VSCode and 'Open' the 32-FT-Firmware-Pi5 folder. Go to the extensions and install the Pico extension and trust this folder. Then go to 'Clean CMake'. Then 'Compile Project'. There should now be a 'build' folder that contains the .uf2 file, which is used to program the Framethrower.

**Currently**, the Framethrower source code for the Pi 5 is functionally the same as the source code used for the Pi 3A+, 4, and Zero W.

## Capturing the CSI-2 Test Pattern from Framethrower

Make sure everything is up to date on the Pi 5:

```
sudo apt update
sudo apt upgrade
reboot
```

### The Kernel Module

Build the kernel module (driver). The kernel module doesn't *really* do anything, it is just a shell that is a necessary part of configuring the pipeline and informing the OS (via a device tree overlay) of how everything is connected before v4l2 will work. The following will produce a .ko file

```
cd 33-Pi5-Driver
make
```

Install the kernel module. (The following two commands are in the 'installdriver' script.) First, the module is copied to the correct location, then the depmod command will determine any dependencies that it relies upon (one dependency is v4l2-async which should be part of the OS installation).

```
sudo cp fpga_driver.ko /lib/modules/$(uname -r)/kernel/drivers/media/i2c/
sudo depmod -a
```

Enter the following command in a terminal (don't forget the trailing quote):

```
sudo sh -c 'echo "fpga_driver" >> /etc/modules'
```

(Note that using the /etc/modules file is obsolete (although it currently works). In the future, /etc/modules-load.d/ should be used.)

### The Device Tree Overlay

The folder contains fpga-csi1-overlay.dts. This is merely to inform the OS about the hardware we intend to use. It needs to be compiled into a binary .dtbo file and placed in the correct folder. (The script 'compileinstalloverlay' contains two commands to accomplish this.) The commands are:

```
dtc -@ -I dts -O dtb -o fpga-csi1.dtbo fpga-csi1-overlay.dts
sudo cp fpga-csi1.dtbo /boot/firmware/overlays/
```

It is necessary to tell the OS to load this overlay on boot. This is done by editing /boot/firmware/config.txt (must be sudo for permission). To avoid auto-detection interfering with the fixed devices and resolutions we will be using, add a line: 'camera_auto_detect=0' (if camera_auto_detect=1 exists, then just change the 1 to a 0). At the end of the file, add the line: 'dtoverlay=fpga-csi1'. So the following two lines should be part of config.txt:

```
camera_auto_detect=0
dtoverlay=fpga-csi1
```

Reboot!

After rebooting, verify the driver and overlay are installed. Type the following command in a terminal:

```
v4l2-ctl --list-devices
```

<div align="center">
  <a>
    <img src="../images/Pi5-list-devices.png" alt="List the v4l2 devices." width="543" >
  </a>
</div>

If all is well, there should be a device listed under 'rp1-cfe'. Make note of the 'media' device because it is needed in the next command (in this case it is /dev/media0).

Type the following command:

```
media-ctl -d /dev/media0 -p
```

<div align="center">
  <a>
    <img src="../images/Pi5-media-ctl.png" alt="Show the media device." width="543" >
  </a>
</div>

Again, if all is well, there should be a rp1-cfe driver with two entities in the topology.

### Set Formats

Disable pisp-fe interface (change the number of the media device to match that reported by --list-devices above):

```
media-ctl -d /dev/media3 --links "'csi2':4 -> 'pisp-fe':0 [0]" 
```

Connect CSI2's pad4 to rp1-cfe-csi2_ch0's pad0.

``` 
media-ctl -d /dev/media3 --links "'csi2':4 -> 'rp1-cfe-csi2_ch0':0 [1]"
```

Propagate the formats across the subdevice graphSet:

```
media-ctl -d /dev/media3 -V "'fpga-csi-receiver':0 [fmt:Y8_1X8/1440x576 field:none]"
media-ctl -d /dev/media3 -V "'csi2':0 [fmt:Y8_1X8/1440x576 field:none colorspace:srgb]"
media-ctl -d /dev/media3 -V "'csi2':4 [fmt:Y8_1X8/1440x576 field:none colorspace:srgb]"
```

Set the format in v4l2:

```
v4l2-ctl --set-fmt-video=width=1440,height=576,pixelformat=GREY
```

### Catch Video

Run ./catchvideo to save 50 frames to a .raw file.

And ... it does not work - the capture command just hangs forever in the terminal.

At this stage, I believe I have the overlay, driver, and media topology correct and connected, however no frames are captured. There is some activity reported via the debugfs registers (the clock and data lanes *are* changing from stopped to active). The RP1 chip is supposedly quite a bit stricter on the Mipi requirements on the incoming signal so I am suspicious that the signal from the Framethrower, which works with previous Raspberry Pis, is violating some timing constraint or checksum requirement that causes the Synopsis module in the RP1 to throw out all packets that it is receiving.

It is quite possibly time to get the scope out and look at the Mipi signals coming into the Pi 5. However, for the moment (September 2026), I will put this part of the project on hold, as I wish to progress onto other projects. Maybe I will come back to this at a later date and time.

[Back to Main Part 3](../readme.md)
