# PATH TO YOUR CLONED RASPBERRYPI/UTILS REPOSITORY (Update this path)
UTILS_PATH = $(HOME)/utils

# Compiler configuration
CC = gcc
CFLAGS	= -O2 -D_GNU_SOURCE -Wformat=2 -Wall -Wextra -Winline -I. -pipe -fPIC -march=armv8-a+crc -I./include
CFLAGSPIO = -Wall -O2 -I$(UTILS_PATH)/piolib/include -march=armv8-a+crc -I./include

# Linker configuration 
LDFLAGS = $(UTILS_PATH)/piolib/libpio.a -lpthread

# Target definitions
COMMON = printfunctions.c verifypacket.c crc.c rio.c
HDRS = ./include/gpiodefs.h ./include/printfunctions.h ./include/verifypacket.h ./include/globals.h ./include/crc.h ./include/riodefs.h ./include/rio.h

app1: app1.c $(COMMON) $(HDRS)
	$(CC) $(CFLAGS) app1.c $(COMMON) -o ./bin/app1

%.pio.h: %.pio
	pioasm $< $@

app2: app2.c $(COMMON) $(HDRS) ./pio/A2.pio.h ./pio/C2.pio.h
	$(CC) $(CFLAGSPIO) app2.c $(COMMON) -o ./bin/app2 $(LDFLAGS) 

app3: app3.c $(COMMON) $(HDRS) ./pio/A3.pio.h ./pio/B3.pio.h ./pio/C2.pio.h
	$(CC) $(CFLAGSPIO) app3.c $(COMMON) -o ./bin/app3 $(LDFLAGS) 

app4: app3.c $(COMMON) $(HDRS) ./pio/A3.pio.h ./pio/B3.pio.h ./pio/C2.pio.h
	$(CC) $(CFLAGSPIO) app3.c $(COMMON) -o ./bin/app4 $(LDFLAGS) 

app5: app5.c $(COMMON) $(HDRS) ./pio/A5.pio.h ./pio/C2.pio.h
	$(CC) $(CFLAGSPIO) app5.c $(COMMON) -o ./bin/app5 $(LDFLAGS) 

app6: app6.c $(COMMON) $(HDRS) ./pio/A6.pio.h ./pio/C2.pio.h
	$(CC) $(CFLAGSPIO) app6.c $(COMMON) -o ./bin/app6 $(LDFLAGS) 

app7: app7.c $(COMMON) $(HDRS) ./pio/A7.pio.h ./pio/C2.pio.h
	$(CC) $(CFLAGSPIO) app7.c $(COMMON) -o ./bin/app7 $(LDFLAGS) 

all: app1 app2 app3 app4 app5 app6 app7

clean:
	rm -f bin/app* pio/*.pio.h

.PHONY: all clean
