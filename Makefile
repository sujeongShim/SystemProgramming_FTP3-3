CC = gcc
CFLAGS = -Wall

TARGET1 = srv
TARGET2 = cli

all : $(TARGET1) $(TARGET2)

$(TARGET1) : srv.c
	$(CC) $(CFLAGS) -o $(TARGET1) srv.c

$(TARGET2) : cli.c
	$(CC) $(CFLAGS) -o $(TARGET2) cli.c

clean :
	rm -f $(TARGET1) $(TARGET2)
