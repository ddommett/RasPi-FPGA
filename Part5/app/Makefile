# PATH TO YOUR CLONED RASPBERRYPI/UTILS REPOSITORY (Update this path)
UTILS_PATH = $(HOME)/utils

# Compiler configuration
#CC = gcc
CC = g++
# need -fpermissive because piolib.h is a C only (not C++)
CFLAGSPIO = -Wall -O2 -I$(UTILS_PATH)/piolib/include -fpermissive

# Linker configuration 
LDFLAGS = $(UTILS_PATH)/piolib/libpio.a -lpthread

# Target definitions
COMMON = 
HDRS = 

%.pio.h: %.pio
	pioasm $< $@

prog: prog.cpp $(COMMON) $(HDRS) J.pio.h 
	$(CC) $(CFLAGSPIO) prog.cpp $(COMMON) -o ./prog $(LDFLAGS) 

all: prog

clean:
	rm -f prog *.pio.h

.PHONY: all clean
