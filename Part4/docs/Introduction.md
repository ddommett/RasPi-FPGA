# RasPi-FPGA Part 4 - Raspberry Pi 5 and GPIO

[Back to Main Part 4](../readme.md)

## Introduction

This uses the same components as [Part 2](../../Part2/readme.md) - the Lattice ECP5 FPGA and a Raspberry Pi 5. 

The Icepi Zero, available on [Crowdsupply - Icepi Zero](https://www.crowdsupply.com/icy-electronics/icepi-zero), and further documented at [Github - IcepiZero](https://github.com/cheyao/icepi-zero) is a nice open-source board that contains the next logical FPGA to work with from Lattice - an ECP5. This has a 40-pin GPIO header to connect with a Raspberry Pi.

<div align="center">
  <a>
    <img src="../images/Icepi_Zero_Plugged_In.jpg" alt="The Icepi Zero connected to the Pi 5." width="543" >
  </a>
</div>

Fistly, install and configure a few requirements.

## Install OSS-CAD-Suite

Download the latest oss-cad-suite from [https://github.com/YosysHQ/oss-cad-suite-build/releases)](https://github.com/YosysHQ/oss-cad-suite-build/releases). On a Raspberry Pi 5, download the latest 64-bit arm version: oss-cad-suite-linux-arm64-*.tgz, copy it to the home folder, then unzip it, and add it to the path variable (also add it to ~/.bashrc with a sed command so it will remain active after rebooting):

```bash
tar -xvf oss*.tgz
export PATH="/home/d/oss-cad-suite/bin:$PATH"
sed -i '$a\export PATH="/home/d/oss-cad-suite/bin:$PATH" ' ~/.bashrc 
```
(/home/d is *my* home folder - change it to match your home folder. Also, reboot to have the path take permanent effect.) You can now verify oss-cad-suite is installed by typing:

```bash
yosys
```

You should see yosys start (press CTRL-Z to exit).

Now start experimenting with a bit-banged approach in the [next](./40-Intro-Bitbang-GPIO.md) section. 

[Back to Main Part 4](../readme.md)
