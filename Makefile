CC=gcc 
CFLAGS=-Wall -DDEBUG 
#LDFLAGS=-lpthread

SRCS_CLIENT=client.c common.c client_commands.c
SRCS_SERVER=server.c common.c server_commands.c client_list.c file_exchange_commands.c
OBJS_CLIENT=$(SRCS_CLIENT:.c=.o)
OBJS_SERVER=$(SRCS_SERVER:.c=.o)

.phony: server client clean_server clean_client all clean

all: client server
server: $(OBJS_SERVER)
	$(CC) -o $@ $^ $(LDFLAGS)

client: $(OBJS_CLIENT)
	$(CC) -o $@ $^ $(LDFLAGS) 


clean_client:
	rm -f client
clean_server:
	rm -f server
clean:
	rm -f client server *.o 
	rm -f .resa1/users.db .resa1/banned_users.db
	rm -f .resa1/history/*.log
	rm -f .resa1/files/*
	rm -f .resa1/inbox/*
	rm *.txt