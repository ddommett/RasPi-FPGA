# PATH TO YOUR CLONED RASPBERRYPI/UTILS REPOSITORY (Update this path)
UTILS_PATH = $(HOME)/utils

# Compiler configuration
#CC = gcc
CC = g++
# need -fpermissive because piolib.h is a C only (not C++)
CFLAGSPIO = -Wall -O2 -I$(UTILS_PATH)/piolib/include -fpermissive -I./include -march=armv8-a+crc
#CC = gcc
#CFLAGS	= -O2 -D_GNU_SOURCE -Wformat=2 -Wall -Wextra -Winline -I. -pipe -fPIC -march=armv8-a+crc -I./include
#CFLAGSPIO = -Wall -O2 -I$(UTILS_PATH)/piolib/include -march=armv8-a+crc -I./include

# Linker configuration 
LDFLAGS = $(UTILS_PATH)/piolib/libpio.a -lpthread

# Target definitions
COMMON = printfunctions.c verifypacket.cpp crc.c rio.c config_fpga.cpp
HDRS = ./include/gpiodefs.h ./include/printfunctions.h ./include/verifypacket.h ./include/globals.h ./include/crc.h ./include/riodefs.h ./include/rio.h ./include/config_fpga.h

%.pio.h: %.pio
	pioasm $< $@

app: app.c $(COMMON) $(HDRS) ./pio/A5.pio.h ./pio/C2.pio.h ./pio/J.pio.h
	$(CC) $(CFLAGSPIO) app.c $(COMMON) -o ./bin/app $(LDFLAGS) 

all: app

clean:
	rm -f bin/app* pio/*.pio.h

.PHONY: all clean
