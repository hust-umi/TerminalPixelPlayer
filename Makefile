CC = gcc
CFLAGS = -Wall
INCLUDES =
LFLAGS =
LIBS = -lavformat -lavcodec -lavutil -lswscale

SRCS = src/video_decoder.c src/main.c

OBJS = $(SRCS:scr/.c=bin/.o)

MAIN = bin/main

all:    $(MAIN)
	@echo  Simple compiler named $(MAIN) has been compiled

$(MAIN): $(OBJS) 
	$(CC) $(OBJS) -o $(MAIN) $(LFLAGS) $(LIBS) $(CFLAGS) $(INCLUDES)

.c.o:
	$(CC) $(CFLAGS) $(INCLUDES) -c $<  -o $@

clean:
	$(RM) bin/*.o bin/*~ $(MAIN)

depend: $(SRCS)
	makedepend $(INCLUDES) $^
