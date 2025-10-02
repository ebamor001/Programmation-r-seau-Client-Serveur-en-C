#ifndef COMMON_H
#define COMMON_H
#define CHUNK_SIZE 4096 

#include <arpa/inet.h>
#include <unistd.h>  
#include <stdlib.h>   
#include <stdio.h>    
#include "msg_struct.h" 

#define MSG_LEN 1024
//#define SERV_PORT "8080" 
//#define SERV_ADDR "127.0.0.1"

#define MAX_CLIENTS 64

struct info{
    short s;
    long l;
};

void read_all(int fd, char *buf, size_t size,int* closed);
void write_all(int fd, const char *buf, size_t count);
void die(ssize_t ret, const char *msg);
void prepare_msgstruct(struct message *msgstruct, enum msg_type type, const char *nick, const char *infos, int pld_len);
int recv_file_chunks(int sockfd, const char *filepath, long filesize, int *closed);
int handle_bind(const char *SERV_PORT); //to use it both in server and client for P2P file transfer
int handle_connect(const char *SERV_ADDR, const char *SERV_PORT); //to use it both clients for P2P file transfer

#endif

