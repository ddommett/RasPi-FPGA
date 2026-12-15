# Part5 - PiGA 3

[Back to Main Part 5](../readme.md)

<div align="center">
  <a>
    <img src="../images/PiGA3_Circuit.jpg" alt="PiGA 3 Circuit Board" width="600" >
  </a>
</div>

The PiGA3 is a fully open source (GPLv3) hardware design using a Lattice LFE5U-25F FPGA.

It features:
  - the LFE5U-25F FPGA which is supported by open source tools
  -  a 40-pin header intended to plug into a Raspberry Pi
  -  64 I/O via three headers
  -  single-sided 4-layer PCB
  -  16MBit (2MB) PSRAM
  -  FPGA configured via GPIO pins (JTAG) or onboard flash

*NOTE: The I/O lines are completely unprotected so static electricity from a human touching any of the IO could ruin the FPGA. None of the traces are impedance matched.

The [kicad](./kicad) folder contains the KiCad project, schematic, and PCB layout design. 

The [gerbers](./kicad/gerbers) subfolder contains the gerber files for manufacture. 

The [production](./kicad/production) subfolder contains extra files useful for manufacture. I had [JLCPCB](https://jlcpcb.com/) manufacture the PCBs, supply the components, and assemble the board.

PiGA3.csv contains a bill of materials for all components on the PiGA3 that is in the correct format to upload to JLCPCB during the ordering process. 

PiGA3-jlcpcb-all-cpl.csv contains a list of positions and rotations for all components, uploadable to JLCPCB during their ordering process that enables their pick-and-place machine to perform the assembly.

## License
The PiGA3 is an open source project licensed under GPLv3.  Please see the included LICENSE file for details.  If you do wish to distribute boards derived from this open source hardware project then you must also release the source files for the boards under GPLv3.  You are free to do this, but please improve upon the original design and provide a tangible benefit for users of the board.


[Back to Main Part 5](../readme.md)
