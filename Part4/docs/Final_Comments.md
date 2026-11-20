# RasPi-FPGA Part 4 - Raspberry Pi 5 and GPIO

[Back to Main Part 4](../readme.md)

## Final Comments

Using an 8-bit wide bus, the maximum data rate achieved was 12.8MBps. Using a 64KB FIFO in the FPGA greatly improved reliability in the presence of other DMA transfers occurring within the system. It is possible to achieve 18.28MBps with a 16-bit wide data bus. The only way to truly achieve zero errors is to run text-only - no GUI desktop.

Some options have not been explored:

(1) Use the SRAM to create a larger FIFO.

(2) Design a new circuit with a different FPGA (larger, pricier) with a very large FIFO buffer.

(3) Avoid piolib and manage the RP1 and associated registers manually to set up a buffer ring for the chaining DMA transfers (possibly even using the 64KB shared between the RP1 and the CPU). This would require writing a custom kernel driver and no longer using the very helpful piolib.

(4) Understand the system of all modules and drivers in the OS. Write a custom kernel driver to prioritize the DMA transfers for this application over all other DMAs (this may require pre-emptible real-time kernel).

(5) Redesign for a real-time OS kernel.

This project split into two major goals:

(1) How fast can 'custom' communications protocol run over the GPIO pins, and

(2) How to survive system-wide DMA interruptions.

So far, the answer to (1) is 12.8MBps for a 8-bit bus, and 18.28MBps for a 16-bit bus. It does not look likely this can be improved by much other than using a much faster FPGA to minimize propagation delays. The SMI on the Pi 4 etc. can achieve 25MBps with a 8-bit wide bus (and reports of up to 80MBps). The Pi 5 cannot match the SMI. (It's tough to beat a synchronous memory interface connected directly to the main cpu!)

So far, the answer to (2) is to boot to the terminal on Raspberry Pi OS and avoid the desktop GUI altogether. If a GUI desktop is absolutely required, an error rate of about 0.02% is likely.

It does not seem likely that controlling the RP1 registers manually in kernel space with DMA chaining is likely to survive long DMA interruptions.

It would seem like the only way to truly manage DMA interruptions would be to code in kernel space, understanding all other system modules and drivers and specifically prioritize this task over all others. That sounds like a lot of work! And if this were made to work, what happens when new versions of the OS/drivers are released in the future?

When we consider some of the other 'lesser' goals of this project like: using open source tools, using hardware which is supported by open source tools, using 'standard' OS kernels, operating in user-space without elevated privileges, cost, and simplicity of software code, this part of the project has hit the end of the road.

What if we **really** wanted to communicate over the GPIO pins at high data rates (6.4MBps - 18.28MBps), while running a GUI desktop, and have an error rate of zero? What would be a reasonable next step while keeping all the goals in mind?

One possible answer would be to use the Icepi Zero's onboard SRAM for a larger FIFO (con: more complicated firmware). 

Another possible answer would be to use the largest Lattice ECP5 (-85F) FPGA that could provide a 416KB FIFO (con: higher cost, larger BGA, circuit re-design).




[Back to Main Part 4](../readme.md)
