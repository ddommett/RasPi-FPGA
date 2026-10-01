# RasPi-FPGA Part 3

[Back to Main Part 3](../readme.md)

## Introduction to the Framethrower

<a id="readme-top"></a>
I purchased a PiStorm2K and a Framethrower and added them to my Amiga 2000.

<div align="center">
  <a>
    <img src="../images/Amiga2000_Framethrower.jpg" alt="The Amiga 2000 with PiStorm2K and Framethrower." width="543" >
  </a>
</div>

With a setup like this, the PiStorm2K emulates a 68K cpu, and when the Amiga boots up, the workbench is displayed on the HDMI output at the top of the PiStorm2K (which is a Raspberry Pi 3A+). When any software is run that does not display through regular workbench calls (such as a game), the original graphics chips send video out the back of the Amiga. Therefore, prior to the Framethrower, a user needed two displays or a method of switching the two graphics pathways into a single display. The Framethrower was a nice upgrade, as it captures the video signals around the Denise chip and feeds video frames into the PiStorm via the gray fps cable (mipi CSI camera port). The PiStorm grabs the video frames and displays the video on its own HDMI output, thereby eliminating the need for a user to have two displays or a video switch. This is very cool in the Amiga world.

From a technical viewpoint, what is interesting about the Framethrower, is that is uses a small, cheap, RP2350 chip (the chip used in Raspberry Pi's Pico 2 board), and a resistor network to drive a CSI-2 camera stream. It has something that its predecessor, the RP2040, did not have, and that is high speed transmitters (HSTX). The HSTX is intended for digital video output and can perform DDR. With the resistor network, the 8 HSTX pins are just sufficient to control a differential clock line and one differential data line. (The Framethrower overclocks the RP2350 to 348MHz.)

<div align="center">
  <a>
    <img src="../images/Resistor-Divider.png" alt="Resistor network." width="543" >
  </a>
</div>

With an appropriate SD card, the above setup boots into a working Amiga workbench, but this project just needs to treat this as a Raspberry Pi with a general purpose CSI-2 stream. Three things must be done: (1) Boot the Pi into the latest Raspberry Pi OS, (2) Reprogram the RP2350 to continuously send out a test pattern, and (3) Capture the CSI-2 stream.

The first part is easy: the latest (at the time) Raspberry Pi OS was from 9/15/2026 (64-bit). It was downloaded and imaged to a SD card. Boot the Raspberry Pi 3A+ (the PiStorm2K) from this SD card and connect a HDMI display, and USB keyboard and mouse.

The second part requires modifying the source code for the RP2350. The folder [30-FT-Firmware-Pi3](../30-FT-Firmware-Pi3) contains a modified code project. Compared to the original Framethrower firmware, this source code has removed anything to do with Amiga specific graphics - all it does is generate a test pattern continuously on the mipi lines. 

The third part requires: building a driver (C code), building a device tree overlay, configuring the video capture device topology, and capturing the stream with v4l2. The folder [31-Pi3-Driver](../31-Pi3-Driver) contains source for this part.

## "Removing" the Amiga part from Framethrower

### VSCode

Creating the new Framethrower firmware could be done on the Pi 3A+, but it's best done on another Raspberry Pi because installing the firmware will require maintaining power on the Pi that holds the .uf2 file while holding a button and powering on the Amiga (which contains the Framethrower). So, boot another Raspberry Pi (preferably a 5 for speed) with the latest Raspberry Pi OS (9-15).

Because the Raspberry Pi OS does not have all pixel formats compiled into the kernel (such as RGB565), the modified code uses a data type of 0x2A (Grey or Y8-1X8) and 1440 "pixels" wide by 576 lines high (which is double-wide PAL when treated a 1-byte pixels, but standard PAL when reinterpreted as RGB565 2-byte pixels).

Install VSCode with:

```
sudo apt update && sudo apt install code
```

Run VSCode and 'Open' the 30-FT-Firmware-Pi3 folder. The code in this folder is a modified version of the Framethrower firmware. Any 'Amiga' specific code has been removed, which leaves just 3 source files: Framethrower_Denise.c, mipi.c, and mipi.h. These remaining files were modified to simply produce a static test pattern constantly at a PAL rate, use a different mipi data type for convenience, and numerous comments were translated to English.

<div align="center">
  <a>
    <img src="../images/VSCode-OpenFolder.png" alt="VSCode Open Folder." width="543" >
  </a>
</div>

<div align="center">
  <a>
    <img src="../images/VSCode-OpenFolder2.png" alt="Select 30-FT-Firmware-Pi3." width="543" >
  </a>
</div>

Go to the extensions and install the Pico extension and trust this folder - it can take a few minutes to download and install everything.

<div align="center">
  <a>
    <img src="../images/VSCode-Extensions.png" alt="Extensions." width="543" >
  </a>
</div>

<div align="center">
  <a>
    <img src="../images/VSCode-Pico.png" alt="Search for Pico." width="543" >
  </a>
</div>

<div align="center">
  <a>
    <img src="../images/VSCode-PicoEnable.png" alt="Enable Pico Extension." width="543" >
  </a>
</div>

<div align="center">
  <a>
    <img src="../images/VSCode-PicoTrust.png" alt="Trust the folder." width="543" >
  </a>
</div>

Then go to 'Clean CMake'

<div align="center">
  <a>
    <img src="../images/VSCode-CleanCMake.png" alt="Clean CMake." width="543" >
  </a>
</div>

Then 'Compile Project'

<div align="center">
  <a>
    <img src="../images/VSCode-Compile.png" alt="Compile Project." width="543" >
  </a>
</div>

There should now be a 'build' folder that contains the .uf2 file, which is used to program the Framethrower.

<div align="center">
  <a>
    <img src="../images/VSCode-uf2.png" alt="The uf2 file." width="543" >
  </a>
</div>

### Reprogram the Framethrower

WARNING! Once you do this, the Framethrower will no longer work as intended with the Amiga and PiStorm2K. It will have to be reprogrammed with the original .uf2 file which is available on github.

Connect a USB cable from the second Raspberry Pi to the USB port on the Framethrower, hold down the push button on the Framethrower and then power on the Amiga. The second Raspberry Pi should detect a USB device has been attached (this is the RP2350 chip on the Framethrower). Drag and drop the .uf2 file in the build folder onto the new attached folder. Once done, the folder will automatically detach and the Framethrower will reprogram itself - it should now be sending out continuous frames of a test pattern.

## Capturing the CSI-2 Test Pattern from Framethrower

It is now necessary to configure the Raspberry Pi (the PiStorm2K 3A+ in the Amiga this time) to handle the CSI-2 stream. So do the rest of this on the Raspberry Pi 3A+ (that is the PiStorm2K).

Make sure everything is up to date:

```
sudo apt update
sudo apt upgrade
reboot
```

### The Kernel Module

Build the kernel module (driver). The kernel module doesn't *really* do anything, it is just a shell that is a necessary part of configuring the pipeline and informing the OS (via a device tree overlay) of how everything is connected before v4l2 will work. The following will produce a .ko file

```
cd 31-Pi3-Driver
make
```

Install the kernel module. (The following two commands are in the 'installdriver' script.) First, the module is copied to the correct location, then the depmod command will determine any dependencies that it relies upon (one dependency is v4l2-async which should be part of the OS installation).

```
sudo cp dummy-csi2-sensor.ko /lib/modules/$(uname -r)/kernel/drivers/media/i2c/
sudo depmod -a
```

Enter the following command in a terminal (don't forget the trailing quote):

```
sudo sh -c 'echo "dummy-csi2-sensor" >> /etc/modules'
```

(Note that using the /etc/modules file is obsolete (although it currently works). In the future, /etc/modules-load.d/ should be used.)

### The Device Tree Overlay

The folder contains fpga-unicam.dts. This is merely to inform the OS about the hardware we intend to use. It needs to be compiled into a binary .dtbo file and placed in the correct folder. (The script 'compileinstalloverlay' contains two commands to accomplish this.) The commands are:

```
dtc -@ -I dts -O dtb -o fpga-unicam.dtbo fpga-unicam.dts
sudo cp fpga-unicam.dtbo /boot/firmware/overlays/
```

It is necessary to tell the OS to load this overlay on boot. This is done by editing /boot/firmware/config.txt (must be sudo for permission). To avoid auto-detection interfering with the fixed devices and resolutions we will be using, add a line: 'camera_auto_detect=0' (if camera_auto_detect=1 exists, then just change the 1 to a 0). At the end of the file, add the line: 'dtoverlay=fpga-unicam'. So the following two lines should be part of config.txt:

```
camera_auto_detect=0
dtoverlay=fpga-unicam
```

Reboot!

After rebooting, verify the driver and overlay are installed. Type the following command in a terminal:

```
v4l2-ctl --list-devices
```

<div align="center">
  <a>
    <img src="../images/v4l2-list-devices.png" alt="List the v4l2 devices." width="543" >
  </a>
</div>

If all is well, there should be a device listed under 'unicam'. Make note of the 'media' device because it is needed in the next command (in this case it is /dev/media0).

Type the following command:

```
media-ctl -d /dev/media0 -p
```

<div align="center">
  <a>
    <img src="../images/media-ctl-p.png" alt="Show the media device." width="543" >
  </a>
</div>

Again, if all is well, there should be a unicam driver with two entities in the topology.

### Set Formats

Set the format in the topology (change the number of the media device to match that reported by --list-devices above):

```
media-ctl -d /dev/media2 -V "'dummy-csi2-sensor':0 [fmt:Y8_1X8/1440x576 field:none]"
```

Set the format in v4l2:

```
v4l2-ctl --device=/dev/video0 --set-fmt-video=width=1440,height=576,pixelformat=GREY
```

### Catch Video

Run ./catchvideo to save 50 frames to a .raw file.

<div align="center">
  <a>
    <img src="../images/catchvideo.png" alt="Catch video." width="543" >
  </a>
</div>

Run ./convertsingleframe to extract the first frame from the raw file and create a png file.

<div align="center">
  <a>
    <img src="../images/frame0.png" alt="The test pattern is captured." width="543" >
  </a>
</div>

Run ./convertvideo to convert the raw format to a playable mp4 video file. It will use pixel format RGB565 to reinterpret the data to color.

### Raspberry Pi 4

The above procedure also works if a Raspberry Pi 4 is used.

<div align="center">
  <a>
    <img src="../images/pi4.jpg" alt="Raspberry Pi 4 setup." width="543" >
  </a>
</div>

### Raspberry Pi Zero W (v1.1)

The above procedure works for a Pi Zero W, which has a 22-pin mipi CSI-2 port. The Zero W is only 32-bit so we must download and install the latest **32-bit** version of the OS (9-15) (2026-09-15-raspios-trixie-armhf.img.xz) and write this to a SD card. As seen below, the stream was captured correctly using a 15-pin to 22-pin fps cable.

<div align="center">
  <a>
    <img src="../images/piZeroW.jpg" alt="Raspberry Pi Zero W (v1.1) setup." width="543" >
  </a>
</div>

## Raspberry Pi 5

It is now time to see if this can work with a Raspberry Pi 5. Click here to go to the documentation for the [Pi 5](./Pi5.md)







[Back to Main Part 3](../readme.md)
